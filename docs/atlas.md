# Atlas

[User guide](guide.md) · [Display protocol](../deploy/README.md#atlas-transport)

Select **Gallery → Clockpit+ → Atlas**. The clock flies between 14 cities without a phone or internet connection. **Radar** sweeps the region for other stops. Atlas occupies the former Northern lights slot and keeps the ID `aurora` so existing favorites, timers and playlists still work.

## Explore a street

1. Tap **Open map** on the Control page. The map opens over Warsaw and mirrors the square view on the LED panel.
2. Enter a street and city, then press **Search**. The camera flies to the first result. Tap the place name beside the LED preview to choose another match. You can also paste decimal coordinates in latitude, longitude order, for example `50.0616, 19.9374`.
3. Tap **3D** to switch between an overhead map and a tilted view. Select **Terrain** in the mountains or try **Alps**. Use **Orbit** for a continuous camera move. Touch the map to take over.
4. **Pin view on LED** leaves the final picture in the Pi's memory. **Resume tour** clears it. Closing without pinning restores the previous view. Hiding the tab ends live control.

<img src="atlas-mobile.png" width="310" alt="The Palace of Culture in Warsaw in the 3D control view, with the 64 by 64 output below">

Map data from [OpenFreeMap](https://openfreemap.org/), [© OpenMapTiles](https://openmaptiles.org/) and [© OpenStreetMap contributors](https://www.openstreetmap.org/copyright).

| Move | Phone | Computer |
|---|---|---|
| Pan | Drag with one finger | Drag |
| Zoom | Pinch or spread two fingers | Scroll the wheel |
| Rotate | Twist two fingers | Drag horizontally with the right button |
| Tilt | Slide two fingers together up or down | Drag vertically with the right button |
| Mark a spot | Tap | Click |
| Reset bearing | Tap the compass | Click the compass |

Labels stay on the controller. Roads and water use distinct colors on the matrix. The live preview shows the RGB frame before physical rotation, brightness and HUB75 color conversion. Live and pinned views suspend the automatic clock overlay, slideshow and timed effects. A scene change or reboot clears the pin.

## What runs where

The browser needs WebGL 2 and internet access for interactive maps. It draws building footprints using available height information and can add shaded elevation data. These are stylized shapes. Building detail, height accuracy and address coverage vary by location. If the network or WebGL is unavailable, the Pi can still run its built-in tour.

- **Offline tour** uses [Natural Earth](https://www.naturalearthdata.com/about/terms-of-use/) public-domain country outlines. Run `python3 tools/atlas-land.py` to recreate the packed table from the pinned 5.1.1 release.
- **Streets and buildings** use [OpenFreeMap](https://openfreemap.org/quick_start/) vector tiles, the [OpenMapTiles schema](https://openmaptiles.org/schema/) and [OpenStreetMap data under the ODbL](https://www.openstreetmap.org/copyright). The browser requests tiles for the viewed region.
- **Elevation** uses [Mapzen terrain tiles on AWS](https://registry.opendata.aws/terrain-tiles/). Open the information button under the map for provider credits and [source licences](https://github.com/tilezen/joerd/blob/master/docs/attribution.md).
- **Search** uses [Photon by komoot](https://github.com/komoot/photon#demo-server) for occasional searches. Only a submitted text query goes to the geocoder. Avoid private addresses. Coordinates are parsed in the browser. Results are cached in memory for the session. For heavier use, configure your own service in `web/atlas.js` and update the origin allowlist in `src/http.cpp`.
- **Renderer** uses [MapLibre GL JS 6.23.1](https://github.com/maplibre/maplibre-gl-js/releases/tag/v6.23.1). The [licence and third-party notices](../web/maplibre/LICENSE.txt) accompany the unmodified browser files. The panel loads them from the Pi only when the map opens.

The Pi receives RGB pixels and a session identifier. An image of a distinctive location may itself reveal where you are looking. Frames, camera coordinates and search text are never written to the Pi's settings. The map preview remains visible to other authorized viewers of the same display.
