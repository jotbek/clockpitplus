# Clockpit+ desktop enclosure

[**Download the complete S2 project for Bambu Studio**](https://raw.githubusercontent.com/jotbek/clockpitplus/main/case/bambu/ClockpitPlus-S2-P2S.3mf) · [Project file](bambu/ClockpitPlus-S2-P2S.3mf) · [Assembly STEP](assembly-s2.step) · [Slice report](bambu/ClockpitPlus-S2-P2S.slice.json)

The 182 × 182 × 83 mm shell takes a 160 mm P2.5 panel, a Pi Zero 2 W and an RGB Matrix Bonnet. The two-line `clockpit+` / `by jbk` stencil forms part of the rear vents.

<img src="clockpit.png" width="49%" alt="Clockpit+ on adjustable feet at 8 degrees"> <img src="rear.png" width="49%" alt="Rear vents and the two-line stencil viewed from outside">

## One project, three plates

Open the [3MF](bambu/ClockpitPlus-S2-P2S.3mf) **as a project** in Bambu Studio on a computer. On a phone, use the part previews below or download the project for later. The file contains six editable pieces and one filament profile. Orange highlights the two removable keys in the illustrations.

| Plate and browser preview | Contents | PETG | Estimate |
| --- | --- | ---: | ---: |
| 1 · [S2 body](parts/01-body-s2.stl) | Four slotted tabs, rear rim down | 285.1 g | 6 h 56 min |
| 2 · [Back](parts/02-back.stl) | Outside face down, Pi posts up | 72.8 g | 2 h 38 min |
| 3 · [Feet and keys](parts/03-tilt-pair.stl) | Two bases and two keys printed on their sides | 37.6 g | 1 h 14 min |
| **Complete set** | **Six parts** | **395.5 g** | **10 h 48 min** |

Bambu Studio 02.09.02.65 reopened and sliced the exported project with the **P2S, 0.4 mm nozzle, Generic PETG, textured PEI plate, 0.20 mm layers, four walls, 15% infill and no supports**. Check your filament and bed before printing. Keep the orientation and layer height. The first two layers above each screw recess bridge in perpendicular directions. The inside view of the cover shows reversed lettering.

## Fit and assembly

The printed [width gauge](bambu/00-fit.3mf) fit the reference S2 on both axes with slight clearance. The printed [corner gauge](bambu/00-s2-corner.3mf) lined up with its brass inserts. Both gauges are separate from the complete project. The full enclosure and stand still need a physical fit and stability check.

<img src="s2-corner.png" width="49%" alt="The corner gauge locates two brass inserts"> <img src="s2-body.png" width="49%" alt="Rear view with three fasteners installed and one open tab">

1. Shut down the Pi and unplug DC and USB. Support the panel by its frame. For a different S2, check both gauges first. The pocket is 161.6 mm wide and 19.8 mm deep. The model assumes a 17.6 mm panel, 90 mm insert spacing along an edge and a nominal 6 mm inset. Check that the rear components clear the 146.4 mm opening and four tabs.
2. Seat the matrix from the front. Start four matching machine screws by hand from behind. Each tab is 3.6 mm thick with a 9.4 × 5.6 mm slot. Allow for a flat washer about 10 mm across. **Verify the thread and usable depth on your panel** before choosing screw length. Leave space at the bottom of the insert. Tighten diagonally and gently.
3. Fit the Pi on the four 6 mm cover posts. The [Zero 2 W mounting pattern](https://datasheets.raspberrypi.com/rpizero2/raspberry-pi-zero-2-w-mechanical-drawing.pdf) is 58 × 23 mm. Check M2.5 × 14 mm screws, low-profile nuts and insulating washers against the actual stack. Keep metal clear of both boards. The Bonnet faces the matrix.
4. Route the plug through the nearer 20 × 31 mm opening. The adjacent slots take a cable tie up to 2.5 mm wide. Connect the [separate power harness and HUB75 ribbon](../docs/setup.md#wire-the-matrix). Dry-fit the cover without pinching cables. The seat is 60 mm from the inside face of the cover. The STEP reference volumes omit cables and plugs.
5. Hand-tighten the back with four plastic screws around 3 × 12 mm. Check the fit in the small gauge hole first. Keep vents clear and check **Device stats** after startup.

## Tilt settings

Place the feet 57 mm on each side of the centerline, with the long sloped ends toward the back. **Lift off the enclosure before changing both feet.** For 0° lay each key flat with the small rib up. For 8° or 16° insert the rounded end up, rib toward the back. Use the same slot on both feet. Check stability with the actual cables attached, especially at 16°.

<img src="tilt.svg" width="630" alt="Store the keys flat for 0 degrees, use the one-dot slot for 8 degrees and the two-dot slot for 16 degrees">

## Replacement parts and CAD

- Single plates for the [S2 body](bambu/01-body-s2.3mf), [cover](bambu/02-back.3mf) and [adjustable feet](bambu/03-tilt-pair.3mf). Individual [STL and STEP parts](parts/) include a [base](parts/03-tilt-base.stl) and a [key](parts/03-tilt-key.stl).
- The earlier [adhesive body](bambu/01-body.3mf), [fixed 8° feet](bambu/03-feet.3mf), [one fixed foot](bambu/03-foot.3mf) and [assembly](assembly.step) are separate options. Allow for 1 mm mounting tape on the flat plastic perimeter of the adhesive version.
- Adjust dimensions in [model.py](model.py), [panel_s2.py](panel_s2.py), [vents.py](vents.py) and [tilt.py](tilt.py). The scripts regenerate the models and check nominal clearances at all three angles.

```sh
python -m pip install cadquery==2.8.0 trimesh==5.2.6 shapely==2.2.0
python model.py
python tilt.py
python panel_s2.py
python tilt_guide.py
```

On Windows, run `python project_p2s.py` from this folder with Bambu Studio installed. It creates the editable project, reopens it without overrides, checks all plates and the four bridges, and retains only the project and estimates. To regenerate one plate, use `python slice_p2s.py parts/02-back.stl -o bambu --walls 4 --infill 15`.
