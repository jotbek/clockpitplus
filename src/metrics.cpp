#include "metrics.hpp"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/statvfs.h>
#include <sys/timex.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>

namespace cp {
namespace {

double number(const char* path) {
    std::ifstream input(path);
    double value;
    return input >> value && std::isfinite(value) ? value : NAN;
}

void identity(Metrics& m) {
    struct utsname system{};
    if (uname(&system) == 0) {
        m.hostname = system.nodename;
        m.os = std::string(system.sysname) + " " + system.release;
    }
    // The device tree stores a NUL-terminated string.
    std::ifstream model("/proc/device-tree/model");
    std::getline(model, m.model, '\0');
    std::ifstream os("/etc/os-release");
    std::string line;
    while (std::getline(os, line)) {
        if (line.compare(0,12,"PRETTY_NAME=") != 0) continue;
        m.os = line.substr(12);
        if (m.os.size() >= 2 && (m.os.front() == '"' || m.os.front() == '\'') &&
            m.os.back() == m.os.front()) m.os = m.os.substr(1,m.os.size()-2);
        break;
    }
}

struct CpuCounters {
    std::uint64_t total = 0, idle = 0;

    double update(std::istream& input) {
        std::string name;
        std::uint64_t user, nice, kernel, rest, wait, irq, softirq, steal;
        if (!(input >> name >> user >> nice >> kernel >> rest >> wait >> irq >> softirq >> steal)
                || name != "cpu") {
            total = idle = 0;
            return NAN;
        }
        // Guest times are already included in the user and nice counters.
        std::uint64_t all = user + nice + kernel + rest + wait + irq + softirq + steal;
        std::uint64_t free = rest + wait;
        double pct = NAN;
        if (total && all > total && free >= idle && free-idle <= all-total)
            pct = 100.0 * ((all-total) - (free-idle)) / (all-total);
        total = all;
        idle = free;
        return pct;
    }
};

void memory(Metrics& m) {
    std::ifstream mem("/proc/meminfo");
    std::string field;
    double available = NAN, kb;
    while (mem >> field >> kb) {
        if (field == "MemTotal:") m.ram_total_mb = kb/1024;
        if (field == "MemAvailable:") {
            available = kb/1024;
            break;
        }
        mem.ignore(4096, '\n');
    }
    if (m.ram_total_mb >= available) m.ram_used_mb = m.ram_total_mb - available;
    std::ifstream status("/proc/self/status");
    while (status >> field) {
        if (field == "VmRSS:" && status >> kb) {
            m.process_mb = kb/1024;
            break;
        }
        status.ignore(4096, '\n');
    }
    struct statvfs fs{};
    if (statvfs("/", &fs) == 0 && fs.f_blocks > 0) {
        double block = fs.f_frsize / (1024.0*1024*1024);
        m.disk_total_gb = fs.f_blocks * block;
        m.disk_used_gb = (fs.f_blocks - fs.f_bfree) * block;
    }
}

std::string local_ip() {
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return {};
    int best = 0;
    std::string ip;
    for (auto* a = list; a; a = a->ifa_next) {
        if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET ||
            !(a->ifa_flags & IFF_UP) || (a->ifa_flags & IFF_LOOPBACK)) continue;
        int priority = std::strcmp(a->ifa_name, "wlan0") == 0 ? 3 :
                       std::strcmp(a->ifa_name, "eth0") == 0 ? 2 : 1;
        if (priority <= best) continue;
        auto* addr = reinterpret_cast<const sockaddr_in*>(a->ifa_addr);
        char text[INET_ADDRSTRLEN];
        if (inet_ntop(AF_INET, &addr->sin_addr, text, sizeof(text))) {
            ip = text;
            best = priority;
        }
    }
    freeifaddrs(list);
    return ip;
}

double signal_dbm(std::istream& input) {
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string name, status, link;
        double signal;
        if (row >> name >> status >> link >> signal && name == "wlan0:" &&
            signal < 0 && signal >= -127) return signal;
    }
    return NAN;
}

struct Traffic {
    using Clock = std::chrono::steady_clock;
    Clock::time_point last{};
    double rx = NAN, tx = NAN;

    void update(Metrics& m, Clock::time_point now, double received, double sent) {
        double seconds = std::chrono::duration<double>(now - last).count();
        // Skip the first reading and counters reset by a Wi-Fi reconnect.
        if (seconds > 0 && received >= rx) m.rx_kbps = (received-rx)*.008/seconds;
        if (seconds > 0 && sent >= tx) m.tx_kbps = (sent-tx)*.008/seconds;
        rx = received;
        tx = sent;
        last = now;
    }
};

enum class Query { CoreVoltage, Throttled };

std::string firmware(Query query) {
    const char* bin = "/usr/bin/vcgencmd";
    if (access(bin, X_OK) != 0) bin = "/opt/vc/bin/vcgencmd";
    if (access(bin, X_OK) != 0) return {};
    std::string cmd = "/usr/bin/timeout 0.5s ";
    cmd += bin;
    cmd += query == Query::CoreVoltage ? " measure_volts core" : " get_throttled";
    cmd += " 2>/dev/null";
    FILE* pipe = popen(cmd.c_str(), "re");
    if (!pipe) return {};
    char buf[128]{};
    bool ok = std::fgets(buf, sizeof(buf), pipe);
    if (pclose(pipe) != 0 || !ok) return {};
    buf[std::strcspn(buf, "\r\n")] = '\0';
    return buf;
}

void power(Metrics& m, const std::string& volts, const std::string& throttled) {
    // measure_volts core reports the SoC rail. The Zero 2 W has no 5 V input ADC.
    if (volts.compare(0,5,"volt=") == 0) {
        std::istringstream value(volts.substr(5));
        double v;
        char unit;
        if (value >> v >> unit && unit == 'V' && v > 0 && std::isfinite(v)) {
            m.core_v = v;
            m.voltage_source = "vcgencmd core";
        }
    }
    if (throttled.compare(0,12,"throttled=0x") == 0 && throttled.size() > 12 &&
        throttled.find_first_not_of("0123456789abcdefABCDEF",12) == std::string::npos)
        m.throttled = throttled.substr(10);
}

} // namespace

Metrics sample_metrics() {
    static CpuCounters cpu;
    static Traffic traffic;
    Metrics m;
    identity(m);
    std::ifstream stat("/proc/stat");
    m.cpu_pct = cpu.update(stat);
    m.load1 = number("/proc/loadavg");
    m.uptime_s = number("/proc/uptime");
    m.temp_c = number("/sys/class/thermal/thermal_zone0/temp") / 1000;
    m.cpu_mhz = number("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_cur_freq") / 1000;
    if (!std::isfinite(m.cpu_mhz))
        m.cpu_mhz = number("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq") / 1000;
    memory(m);
    m.ip = local_ip();
    std::ifstream wireless("/proc/net/wireless");
    m.wifi_dbm = signal_dbm(wireless);
    traffic.update(m, Traffic::Clock::now(), number("/sys/class/net/wlan0/statistics/rx_bytes"),
                   number("/sys/class/net/wlan0/statistics/tx_bytes"));
    struct timex tx{};
    int state = adjtimex(&tx); // modes == 0 queries kernel time synchronisation.
    m.ntp = state >= 0 && state != TIME_ERROR && !(tx.status & STA_UNSYNC);
    power(m, firmware(Query::CoreVoltage), firmware(Query::Throttled));
    return m;
}

} // namespace cp
