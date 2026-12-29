# Deploy Clockpit+ on a Raspberry Pi Zero 2 W

This setup shares one HTTPS domain with a classic Clockpit protected by HTTP Basic authentication. The Pico W uses `/` and Clockpit+ uses `/plus/`. Each device has its own API and settings. Replace `clock.example.org` with your domain.

## 1. Prepare the Pi

Build and test the program using the [setup guide](../docs/setup.md#run-the-simulator). Stop any other matrix driver. Check that the service account has access to the Pi GPIO devices and utilities. The [startup check](../tools/bonnet-init) verifies the board model, line ownership and pin modes before configuring the outputs.

```sh
sudo apt install gpiod raspi-utils-core
gpioinfo --version
id
ls -l /dev/gpiomem
```

Use gpiod version 2. Create `/etc/clockpitplus` outside the checkout and put these variables in `panel.env` there.

```ini
CLOCKPIT_TOKEN_FILE=/etc/clockpitplus/proxy-key
CLOCKPIT_ORIGIN=https://clock.example.org
```

Store a random key of at least 40 characters in `proxy-key`. One option is 48 random bytes encoded as hexadecimal. Grant read access only to root and the application account. Transfer the same key privately to nginx. Keep it out of the web page, URLs, logs and Git.

In the [service template](clockpitplus.service.in), replace `@USER@` with the Pi service user and `@ROOT@` with the absolute project path without spaces. Install it as `/etc/systemd/system/clockpitplus.service`. Settings live in `/var/lib/clockpitplus/settings.json`. The app reads its web assets on startup.

## 2. Connect nginx

For nginx running directly on the Pi, use port 8080 in the `proxy_pass` directive in [plus.location](plus.location) and skip the SSH service.

For nginx on a separate server, the [SSH service](clockpitplus-link.service.in) forwards the server's loopback address `127.0.0.1:8378` to `127.0.0.1:8080` on the Pi. This keeps inbound ports closed on the home router.

- On the Pi, use a separate `clockpitplus-link` account with home directory `/var/lib/clockpitplus-link`. Store a dedicated private key named `tunnel` with mode 0600 and a `known_hosts` file with the verified server key.
- On the server, authorize the public key for a dedicated SSH account. Restrict its `Match User` section with `AllowTcpForwarding remote`, `PermitListen 127.0.0.1:8378`, `GatewayPorts no` and `MaxSessions 0`.
- Replace `@DESTINATION@` in the link service template with `user@server`. Install the result as `/etc/systemd/system/clockpitplus-link.service`.

## 3. Add the device switch

Define the rate limit in the nginx `http` context. Add the origin map once if the classic Clockpit configuration does not already define it.

```nginx
limit_req_zone $binary_remote_addr zone=clockpit_plus:1m rate=24r/s;
map "$request_method|$http_origin" $clockpit_origin_allowed {
    default 0;
    "GET|" 1;
    "GET|https://clock.example.org" 1;
    "POST|https://clock.example.org" 1;
}
```

Put `proxy_set_header X-Clockpit-Plus-Key YOUR_KEY;` in a private `/etc/nginx/clockpit/plus-key.conf`, substituting the key from the Pi. Restrict file permissions. Install [plus.location](plus.location) in `/etc/nginx/clockpit/`, check the password database path and add `include /etc/nginx/clockpit/plus.location;` inside the HTTPS server block. Keep the existing Pico API routes.

Generate a separate copy of the classic page with the device switch. Building the app creates the `build` directory.

```sh
python3 tools/classic_switch.py ../clockpit/web/index.html build/classic.html
```

Serve the output as the authenticated home page at `/`. The switch remains available even when the Pico is offline. Back up the previous HTML and nginx configuration, then run `nginx -t` before reloading.

## 4. Start and check the service

```sh
sudo systemctl daemon-reload
sudo systemctl enable --now clockpitplus.service
# Only with nginx on a separate server
sudo systemctl enable --now clockpitplus-link.service
journalctl -u clockpitplus.service -n 15
```

Verify that anonymous requests to `/plus/` and `/plus/api/state` require authentication. Sign in, open both devices, check the preview and switch scenes. All POSTs require a matching Origin header. Use JSON except on the binary media and map routes. Running `sudo systemctl stop clockpitplus.service` blanks the display.

| Path relative to the Plus panel | Result |
| --- | --- |
| `GET api/state` | Settings, module catalog and telemetry as JSON |
| `GET api/frame` | 12,288 RGB bytes, in rows from top to bottom |
| `GET api/preview?after=0&deflate=1` | Start Live with the newest frame. Use the returned `X-Preview-Sequence` as `after` on the next request. |
| `GET api/thumb/aurora` | A thumbnail in the same format |
| `POST api/set` | Partial update such as `{"id":"terrain","speed":1.25}` |
| `POST api/clock-preview` | Render a draft clock on the unrotated scene without saving. The response is a 64×64 RGB frame with an `X-Clock-Bounds` header containing x, y, width and height in pixels. |
| `POST api/studio` | A 5–600 s clip such as `{"text":"Hello","color":"#55ddff","duration":15}` |
| `POST api/media/start` | Reserve an upload with `{"frames":90,"fps":15,"duration":30}`. Returns a 32-character ID and the maximum chunk size in frames. |
| `POST api/media/chunk` | Binary packet. Returns the cumulative number of frames received. |
| `POST api/media/finish` | Pass `{"id":"…"}` to play a complete clip. Returns the new state. |
| `POST api/media/cancel` | Pass `{"id":"…"}` to discard an incomplete upload. |

### Atlas transport

The [map controller](../docs/atlas.md) requires the full `web/maplibre` directory. Serve the same-origin JS modules, worker and CSS under the existing authenticated prefix. Keep the 112 KiB payload cap and the normal Origin and proxy checks.

1. Select the Atlas slot (`aurora`) and send `{"op":"start"}` to `POST api/atlas`. A successful reply contains an opaque 32-character ID. A second controller receives 409.
2. Send `application/octet-stream` to `POST api/atlas/frame`. Each packet consists of those 32 ASCII bytes, one increasing unsigned 32-bit sequence number in network order and 12,288 bytes of row-major RGB. The reply acknowledges the sequence. The browser sends the latest pose at most once per 70 ms with one outstanding frame.
3. Keep an idle session alive with `{"op":"keep","id":"…"}` at `POST api/atlas`. The lease expires after eight seconds. Replace `keep` with `pin` to retain the current picture in RAM or `close` to restore the previous view. Changing scenes invalidates the session. No public tile proxy or geocoding endpoint is exposed by the Pi.

### Media transport

The browser sends at most 300 frames at 1–30 FPS with a maximum loop length of 30 seconds. A photo is a single frame at 1 FPS. The separate `duration` field sets the display timer in seconds (5–600). The panel reports `studio_frames`, `studio_fps` and `studio_remaining` while playing. Media uses exact frame-rate arithmetic. Pixel art keeps its per-frame delay.

For each chunk use `Content-Type: application/octet-stream`. Prefix the row-major RGB bytes with the 32 ASCII characters of the upload ID and the zero-based frame offset as a two-byte unsigned integer in network byte order. Send one to eight complete frames in sequence. The largest request is 98,338 bytes and fits the existing 112 KiB proxy limit. The server rejects duplicate, stale and incomplete transfers. Keep the existing authentication, origin checks and proxy limits in place.

One pending clip and one active clip can coexist. Each uses at most 3.52 MiB for pixels. A new upload replaces the pending one. The server discards stalled transfers after 60 seconds. A completed transfer starts only after `finish` and preserves the previous scene. Starting another Studio design, selecting a scene or sending a power or action command invalidates pending transfers.

### Optional game controller

The [phone controller](../game/README.md) uses the same authenticated location. It needs no new public routes or proxy exceptions. Install its optional frontend and private data as the service user.

### Live preview

The renderer keeps eight recent RGB frames in RAM and publishes at most one per 40 ms interval. Each response contains zero to eight complete frames in chronological order, with the same layout as `api/frame`. Use the sequence header as an opaque decimal cursor. Each viewer keeps its own cursor. A new viewer, a scene change or a missed window starts at the latest frame. On `X-Preview-Reset: 1`, discard queued frames.

The optional `deflate=1` flag opts into HTTP deflate compression when that reduces the response size. Browsers decode the response automatically. Omit the flag for raw RGB. The existing authenticated proxy forwards these requests without a streaming connection or additional ports. Each batch is copied under the application lock, then formatted and compressed after releasing the lock.

### Automatic effects API

Send `auto_effect` to `api/set` to change the default interval. Send `effect_overrides` to replace the entire map of exceptions. The server validates all scene IDs and intervals before saving. Zero disables the action. Positive values are integers from 5 through 3600 in seconds. Omit a scene from the map to inherit the default. Existing configurations start with both features off.

```json
{
  "auto_effect": 30,
  "effect_overrides": { "clock": 60, "solar": 0 }
}
```

`api/state` includes the settings, `auto_remaining_ms` until the next opportunity and `effect_remaining_ms` for the currently playing action. The first is a wall-time countdown that pauses with playback. The second uses animation time. Neither countdown is written to the SD card.

### Pointing at the display

In Dragon eye, POST `{"action":"firebreath","focus":[9,54]}` to `api/set` to aim the pupil. In Koi pond, send `{"action":"feed","bait":[9,54]}` to place food. Both use integer preview coordinates from 0 to 63 with the origin at the upper left. The device accounts for display rotation. The target applies to one effect and is not saved. Omit the point to aim at the center.

### Clock style API

Set `overlay` to show the clock on animations. The standalone Clock uses `clock.face` independently of the overlay switch. Classic shares the overlay's font and size and has its own time position. Opacity applies to all faces. Device pages and temporary Studio clips keep their own layout. Send a partial `clock` object to `api/set` to update selected properties. For example, this places a digital clock near the top right.

```json
{
  "overlay": true,
  "clock": {
    "font": "segment", "layout": "inline", "size": 2,
    "x": 100, "y": 0, "opacity": 90, "backdrop": 35
  }
}
```

For `api/clock-preview`, send just the inner object. A preview never changes the running display.

| Property | Allowed values |
| --- | --- |
| `face` | `horizon` (default), `orbit`, `metro`, `classic`. Only used by the standalone Clock. |
| `font` | `pixel`, `mono`, `segment` |
| `layout` | `auto` uses each scene's composition, `inline` shows HH:MM and `stacked` places minutes below hours |
| `size` | Integer 0 for automatic sizing or 1–4 for S through XL |
| `x`, `y` | Integers from 0 to 100 for the percentage of free space to the left and above the clock. Applies to manual layouts before screen rotation. |
| `opacity`, `backdrop` | Integers from 0 to 100. Opacity fades the whole clock. Backdrop controls the dark area behind digits on animations. |

### Module positions

`api/set` saves `clock.{layout,x,y}`, `details.date.{auto,x,y}` and `details.weather.{auto,x,y}` for the selected module. Other style fields remain shared. Include `position_module` in a draft and its save request to keep editing the original module as a slideshow advances. An offscreen preview uses the module's gallery image. This request moves the calendar on Koi pond without switching scenes.

```json
{"position_module":"koi","details":{"date":{"auto":false,"x":100,"y":0}}}
```

`api/state` returns the active style, `position_defaults` for the three layers and a sparse `positions` table keyed by module ID. Sending one layer's default fields removes its override. Only send `positions` when restoring a full table. In that case `clock` and `details` specify the defaults. Each entry contains one or more complete `time`, `date` or `weather` placements. Earlier settings files supply the shared defaults.

### Date and weather settings

Send a partial `details` object to `api/set`. The two `enabled` flags control animation overlays independently of `overlay` (time). The two `face` flags control the Clock module. The example uses a public city centre.

```json
{
  "details": {
    "date": {"face": true, "enabled": true, "auto": true},
    "weather": {"face": true, "enabled": true, "auto": false, "x": 100, "y": 0},
    "format": "dmy", "units": "C"
  },
  "weather_location": {"name": "Warsaw, PL", "lat": 52.23, "lon": 21.01}
}
```

- Both overlays support `size` (1 or 2), `x`, `y`, `opacity` and `backdrop` (0–100). Clock uses face-specific layouts. Date formats are `dmy` (28 DEC), `dot` (28.12) and `mdy` (12/28). Weather units are `C`, `F` and `icon`.
- Send `"weather_location": null` to remove the location. Only the local settings file contains its coordinates. `api/state` reports `weather.name`, `weather.status` (off, loading, ready, stale or unavailable) and a recent `weather.current` when available.
- `api/clock-preview` accepts time fields together with `details`, `layer` (time, date, weather), `overlay` and an optional draft `sample` containing numeric `weather_code`, `temperature_2m`, `is_day` and Unix `time`. A sample affects only that response.
- Allow outbound HTTPS to `api.open-meteo.com` on the Pi. The browser also uses `geocoding-api.open-meteo.com` for searches. City names and rounded coordinates go to the corresponding provider. No key is required for [non-commercial use](https://open-meteo.com/en/terms). Weather and geocoding data come from [Open-Meteo](https://open-meteo.com/) and [GeoNames](https://www.geonames.org/) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The display converts model data into rounded temperatures, icons and stylised landscapes.

## 5. Optional hardware PWM

Use this mode only on a dedicated Zero 2 W with a single RGB Matrix Bonnet and a verified **GPIO 4 to GPIO 18** quality jumper. That link is separate from the row E connection for a 64×64 matrix. Check the [Adafruit Bonnet guide](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi?view=all) before selecting it. Shut down and disconnect all power before inspecting or changing the wiring.

The default mode drives output enable (OE) from GPIO 4. In hardware mode, a [dedicated scanner](../src/pwm_main.cpp) latches a black row, checks the link and changes GPIO 4 to an input before enabling PWM0 on GPIO 18. The Pi timer ends each pulse even if Linux pauses the scanner. On shutdown it releases GPIO 18 before restoring GPIO 4. Never run two drivers on the same panel.

The timer must be free. [pwm-prepare](../tools/pwm-prepare) releases the legacy `snd_bcm2835` module only when its headphone and HDMI outputs are both disabled and it has zero references. The script leaves the separate `vc4hdmi` driver alone and makes no permanent changes to kernel module loading. An active legacy sound driver blocks the scanner. See the [BCM peripheral manual](https://datasheets.raspberrypi.com/bcm2835/bcm2835-peripherals.pdf) for PWM operation.

Run the commands below from a reviewed checkout as the same user specified in `clockpitplus.service`. Keep the installed helpers and unit files owned by root.

```sh
make -j1 test pwm monitor
sudo install -d -m 0755 /usr/local/libexec /etc/systemd/system/clockpitplus.service.d
sudo install -o root -g root -m 0700 build/clockpitplus-pwm /usr/local/libexec/clockpitplus-pwm
sudo install -o root -g root -m 0700 tools/pwm-prepare /usr/local/libexec/clockpitplus-pwm-prepare
sed "s/@USER@/$(id -un)/g" deploy/clockpitplus-pwm.socket.in > build/clockpitplus-pwm.socket
sudo install -m 0644 build/clockpitplus-pwm.socket deploy/clockpitplus-pwm@.service /etc/systemd/system/
sudo install -m 0644 deploy/pwm.conf /etc/systemd/system/clockpitplus.service.d/pwm.conf
sudo systemctl daemon-reload
sudo systemctl restart clockpitplus.service
```

The main service starts the local socket automatically. It accepts a single client through a mode 0600 Unix socket. The scanner maps the required GPIO, PWM and clock pages, closes the device descriptors and drops to UID and GID 65534 before reading frames. It validates packet size, channel masks, the per-pulse channel limit and brightness independently. A missing helper or incompatible protocol leaves the panel blank. The web service never opens `/dev/mem`.

When a scan takes more than two seconds to acknowledge, **Control** reports a delayed reply (`stats.panel_waiting`). The phone preview continues. The app holds new panel frames until the scanner answers the outstanding request. A valid reply resumes scanning, and a disconnected or locked scanner leaves the output locked (`stats.panel_fault`). Check both service logs before restarting a locked display.

### Shift timing

The Zero 2 W hardware PWM scanner uses `CLOCKPIT_PWM_SHIFT=readback` by default. It reads the GPIO levels to pace the shift register. It checks the data, address, latch, clock and inactive OE before the rising clock edge and again during the high phase. Both modes read back each latch edge before timing the high and low intervals. After clearing LAT (GPIO 21) the scanner waits another 1.2 µs and checks the whole bus before enabling the row. If LAT is still high at that check, output locks blank. The hardware OE timer, 80-channel limit and minimum 11 ms scan interval stay the same. A dense image can now refresh more often, so check the actual load when raising brightness. **Telemetry** shows complete scans per second separately from animation FPS.

On a Zero 2 W, compiling the HTTP service alongside a running display can put pressure on memory. For uninterrupted playback, compile on a separate machine with matching headers and an ARM toolchain. Link and test the staged build before replacing the running program.

If a different panel or cable needs longer setup time, select the slower shift clock in a separate drop-in. This preserves the local brightness profile.

```sh
sudo install -d /etc/systemd/system/clockpitplus-pwm@.service.d
printf '[Service]\nEnvironment=CLOCKPIT_PWM_SHIFT=timed\n' | sudo tee /etc/systemd/system/clockpitplus-pwm@.service.d/shift.conf
sudo systemctl daemon-reload
sudo systemctl restart clockpitplus.service
```

Set the value to `readback` and repeat the reload and restart to restore the faster clock. Direct GPIO mode always uses the timed shift.

### Brightness and checks

The **scanner** service sets the local ceiling with `CLOCKPIT_PWM_BASE_US`. The second pulse lasts twice as long as the first. The web app reads `brightness_max` from the device and cannot change this ceiling.

| Service setting | Phone range | Short / long pulses at 100% | At 200% |
|---|---|---|---|
| `2` (default), `3`, `4`, `6`, `8` | 0–255 | 2/4, 3/6, 4/8, 6/12, 8/16 µs respectively | Unavailable |
| `16` (extended) | 0–510 | 8/16 µs | 16/32 µs |

Moving from `8` to `16` preserves every existing level through 255. Saved levels above 255 are capped at 255 if a lower profile starts later. On a given scan, 200% doubles LED on-time compared with 100%. Dense frames can take longer to scan. The 80-channel peak limit stays in effect. Longer pulses increase average current. Check the separate matrix power harness and supply capacity and measure the actual load before using the extended range. The Pi cannot measure matrix supply current.

For example, this override selects the default 2 µs cap explicitly.

```sh
sudo install -d /etc/systemd/system/clockpitplus-pwm@.service.d
printf '[Service]\nEnvironment=CLOCKPIT_PWM_BASE_US=2\n' | sudo tee /etc/systemd/system/clockpitplus-pwm@.service.d/brightness.conf
sudo systemctl daemon-reload
sudo systemctl restart clockpitplus.service
```

With a lit scene, check the active driver, scan errors and output lock in **Telemetry**. The following commands inspect pin modes, scanner logs and OE timing.

```sh
pinctrl get 4,18
sudo journalctl -b -u clockpitplus.service -u 'clockpitplus-pwm@*' -n 30
taskset -c 1 build/oe-monitor 30
```

Expect GPIO 4 as input and GPIO 18 as PWM0. The optional [monitor](../tools/oe-monitor.cpp) samples the pins read-only, rejects long sampling gaps and reports the time between observed low samples. Its duration estimates have sampling error. Compare the maximum to the selected pulse length. The counters above 8 and 16 µs can include ordinary pulses near those thresholds. A blank screen has no pulses to measure.

### Updates and rollback

After source changes, run `make -j1 test pwm monitor` and reinstall the matching scanner and service files before restarting. The application and scanner use a versioned frame protocol. For software-only installations, `make -j1 test` and a restart suffice.

To return to software OE, stop the main service before stopping its socket. Remove only the hardware-mode drop-in. If the legacy audio module was loaded before the switch, restore it with `sudo modprobe snd_bcm2835` after the scanner exits.

```sh
sudo systemctl stop clockpitplus.service
sudo systemctl stop clockpitplus-pwm.socket
sudo rm -- /etc/systemd/system/clockpitplus.service.d/pwm.conf
sudo systemctl daemon-reload
pinctrl get 4,18
# Verify GPIO 18 is an input before starting the software driver.
sudo systemctl start clockpitplus.service
# Only with the separate SSH relay
sudo systemctl start clockpitplus-link.service
```
