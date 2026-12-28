# Play from your phone

**Control → Play DOOM II** opens a touch controller. The game runs on your Pi, the LED matrix shows the game and your phone plays stereo sound effects. Turn the phone sideways for more thumb space. Tap **×** to return to the clock.

Use your own licensed `doom2.wad` or the free [Freedoom: Phase 2](https://freedoom.github.io/) data file `freedoom2.wad`. Neither game is included in this repository. No music is played. A private game session never enters the slideshow.

| Action | Touch | Keyboard |
| --- | --- | --- |
| Move and turn | Push up or down to walk. Tilt sideways a little to aim or farther to turn quickly. | W / S and left / right arrows |
| Aim while walking | Drag horizontally on the picture with a second thumb | Drag the picture with the mouse |
| Strafe | L / R | A / D |
| Fire | Hold Fire | Space |
| Use, open a door, confirm | Use / OK | E or Enter |
| Change weapon | Weapon | Q / R |
| Run | Toggle Run | Hold Shift |
| Map, game menu | Map, Menu | M, Esc |
| Pause the player | Pause | P |

**Smooth** shows the newest 160×100 picture. If the phone falls behind, the Pi sends fewer pictures and can temporarily switch to 96×60. **Detail** sends 320×200 up to every third tick for small text. **LED only** keeps controls, counters and sound active while using less bandwidth. The header shows the engine rate and the time from sending input to receiving a game update that includes it. Screen refresh adds a little more time.

Tap **LED 4:3** next to the counters to change how the matrix frames the picture. The phone always shows the whole frame. Pause to compare the same view. The controller remembers your choice.

| LED framing | What you see |
| --- | --- |
| **4:3** · default | The full field of view with corrected proportions. The play area uses 64×40 LEDs, or 64×48 when the engine's status bar is off. |
| **Zoom** | Larger objects in the center. A 244-pixel crop keeps 76% of the width with the standard status bar. Menus stay uncropped. |
| **Full** | The whole scene fills 64×53 above the counters. Objects appear taller. |

**LED contrast** runs from 0 to 100 and starts at 38. Lower it to lift shadows and separate bright surfaces. Raise it for deeper blacks. Pause with **Ⅱ** to compare the same view. The setting stays on this device. It leaves the phone picture, panel brightness and other scenes unchanged.

Both displays show **heart** (health), **shield** (armor) and **round** (ammo). A dash means the selected weapon requires no ammo. The LED strip uses fixed, high-contrast digits. If upgrading an older player, rebuild the core and helper below for the counters.

## Display references

[PrBoom](https://github.com/libretro/libretro-prboom/blob/d8d620e2fbf52b7d728ac06274dc1adb41ddbd84/libretro/libretro.c#L1508) presents the 320×200 buffer at 4:3. [Tanner Stokes](https://www.tannr.com/2023/08/14/64x64-led-matrix-doom/) used 64×40 for an entire frame on a Pi with a Matrix Bonnet. The [128×64 OLED port](https://github.com/monishramj/esp32-doom) combines spatial averaging, edge detection and dithering.

Clockpit+ samples the area covered by each LED directly from the native frame. It separates the 32-row status strip when present, neutralizes small RGB565 color errors on gray walls and emphasizes the dark side of contours. A softer highlight curve leaves more room for differences between bright surfaces. The counters bypass this processing. The test in [test-led.cpp](test-led.cpp) checks shape, thin lines, menus, wall shading and channel limits without a game file.

## Optional setup

The clock and simulator work without a player. Build the player on Linux with the [clock dependencies](../docs/setup.md#run-the-simulator), Git, Python 3, GCC, tar and binutils. Run from the project root as the account that runs Clockpit+. Use one build job on a Zero 2 W.

For an existing installation with the pinned core and header, run `make -j1 all game`, restart Clockpit+ and refresh the browser. The new helper enables proportional turns and drag aiming. Older helpers retain digital steering.

```sh
mkdir -p build
git clone --filter=blob:none --no-checkout https://github.com/libretro/libretro-prboom.git build/prboom
python3 game/build-core.py build/prboom
make game
private="$HOME/.local/share/clockpitplus/game"
install -d -m 700 "$private"
install -m 600 build/game-core/clockpit-prboom.so build/game-core/COPYING "$private/"
```

Copy **one** local data file to that private directory with mode 600. Keep the original lowercase filename. If both files are present, DOOM II takes priority. Never place data files or saves under `web/` or in Git. For a service installed with the [deployment guide](../deploy/README.md), restart `clockpitplus` and refresh the phone page. The button appears when the helper, core and IWAD are present. Turn on the display and finish any Studio clip before playing.

The player starts at map 1, skill 2. Use **Menu** to access the engine's settings and save options. The systemd service stores player settings in `/var/lib/clockpitplus/game`. A standalone simulator writes to `$private/saves` unless `STATE_DIRECTORY` is set. Keep the private data directory separate from the writable save directory on a read-only home partition.

## Verification

```sh
g++ -std=c++17 -Isrc game/test-led.cpp -o build/test-led && ./build/test-led
python3 game/test-runner.py "$private"
CLOCKPIT_TEST_GAME="$private" python3 tests/api.py
CLOCKPIT_GAME_DIR="$private" ./build/clockpitplus --simulate
```

Run `node tests/game.cjs` in another terminal with Playwright and Chromium installed. The tests exercise multitouch, video, audio buffer delivery, pause, recovery and return to the previous scene. They save no pictures or audio. A normal simulator ignores the local game directory until you supply `CLOCKPIT_GAME_DIR`.

## How it works

The optional frontend uses the [PrBoom libretro core](https://github.com/libretro/libretro-prboom/tree/d8d620e2fbf52b7d728ac06274dc1adb41ddbd84). The build script extracts the pinned source to a temporary directory, supplies `-nomusic -skill 2 -warp 1` and exports a check for the music flag and reads numeric player status. Only the local build uses the resulting shared library and the upstream libretro header. The [core's license](https://github.com/libretro/libretro-prboom/blob/d8d620e2fbf52b7d728ac06274dc1adb41ddbd84/COPYING) applies separately. This project distributes no engine binaries.

The helper runs as a separate user process without access to the clock's HTTP socket or proxy environment. The authenticated endpoint `POST /api/game` accepts a single session owner and a fixed set of commands. It accepts no filenames, downloads or executable arguments. The helper releases keys after 350 ms of silence and freezes after 800 ms. After 10 seconds without controller updates the clock resumes. Choosing a scene, starting a Studio clip or turning off the panel also ends play.

The LED output lifts dark game textures after scaling to 64×64. It keeps black off and preserves the normal rotation, brightness and HUB75 channel limit. The phone receives the original colors and stereo PCM through a streaming POST. Independent, short requests carry control changes. If a proxy buffers the stream, the controller falls back to requesting the latest image. No microphone, extra listening port or public file server is required.
