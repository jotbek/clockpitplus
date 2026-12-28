# Clockpit+

A 64×64 RGB matrix clock with 24 scenes and a phone remote. The C++17 renderer runs on a Raspberry Pi Zero 2 W. The web panel starts in English and includes an optional Polish translation. A Linux simulator lets you try the controls without a matrix.

![Black hole, Jellyfish and Fireworks over the city rendered by the C++ engine](docs/showcase.gif)

[Run the simulator](#run-the-simulator) · [Wire the matrix](#wire-the-matrix) · [Deploy on a Pi](deploy/README.md) · [Print the enclosure](case/README.md)

## Design your clock

Open **Control → Clock style**. The editor previews your changes on the current animation. The Pi renders the draft with the same code it uses for the LEDs. **Apply** saves the style on the Pi. Close the dialog to discard the draft.

<img src="docs/aurora-mobile.png" alt="Clockpit+ phone remote with a digital clock over the Northern lights scene" width="300"> <img src="docs/clock-style.png" alt="Clock editor with a draggable preview, position grid, fonts and opacity sliders" width="300">

- **Layout** can follow the scene automatically, place hours and minutes on one line, or stack the two pairs of digits.
- **Position** works by dragging the clock in the preview, tapping a point in the nine-position grid, or using the arrow keys with the preview focused. Choosing a position switches to manual layout. The editor uses the logical screen before panel rotation.
- **Font** offers Pixel, Mono and Digital. **Size** offers Auto and four fixed sizes from S through XL.
- **Opacity** fades the whole clock. **Backdrop** dims the animation behind the digits independently. Set Backdrop to 0% for a clear background.
- **Show clock over animations** controls the overlay. The standalone Clock uses the same style and keeps its seconds track. Device pages and temporary Studio clips use their own layouts.

Use **Reset → Apply** to restore the original style. Saved scenes and configuration backups include the clock style. Older backups still load.

## Scenes and controls

Clockpit+ brings 18 scenes from [Clockpit for Pico W](https://github.com/jotbek/clockpit/tree/78124ce669c52797c88773343a757a4cafceb1f4) to a 4,096-pixel display. The default time zone is `Europe/Warsaw` with automatic daylight saving time transitions.

| Group | Scenes |
| --- | --- |
| Time and network | Clock, Day cycle, Network address |
| Motion and geometry | Tunnel 3D, Pulsar 3D, Donut, Spiral, Bounce, Maze, Mandelbrot |
| Color and simulation | Fire plasma, Game of Life, Matrix rain, Color vortex, Lava, Fireplace, Rainbow, Christmas tree 3D |
| Clockpit+ originals | Northern lights, Terrain flight, Black hole, Jellyfish, Fireworks over the city |
| Diagnostics | Device stats |

Choose a favorite, build a slideshow, adjust brightness and speed, rotate the screen or pause a scene. Tunnel, Pulsar and Christmas tree 3D have interactive effects.

The [web panel](web/) bundles the HTML, CSS and JavaScript it needs. Control the clock from a phone without physical buttons. Sharing a browser tab for recording requires a compatible browser. Python is used for the HTTP tests and the optional device switch on the classic page.

### Christmas tree 3D

<img src="docs/christmas.gif" alt="The rotating Christmas tree, lights and presents in falling snow" width="192">

Open **Gallery → Christmas tree 3D**. The tree rotates every 15 seconds at normal speed. Seven tiers of branches, glass ornaments, presents and a spiral of lights share a depth buffer. Tap **Light show** to send a wave down the branches and release sparks from the star. The effect lasts five seconds at 1× speed. The scene keeps its original `santree` ID so favorites and playlists continue to work.

Solid surfaces use a softer shadow curve so the two-plane panel can show darker branches. On the extended PWM profile this also compensates for dimming down to 32/255 (about 13%). Below that level more pixels switch off to keep dimming. The outer edges keep their antialiasing and the sky stays black between snowflakes.

## Pixel Studio

Open **Studio → Photo & video** and choose a file from your phone or drop one onto the desktop editor. The browser decodes the original locally. Only silent, uncompressed 64 × 64 RGB frames reach the clock when you press **Show on clock**. The Pi keeps the clip in memory. It never needs a video decoder.

![Pixel Studio with a cropped looping planet animation, a timeline and framing controls](docs/studio.png)

1. Choose **Fill** to cover the square or **Fit** to keep the entire image. Drag to reframe, pinch or use **Zoom**, rotate in 90° steps and adjust exposure, contrast and saturation. The preview uses the logical frame before the device rotation and physical brightness settings.
2. For video, set the start time, loop length and frame rate. Press play to check the exact sampled frames. Scrub to a frame to download a PNG or send it to **Pixels** for editing.
3. Use **Show for** to choose 5 seconds to 10 minutes of playback. Leave the tab open during conversion and transfer. You can cancel either step. The previous scene keeps playing until the clock has all frames. Once playback starts, you can close the browser. The previous scene returns after the timer or when you press **Stop**.
4. **Save** keeps a copy of the converted loop or photo in **Designs** on this browser. You can reopen, edit or remove it. There are slots for 12 media items, plus the 12 most recent pixel and text projects. Clearing site data removes these local copies. Device settings backups exclude them.

Clips are capped at 300 frames and 30 seconds. At 10, 15, 20 and 30 FPS the maximum loop lengths are 30, 20, 15 and 10 seconds. The file limits are 40 MiB for photos and 512 MiB for video. Decoding depends on browser and codec support. Try JPEG, PNG, WebP or an MP4 with H.264 video. For hand-drawn animations and GIF imports of up to four frames, use **Pixels**. **Text** creates a centered or scrolling message.

### YouTube and tab capture

Open **Studio → Photo & video → YouTube**. Use videos you own or have permission to share. Links and searches open on YouTube in another tab. The clock never fetches a YouTube URL. Pasting a link alone does not download the movie.

1. Paste a watch, Shorts, live, embed or `youtu.be` link, or enter search terms. Press Enter or use the link below the field. A start time such as `t=1m5s` is preserved. You can also drop a link onto the editor.
2. Start the video, return to Studio and select **Share a tab**. Pick only the source tab. Use desktop Chrome or Edge over HTTPS or localhost. This uses the browser's [screen sharing picker](https://developer.mozilla.org/en-US/docs/Web/API/MediaDevices/getDisplayMedia) with audio disabled. Windows and whole screens are rejected.
3. Drag over the video in the live preview to exclude page controls. Select a frame rate and length, then **Capture clip** or **Use a still frame**. Stay in Studio while capturing. Use **Use clip so far** for a shorter take. When capture finishes, sharing ends automatically.
4. Review the result in the regular editor. Only **Show on clock** sends frames. The original, search terms and links stay off the Pi.

On phones without tab sharing, select **Choose video or recording** and open your own original or an authorized screen recording. A link timestamp also sets the initial trim position when it fits inside the file. If the browser blocks capture or the picture is black, use an authorized source file. You can get your own uploads from [YouTube Studio](https://support.google.com/youtube/answer/56100?hl=en).

When you save a clip with a video link, Designs keeps the video ID with the converted frames in that browser. Paste the same video link again to **Load saved clip**. If several clips share the ID, Studio offers the latest one. Open **Designs** to choose an earlier version.

## Run the simulator

On Debian 13 or Raspberry Pi OS Trixie, install the dependencies and build in the checkout.

```sh
sudo apt install git g++ make pkg-config libcpp-httplib-dev nlohmann-json3-dev libssl-dev python3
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

Run `node tests/youtube.cjs` against the same simulator to test links, search, cancellation, cropping and transfer. This test substitutes a local canvas for the sharing picker and intercepts external navigation.

## Wire the matrix

The tested setup uses a Raspberry Pi Zero 2 W, an Adafruit RGB Matrix Bonnet and one P2.5-2020-32S-64x64-S2 HUB75E panel with 1/32 scan and row address E.

**Shut down the Pi and unplug DC and USB before touching the wiring.** Follow the [Adafruit assembly instructions](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi?view=all) and check the labels on your board.

![A 5 V supply feeds the Bonnet. Red and black wires go to the matrix power socket and the HUB75 ribbon goes to the panel input.](docs/wiring.svg)

1. Check the [Bonnet pinout](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi/pinouts) and the E jumper for 64×64 operation.
2. Connect the matrix power harness to the Bonnet screw terminals. Red runs from **+** to **VCC / +5V** and black runs from **−** to **GND** on the matrix. Check the four-pin connector and polarity at both ends.
3. Connect the 16-pin ribbon to **IN / INPUT**. Leave OUT free for a single panel. The ribbon carries signals. The panel needs the separate power harness even when the Pi and Bonnet LEDs are lit.
4. Check your 5 V DC supply, connector polarity, cable rating and capacity for the combined load before powering up. A lit panel with an absent or loose power harness can show dim blue, red-tinted graphics or unstable colors. Stop the driver and disconnect power before troubleshooting.

The default driver controls output enable (OE) on GPIO 4. A Bonnet with the separate GPIO 4–18 quality jumper can use [hardware PWM](deploy/README.md#5-optional-hardware-pwm) to keep OE pulses short even during Linux scheduling delays. The scanner then uses GPIO 18 for PWM and GPIO 4 for feedback. See [the GPIO map](src/hub75_gpio.hpp) and [deployment guide](deploy/README.md) for autostart, rollback, the HTTPS relay and switching between two clocks.

## Brightness and telemetry

Tap the percentage next to **Brightness** to select a preset or enter an exact level. **100%** is always 255. On the optional [extended PWM profile](deploy/README.md#brightness-and-checks) the slider continues past the center mark to **200%** (510). The gold range increases LED on-time and average power draw. The phone preview stops at 100% to preserve colors. Actual light output depends on the scan rate and the image.

In hardware PWM mode the scanner shortens the light pulse first and applies any remaining dimming to the color-corrected data. The [encoder](src/hub75_frame.hpp) uses a fixed spatial dither pattern for intermediate intensities. An unchanged frame keeps the same LED masks on every scan, so dark pixels stay still on pause. At close range you may see fine grain in gradients. A pure black pixel stays off. The phone preview shows the RGB source before this conversion.

The scanner splits dense rows to limit each pulse to 80 simultaneous color channels at every setting. Actual supply current requires an external measurement.

**Device stats** cycles through nine English pages. At normal speed each page stays visible for four seconds. The phone's **Telemetry** page also offers charts and CSV export.

- **FPS** counts new animation frames delivered for display. The target is 50 frames per second. **Scan rate** counts complete matrix refreshes per second. A frame may be scanned more than once. Dense scenes can require more transfers and run slower.
- **Frame time** covers rendering and encoding. The phone preview has its own update rate and reads the RGB buffer before physical dimming.
- **System** readings cover CPU, temperature, clock frequency, memory, storage, uptime and load. Network readings cover Wi-Fi, traffic, IP address and time synchronization.
- **V CORE** uses [`vcgencmd measure_volts core`](https://www.raspberrypi.com/documentation/computers/os.html#vcgencmd) to report processor core voltage. This setup has no 5 V input sensor. The API returns `input_v: null`. The [Raspberry Pi power indicators](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#power-supply) cannot replace a meter at the matrix connector.

## Troubleshooting

**Telemetry → Display → Scan errors** counts scans discarded since the process started. The API exposes `stats.scan_errors` and `stats.panel_fault`. The preview can keep updating while the physical output is locked.

A single missing CLK or LAT edge discards the scan with OE inactive. If the bus returns to a verified idle state, the next scan starts over with a complete row. A second fault within five seconds, another signal fault, an invalid frame or an unstable idle state locks the output until the service restarts.

Inspect `journalctl -b -u clockpitplus -u 'clockpitplus-pwm@*' -n 40`. A HUB75 fault includes the scan phase, coordinates and the difference between expected and observed BCM levels. For example, `xor=00020000` identifies GPIO 17 (CLK). After correcting the cause, restart with `sudo systemctl restart clockpitplus`.

## Desktop enclosure

The [PETG enclosure](case/README.md) includes editable Bambu Studio projects for the P2S, STEP and STL files, a fit gauge and assembly instructions. Start with the small gauge to check your panel variant.

<a href="case/README.md"><img src="case/clockpit.png" alt="Vented desktop enclosure showing the Black hole scene" width="510"></a>

## License

[MIT](LICENSE). Based on [jotbek/clockpit](https://github.com/jotbek/clockpit).
