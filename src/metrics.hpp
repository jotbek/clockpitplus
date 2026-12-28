#pragma once
#include <string>
#include <cmath>
namespace cp {
struct Metrics {
    double cpu_pct=NAN,cpu_mhz=NAN,temp_c=NAN,ram_used_mb=NAN,ram_total_mb=NAN;
    double disk_used_gb=NAN,disk_total_gb=NAN,uptime_s=NAN,wifi_dbm=NAN,core_v=NAN;
    double rx_kbps=NAN,tx_kbps=NAN,load1=NAN,process_mb=NAN;
    std::string hostname,model,os,ip,throttled,voltage_source;
    bool ntp=false;
};
// Single caller. Missing readings stay NAN and are published as null.
Metrics sample_metrics();
}
