# Using Clockpit+

[Home](../README.md) · [Clock faces](#design-your-clock) · [Scenes](#scenes-and-controls) · [All effects](#interactive-effects) · [Pixel Studio](#pixel-studio)

## Design your clock

Choose **Gallery → Clock**, then **Control → Clock face**. Tap a thumbnail to preview the time and date from the Pi. **Apply** saves the selection. The sweep hand and seconds indicators follow local time at any animation speed. Pause freezes the entire display.

![Horizon, Orbit and Metro at the same moment, including a minute change](clock-faces.gif)

- **Horizon** shows hours and minutes above a moving lake. The sun, crescent moon and color palette follow a stylized 24-hour cycle. A thin seconds track runs across the bottom.
- **Orbit** pairs a sweeping analog dial with day, date and a 24-hour digital readout.
- **Metro** stacks large white and lime numerals beside a calendar and seconds dial.
- **Classic** keeps the original staggered digits, seconds border and editable layout. All four faces support **Light sweep** and opacity adjustment.

![Light sweep on Horizon and Orbit above Metro and Classic](light-sweep.gif)

Tap **Light sweep** to see a meteor shower and reflected aurora on Horizon, a set of moving light trails on Orbit, a wave of color inside the digits on Metro, or a star dial and sparks on Classic. The effect leaves the actual time unchanged.

### Date and weather

![Example weather on Horizon, Orbit, Metro and Classic](clock-weather.gif)

1. Open **Control → Date & weather**. Enter a city and tap the magnifying glass, or choose **Use my location** and allow one browser location request. Select a result to preview it.
2. Choose **°C**, **°F** or **Icon only**. Switch to **Date** for the calendar format. Each detail has independent **On Clock** and **On animations** switches.
3. On an animation, drag a detail or choose a position, size, opacity and backdrop. **Auto** looks for a clear spot and can reduce the size. Tap **Apply** to save. The time overlay can stay off.

On Clock, Horizon changes the sky and lake, Orbit fits the readings inside the dial, Metro uses the right column and Classic keeps the seconds border. The clock and date follow the Pi’s local time.

The clock refreshes [Open-Meteo](https://open-meteo.com/en/docs) conditions every 15 minutes, even with the browser closed. An amber dot marks a recent reading after a failed refresh. After an hour a crossed-out cloud replaces it. Use **Change** to pick another location or **× → Apply** to forget it.

City search uses [Open-Meteo and GeoNames](https://open-meteo.com/en/docs/geocoding-api). A location is a single point rounded to 0.01° before preview and storage. Saved scenes and exported backups omit it. Browser location requires [HTTPS or localhost and your permission](https://developer.mozilla.org/en-US/docs/Web/API/Geolocation/getCurrentPosition).

### Animation overlays

Open **Control → Clock style** on an animation. Choose **Time**, **Date** or **Weather**, drag the item and tap **Apply**. The Pi remembers all three positions separately for the named module, even after a restart. If a slideshow moves on, the editor keeps the original module and shows its gallery image. Close the dialog to discard the draft.

<img src="clock-style.png" alt="Time at the top right of Blue morpho" width="300"> <img src="weather-picker.png" alt="Weather at the top right of Koi pond with an example city" width="300">

- **Layout** and **Auto** are saved per module. **Use default → Apply** restores just the selected item's position. Existing installations keep their previous positions as defaults.
- **Position** works by dragging the clock in the preview, tapping a point in the nine-position grid, or using the arrow keys with the preview focused. Choosing a position switches to manual layout. The editor uses the logical screen before panel rotation.
- **Font** offers Pixel, Mono and Digital. **Size** offers Auto and four fixed sizes from S through XL.
- **Opacity** fades the whole clock. **Backdrop** dims the animation behind the digits independently. Set Backdrop to 0% for a clear background.
- Visibility, font, sizing, opacity, backdrop, date format, units and location are shared. Classic has its own time position. The other clock faces, device pages and temporary Studio clips use their own layouts.

**Reset → Apply** restores the selected item's original style, including shared settings. Saved scenes capture one module's layout. Device backups include all layouts.

## Scenes and controls

Clockpit+ brings 18 scenes from [Clockpit for Pico W](https://github.com/jotbek/clockpit/tree/78124ce669c52797c88773343a757a4cafceb1f4) to a 4,096-pixel display. The default time zone is `Europe/Warsaw` with automatic daylight saving time transitions.

| Group | Scenes |
| --- | --- |
| Time and network | Clock, Day cycle, Network address |
| Motion and geometry | Tunnel 3D, Pulsar 3D, Donut, Spiral, Bounce, Maze, Mandelbrot |
| Color and simulation | Fire plasma, Game of Life, Matrix rain, Color vortex, Lava, Fireplace, Rainbow, Christmas tree 3D |
| Clockpit+ originals | Atlas, Terrain flight, Black hole, Jellyfish, Fireworks over the city, Koi pond, Blue planet, Aquarium, Blue morpho, Lighthouse, Solar journey |
| Arcade and fantasy | Neon rush, Dragon eye, Midnight express, Prism reactor, Cosmic pinball |
| Diagnostics | Device stats |

Choose a favorite, build a slideshow, adjust brightness and speed, rotate the screen or pause a scene. Each scene has a button next to its name on **Control**. Tap it to play a short effect, tap again to restart it. A thin progress bar tracks the effect. Pause freezes the action. The slideshow waits for the effect to finish, and manual navigation clears it.

![Koi pond, Blue planet, Aquarium, Blue morpho and Lighthouse with their interactive effects](new-scenes.gif)

Open **Gallery → Clockpit+** to find the five scenes shown above. For example, select **Lighthouse** and tap **Thunderstorm** on **Control** to see lightning strike the sea. The preview shows the C++ renderer's 64×64 frames before the LED brightness and color conversion.

Tap the preview label to switch modes. **Live** targets 25 FPS, **Lite** targets 6 FPS, **Eco** updates every two seconds and **Off** stops preview traffic. Browsers that report a data saver preference start in Lite. The choice is saved on this browser. Live uses losslessly compressed batches of recent frames. It skips old frames on slow connections. The preview stops when the tab is hidden. None of these modes changes the animation rate or panel timing on the Pi.

### Five in motion

![A sunset race, a blinking eye, a steam locomotive, a crystal cube and a pinball table, with all five actions](five-in-motion.gif)

Open **Gallery → Clockpit+** and select a scene. The button next to its name on **Control** triggers the effect. Each scene also works unattended with [Auto effect](#auto-effect).

Try **Dragon eye** in the flat preview. Tap or click near either edge and the pupil turns toward you as the iris lights up. The **Dragon fire** button aims straight ahead. In **Cosmic pinball** the paddles play automatically. Watch for the silver ball, then release three more with **Multiball jackpot**.

The clock uses the upper corners in **Neon rush** and **Cosmic pinball** to keep the car, score and flippers visible. You can [place the overlays](#animation-overlays) separately for each scene.

### Atlas

<a href="atlas.md"><img src="atlas-mobile.png" alt="The interactive Atlas map on a phone" width="300"></a>

Select **Atlas → Open map**. Search for a street, pan with your finger or mouse, and switch between an overhead view and 3D buildings. Select **Pin view on LED** to leave that view on the clock. [Gestures, terrain and map credits](atlas.md)

### Blue morpho

<img src="morpho.gif" width="256" alt="The blue morpho loops over a meadow, settles on a pink flower and later visits an orange one.">

Follow the butterfly into the distance. As the camera catches up, watch the stem dip under its weight. The next flight approaches from the other side. Tap **Butterfly swarm** at any point to call in its companions. This preview runs at 1.25×.

### Koi pond

<img src="koi.gif" width="256" alt="Two koi chase a dragonfly, dodge a leaping frog and circle their young. Fireflies gather around a crescent moon.">

Choose **Gallery → Clockpit+ → Koi pond**. Tap or click the water in the flat preview to drop food. Tap a second spot while the koi are swimming to change their course. **Feeding time** always feeds them in the middle.

| Button | Look for |
|---|---|
| Dragonfly | The insect skims the water twice. Each koi gets one chance to catch it. |
| Frog | A frog leaps off a lily pad, catches a gnat and jumps to the far bank. |
| Baby koi | Six tiny fish leave the reeds and follow the adults in two groups. |
| Fireflies | A crescent appears on the water. Watch the lights gather around it. |

These visits also happen on their own, with quiet stretches and drifting petals. A button starts a five-second visit at 1×. **Auto effect** sets the interval for feeding. The preview above runs at 1.56×.

### Aquarium

<img src="aquarium.gif" width="256" alt="A crab juggles a pearl, fish share a meal, jellyfish glow, a hatchling escapes a bubble and a shark passes">

Choose **Gallery → Clockpit+ → Aquarium**. Leave it running to watch the fish chase each other and duck into the grotto. The residents start little encounters on their own when there is time between scheduled visits. You can also start one immediately from **Control**.

| Button | What to watch for |
|---|---|
| Pearl | The clam tosses a pearl. The crab passes it between its claws and returns it. |
| Feed | The butterflyfish and its red friend race to catch the falling flakes and share the last one. |
| Jellies | Three luminous jellyfish pulse through the dark water. |
| Turtles | A parent turns back for a trapped hatchling. The red fish pops the bubble. |
| Shark! | The school scatters, the clam snaps shut and the crab dives under the sand. |

Each visit lasts eight seconds at 1×. **Auto effect → This scene** lets you rotate through **All encounters** or call the shark on every timer tick with **Shark only**. **Off** stops the timer and leaves the natural activity of the reef intact. The clock stays above the seabed in **Auto** layout. Aquarium keeps the original `clockwork` ID for playlists and favorites.

### Solar journey

<img src="solar-journey.gif" width="256" alt="The camera descends from a map of eight orbits and visits all eight planets in order">

Open **Gallery → Clockpit+ → Solar journey**. The camera starts above the Sun, descends toward Mercury, visits all eight planets and returns to the map. Eight markers above the name show the current stop. With the optional clock overlay set to **Auto**, the two digit pairs stay in the top corners so every name remains visible. The tour lasts 87 seconds at 1× speed. The preview above runs at 3.75×.

Tap **Next planet** to travel to the next stop. Repeated taps move the destination farther along the route. Playback continues from the new position. **Restart** returns to the orbital map. The scene uses perspective projection, rotating surface maps, moons and depth-tested rings. Sizes, distances and orbital periods are compressed to fit 64×64. The planet order follows [NASA's overview](https://science.nasa.gov/solar-system/planets/).

### Auto effect

Open **Control → Auto effect** to schedule the action button. Choose **Default** for all scenes or **This scene** for an exception. Select a preset or enter 5–3600 seconds, then tap **Apply**. For example, set the default to 30 seconds, then choose **This scene → Off** for Solar journey to let every stop play in full. **Use default** removes an exception.

The timer runs on the Pi with the browser closed. It starts disabled. A manual press or a scene change starts a fresh interval. Pausing, turning off the display, setting zero brightness or playing Studio content suspends the countdown. Speed changes affect the animation and action duration. The interval uses real seconds from one start to the next. If an action is still running when the next interval ends, the clock skips that trigger. The device saves the settings and starts a fresh countdown after a restart.

### Interactive effects

At normal speed each effect runs for five seconds, except **Boost** and **Next planet** (four seconds), **Open portal** (7.7 seconds) and **Shark!** (eight seconds). The clock overlay and orientation still apply. The device pages use live readings and show dashes for missing data.

| Scene | Button | What changes |
| --- | --- | --- |
| Clock | Light sweep | The face determines whether the light appears in the sky, on the dial or inside the digits. |
| Fire plasma | Phoenix | A bird rises from the flames, beating its wings. |
| Game of Life | Gliders | Fleets of gliders leave trails across the evolving colony. |
| Donut | Link rings | Gold and blue rings spin through each other. |
| Spiral | Bloom | Layers of petals unfold into a spinning flower. |
| Matrix rain | Decode | A scanner reveals a blinking eye in the falling code. |
| Bounce | Multiball | Both moving points shed colored trails that rebound off the edges. |
| Color vortex | Kaleidoscope | Mirrored crystal facets sweep out from the center. |
| Lava | Lava lamp | Liquid drops drift together and split apart. |
| Fireplace | Blue flame | A blue flame climbs the logs with a shower of sparks. |
| Rainbow | Prism | A moving white beam splits into a fan of colors. |
| Maze | Trace path | A light follows the generated route from entrance to exit. |
| Christmas tree 3D | Light show | A cascade of lights starts at the star. |
| Mandelbrot | Julia set | A moving complex parameter reshapes a Julia fractal. |
| Day cycle | Fast day | A flock crosses the sky while one day passes. |
| Pulsar 3D | Open portal | The rings open and the pulsar starts a new orbit. |
| Tunnel 3D | Boost | The flight accelerates through the tunnel. |
| Atlas | Radar | A rotating sweep lights up other stops along the offline flight route. |
| Terrain flight | Fly gates | The camera flies through illuminated gates in the pass. |
| Black hole | Quasar | Two jets erupt along the axis of the accretion disk. |
| Jellyfish | Fish school | Silver and gold fish swim around the jellyfish at different depths. |
| Fireworks over the city | Finale | A heart-shaped shell opens over a volley of fireworks and their reflections. |
| Koi pond | Feeding time | Two koi dart toward falling food and send ripples across the pond. |
| Blue planet | Launch | A rocket lifts off and orbits the rotating planet above the clouds. |
| Aquarium | Shark! | Fish take cover and a shark swims across the reef. |
| Blue morpho | Butterfly swarm | The wings change color as a swarm of tiny butterflies takes flight. |
| Lighthouse | Thunderstorm | Rain and lightning sweep across the sea as the beacon turns. |
| Solar journey | Next planet | The camera flies through a burst of starlight to the next planet. |
| Neon rush | Nitro | Twin exhaust jets light up as you pass two more cars on the winding highway. |
| Dragon eye | Dragon fire | The pupil narrows, the iris turns molten gold and embers drift up the scales. |
| Midnight express | Sky rails | A steam train lifts off the viaduct onto a rainbow track above the valley. |
| Prism reactor | Core burst | The turning cube opens into 26 orbiting pieces, exposing its bright core. |
| Cosmic pinball | Multiball jackpot | Three extra balls trace colorful paths across the bumpers. |
| Device stats | Vitals | Three gauges display CPU usage, RAM usage and frame rate. |
| Network address | Beacon | A sweeping beacon shows the current Wi-Fi signal in dBm. |

The [web panel](../web/) bundles the HTML, CSS and JavaScript it needs. Control the clock from a phone without physical buttons. Sharing a browser tab for recording requires a compatible browser. Python is used for the HTTP tests and the optional device switch on the classic page.

### Christmas tree 3D

<img src="christmas.gif" alt="The rotating Christmas tree, lights and presents in falling snow" width="192">

Open **Gallery → Christmas tree 3D**. The tree rotates every 15 seconds at normal speed. Seven tiers of branches, glass ornaments, presents and a spiral of lights share a depth buffer. Tap **Light show** to send a wave down the branches and release sparks from the star. The effect lasts five seconds at 1× speed. The scene keeps its original `santree` ID so favorites and playlists continue to work.

Solid surfaces use a softer shadow curve so the two-plane panel can show darker branches. On the extended PWM profile this also compensates for dimming down to 32/255 (about 13%). Below that level more pixels switch off to keep dimming. The outer edges keep their antialiasing and the sky stays black between snowflakes.

## Pixel Studio

Open **Studio → Photo & video** and choose a file from your phone or drop one onto the desktop editor. The browser decodes the original locally. Only silent, uncompressed 64 × 64 RGB frames reach the clock when you press **Show on clock**. The Pi keeps the clip in memory. It never needs a video decoder.

![Pixel Studio with a cropped looping planet animation, a timeline and framing controls](studio.png)

1. Choose **Fill** to cover the square or **Fit** to keep the entire image. Drag to reframe, pinch or use **Zoom**, rotate in 90° steps and adjust exposure, contrast and saturation. The preview uses the logical frame before the device rotation and physical brightness settings.
2. For video, set the start time, loop length and frame rate. Press play to check the exact sampled frames. Scrub to a frame to download a PNG or send it to **Pixels** for editing.
3. Use **Show for** to choose 5 seconds to 10 minutes of playback. Leave the tab open during conversion and transfer. You can cancel either step. The previous scene keeps playing until the clock has all frames. Once playback starts, you can close the browser. The previous scene returns after the timer or when you press **Stop**.
4. **Save** keeps a copy of the converted loop or photo in **Designs** on this browser. You can reopen, edit or remove it. There are slots for 12 media items, plus the 12 most recent pixel and text projects. Clearing site data removes these local copies. Device settings backups exclude them.

Clips are capped at 300 frames and 30 seconds. At 10, 15, 20 and 30 FPS the maximum loop lengths are 30, 20, 15 and 10 seconds. The file limits are 40 MiB for photos and 512 MiB for video. Decoding depends on browser and codec support. Try JPEG, PNG, WebP or an MP4 with H.264 video. For hand-drawn animations and GIF imports of up to four frames, use **Pixels**. **Text** creates a centered or scrolling message.

### Video links and YouTube

Open **Studio → Photo & video → YouTube or link**. You can also paste or drop a link directly onto the photo and video editor. Use your own footage or material you have permission to share.

- **Direct file** — Paste an HTTPS address ending in `.mp4`, `.webm`, `.mov` or `.m4v`. The browser loads up to 10 seconds at 15 FPS and opens the editor. The server must allow cross-origin video access (CORS). A sharing page, login page or protected stream cannot supply frames. Use the original local file if your host blocks access.
- **YouTube** — Paste a watch, Shorts, live, embed or `youtu.be` link. Studio first looks in **Designs** on this browser. If a clip matches the video ID, Studio opens the latest saved version. Otherwise the browser requests the public title, author and thumbnail from YouTube. The preview is a still. [YouTube's API rules](https://developers.google.com/youtube/terms/developer-policies) restrict video downloads. Studio does not download the movie. Search terms open YouTube results when you press Enter or **Search on YouTube**.
- **From your phone** — Use **Choose video or recording** for an original or authorized video. For your own uploads, see [YouTube Studio](https://support.google.com/youtube/answer/56100?hl=en). A timestamp such as `t=1m5s` sets the initial trim position if it falls inside the file.
- **From a desktop tab** — In Chrome or Edge over HTTPS or localhost, open and play your own video, then return to Studio. Select **Share tab and capture 10 s** and pick the tab in the [browser picker](https://developer.mozilla.org/en-US/docs/Web/API/MediaDevices/getDisplayMedia). A selection requires your approval. The capture takes 150 silent frames of the full tab. For a smaller area, choose **Share a tab**, drag a rectangle, set the length and frame rate, then press **Capture clip** or **Use a still frame**. Stay in Studio while recording. Sharing ends automatically. Whole screens, windows and audio tracks are rejected.

Check the crop and use **Show on clock** to send the converted frames. The original, link and search terms stay off the Pi. **Save** keeps the YouTube ID with the converted clip in this browser when you started from a video link. Open **Designs** to choose an earlier version.
