# Setup and diagnostics

[Home](../README.md) · [Simulator](#run-the-simulator) · [Wiring](#wire-the-matrix) · [Brightness](#brightness-and-telemetry) · [Troubleshooting](#troubleshooting) · [Deployment](../deploy/README.md)

## Run the simulator

On Debian 13 or Raspberry Pi OS Trixie, install the dependencies and build in the checkout.

```sh
sudo apt install git g++ make pkg-config libcpp-httplib-dev nlohmann-json3-dev libssl-dev ca-certificates zlib1g-dev python3
git clone https://github.com/jotbek/clockpitplus.git
cd clockpitplus
make -j1
make test
make simulate
```

Open the [local panel](http://127.0.0.1:8080/). The simulator listens on loopback and leaves GPIO untouched. Press Ctrl+C to stop it. To persist settings and use another port, run the following command instead of `make simulate`.

```sh
mkdir -p .state
./build/clockpitplus --simulate --port 8081 --state .state/settings.json
```

Tests cover the scene catalog, reference frames for Tunnel, all clock fonts and sizes, transparency, positioning, preview accuracy, playback, Studio, settings migration, HTTP authorization, brightness and HUB75 fault handling. Build on the target device because the Makefile uses `-march=native`. A single build job limits memory use on the Pi Zero 2 W.

For an optional browser check, run a separate simulator without a settings file. With Playwright and Chromium installed, run `node tests/studio.cjs` in another terminal. It generates an image and a silent video in memory, then checks local saving, reloading and transfer. It changes the simulator's active scene. Use `CLOCKPIT_TEST_PORT` for a non-default port.

Run `node tests/youtube.cjs` against the same simulator to test links, search, cancellation, cropping and transfer. This test substitutes a local canvas for the sharing picker and intercepts external requests. Run `node tests/buttons.cjs` to check every effect button in English and Polish on narrow screens.

Run `node tests/atlas.cjs` to check map gestures, address selection, pinning and recovery after a network error. The test substitutes local responses for tiles and search. Set `CLOCKPIT_NETWORK_MAPS=1` for live tiles. The simulator needs the entire `web` directory, including `web/maplibre`.

Run `node tests/faces.cjs` to check all four clock previews, saving, canceling, and compatibility with earlier clock settings. Use `node tests/weather.cjs` to exercise city search, browser permissions, rounding, saved layouts and the [date and weather controls](guide.md#date-and-weather) with simulated location data.

Run `node tests/positions.cjs` to verify per-module placement on two controllers, changes during a slideshow, restoring defaults and backup round trips. Use a disposable simulator because the test replaces its settings.

Run `node tests/timers.cjs` to check interval validation, overrides, pausing and automatic playback with the browser tab closed.

Run `node tests/preview.cjs` to measure the Live and Lite preview rates, switch to Eco and Off, cancel a late reply and verify fallback to individual frames.

## Wire the matrix

The tested setup uses a Raspberry Pi Zero 2 W, an Adafruit RGB Matrix Bonnet and one P2.5-2020-32S-64x64-S2 HUB75E panel with 1/32 scan and row address E.

**Shut down the Pi and unplug DC and USB before touching the wiring.** Follow the [Adafruit assembly instructions](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi?view=all) and check the labels on your board.

![A 5 V supply feeds the Bonnet. Red and black wires go to the matrix power socket and the HUB75 ribbon goes to the panel input.](wiring.svg)

1. Check the [Bonnet pinout](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi/pinouts) and the E jumper for 64×64 operation.
2. Connect the matrix power harness to the Bonnet screw terminals. Red runs from **+** to **VCC / +5V** and black runs from **−** to **GND** on the matrix. Check the four-pin connector and polarity at both ends.
3. Connect the 16-pin ribbon to **IN / INPUT**. Leave OUT free for a single panel. The ribbon carries signals. The panel needs the separate power harness even when the Pi and Bonnet LEDs are lit.
4. Check your 5 V DC supply, connector polarity, cable rating and capacity for the combined load before powering up. A lit panel with an absent or loose power harness can show dim blue, red-tinted graphics or unstable colors. Stop the driver and disconnect power before troubleshooting.

The default driver controls output enable (OE) on GPIO 4. A Bonnet with the separate GPIO 4–18 quality jumper can use [hardware PWM](../deploy/README.md#5-optional-hardware-pwm) to keep OE pulses short even during Linux scheduling delays. The scanner then uses GPIO 18 for PWM and GPIO 4 for feedback. See [the GPIO map](../src/hub75_gpio.hpp) and [deployment guide](../deploy/README.md) for autostart, rollback, the HTTPS relay and switching between two clocks.

## Brightness and telemetry

Tap the percentage next to **Brightness** to select a preset or enter an exact level. **100%** is always 255. On the optional [extended PWM profile](../deploy/README.md#brightness-and-checks) the slider continues past the center mark to **200%** (510). The gold range increases LED on-time and average power draw. The phone preview stops at 100% to preserve colors. Actual light output depends on the scan rate and the image.

In hardware PWM mode the scanner shortens the light pulse first and applies any remaining dimming to the color-corrected data. The [encoder](../src/hub75_frame.hpp) uses a fixed spatial dither pattern for intermediate intensities. An unchanged frame keeps the same LED masks on every scan, so dark pixels stay still on pause. At close range you may see fine grain in gradients. A pure black pixel stays off. The phone preview shows the RGB source before this conversion.

The scanner splits dense rows to limit each pulse to 80 simultaneous color channels at every setting. The Zero 2 W PWM driver uses [GPIO readback](../deploy/README.md#shift-timing) to shorten data transfers on full-screen scenes such as Rainbow and Color vortex. Faster scans can increase the average current at the same brightness setting. Actual supply current requires an external measurement.

**Device stats** cycles through nine English pages. At normal speed each page stays visible for four seconds. The phone's **Telemetry** page also offers charts and CSV export.

- **FPS** counts new animation frames delivered for display. The target is 50 frames per second. **Scan rate** counts complete matrix refreshes per second. A frame may be scanned more than once. Dense scenes can require more transfers and run slower.
- **Frame time** covers rendering and encoding. The phone preview has its own update rate and reads the RGB buffer before physical dimming.
- **System** readings cover CPU, temperature, clock frequency, memory, storage, uptime and load. Network readings cover Wi-Fi, traffic, IP address and time synchronization.
- **V CORE** uses [`vcgencmd measure_volts core`](https://www.raspberrypi.com/documentation/computers/os.html#vcgencmd) to report processor core voltage. This setup has no 5 V input sensor. The API returns `input_v: null`. The [Raspberry Pi power indicators](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#power-supply) cannot replace a meter at the matrix connector.

## Troubleshooting

**Telemetry → Display → Scan errors** includes discarded scans and reply timeouts since the process started. The API exposes `stats.scan_errors`, `stats.panel_waiting` for a delayed reply and `stats.panel_fault` for a locked output. The preview can keep updating while the physical output is locked.

A single missing CLK or LAT edge discards the scan with OE inactive. If the bus returns to a verified idle state, the next scan starts over with a complete row. A second fault within five seconds, another signal fault, an invalid frame or an unstable idle state locks the output until the service restarts.

Inspect `journalctl -b -u clockpitplus -u 'clockpitplus-pwm@*' -n 40`. A HUB75 fault includes the scan phase, coordinates and the difference between expected and observed BCM levels. For example, `xor=00020000` identifies GPIO 17 (CLK). After correcting the cause, restart with `sudo systemctl restart clockpitplus`.
