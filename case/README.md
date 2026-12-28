# Clockpit+ desktop enclosure

A PETG enclosure for a 64×64 P2.5 RGB matrix, a Raspberry Pi Zero 2 W and an Adafruit RGB Matrix Bonnet. The assembled shell measures **182 × 182 × 83 mm**. Two removable feet tilt the display back by 8°. The front opening exposes the full matrix. There is 60 mm of space from the panel seat to the rear cover.

![Enclosure rendering with the Black hole animation](clockpit.png)

The CAD model passed nominal clearance checks and the projects were sliced in Bambu Studio. The first 161.6 mm gauge has been printed and fits both axes of one S2 with slight clearance. The insert offset from the edge, thread size and assembled enclosure still need a physical fit check.

## Screw-on S2 version

| Print order | 3D preview | Bambu Studio project |
| --- | --- | --- |
| 1 · Test the insert offset | [Corner gauge](parts/00-s2-corner.stl) | [00-s2-corner.3mf](bambu/00-s2-corner.3mf) |
| 2 · Choose this body for the brass inserts | [S2 body](parts/01-body-s2.stl) | [01-body-s2.3mf](bambu/01-body-s2.3mf) |
| 3 · Close the enclosure | [Back](parts/02-back.stl) | [02-back.3mf](bambu/02-back.3mf) |
| 4 · Tilt it on a desk | [Both feet](parts/03-feet.stl) | [03-feet.3mf](bambu/03-feet.3mf) |

On a phone, open a 3D preview in the browser. Download the corresponding project with **Download raw file** and open it in Bambu Studio on a computer.

The [S2 body](bambu/01-body-s2.3mf) uses four mounting tabs along two opposite edges. It accepts the original back and feet and keeps the 161.6 mm pocket. Use either this body or the original adhesive version. The small holes in the original **00-fit** gauge are for testing cover screws.

**Print [00-s2-corner](bambu/00-s2-corner.3mf) before the screw-on body.** The two insert centers on the same edge of the reference S2 measure **90 mm apart**. The design centers this pair on a 160 mm edge, placing each center 35 mm from the nearest corner along that edge. The 6 mm inset from the edge is an estimate from a photograph, giving 148 mm between opposite rows. Check the inset with the gauge before committing to a large print. The slots are 9.4 × 5.6 mm.

<img src="s2-corner.png" alt="The corner gauge resting over two brass inserts with the raised lips outside the frame" width="420"> <img src="s2-body.png" alt="Rear view with the cover removed. Three screws are shown installed and the last slot is open to show the insert." width="420">

The renders show the alignment on a simplified rear frame. The CAD model omits the detailed PCB, wiring and connectors.

1. Shut down the Pi and unplug DC and USB. Support the panel by its frame, keeping pressure off the LEDs. Place the printed L over a rear corner. Its raised lips wrap around the outside. Leave about 0.8 mm of clearance at each lip to simulate the centered panel.
2. Check both brass centers through the slots. Repeat on the other corners. The gauge must sit flat on the plastic frame without pressing on components. If either center is obscured, measure the center spacing along one edge and the center-to-edge offset. Adjust `SPACING` and `INSET` in [panel_s2.py](panel_s2.py) and print another gauge.
3. Confirm the insert thread and usable depth separately. The slot size describes clearance only. Use four matching machine screws with flat bearing surfaces and suitable washers of about 10 mm outside diameter. Allow 3.6 mm for the tab, plus the washer and the verified thread engagement. Leave clearance at the bottom of the insert. Never force a screw or use a cover screw in a brass insert.
4. Seat the panel from the front. Before installing the rear cover, start all four screws by hand from inside the housing, through the tabs and into the inserts. Tighten gently in a diagonal pattern. The S2 version needs no mounting tape. Follow the common Pi, cable and foot instructions below.

| S2 plate | PETG | P2S estimate |
|---|---:|---:|
| [00-s2-corner](bambu/00-s2-corner.3mf) · 50 × 50 × 7.6 mm | 5.6 g | 20 min |
| [01-body-s2](bambu/01-body-s2.3mf) · four slotted tabs | 285.1 g | 6 h 56 min |
| S2 body, back and pair of feet, excluding gauges | 384.8 g | about 10 h 4 min |

Use the supplied 0.20 mm layer profile and orientation. The first two layers above the screw recess bridge in perpendicular directions. Changing layer height, orientation or adaptive slicing can remove this feature. The [S2 STEP assembly](assembly-s2.step) positions the panel directly against the tabs. [STL and STEP parts](parts/) are also available.

## Check the fit first

**Print [00-fit.3mf](bambu/00-fit.3mf) first.** The reference panel measures 160 × 160 × 17.6 mm, based on the [comparable Adafruit 3649 panel](https://www.adafruit.com/product/3649). S2 variants can have different rear frames and connector positions. The design accepts different matrix screw patterns. The Pi mounts use the 58 × 23 mm spacing in the [Zero 2 W mechanical drawing](https://datasheets.raspberrypi.com/rpizero2/raspberry-pi-zero-2-w-mechanical-drawing.pdf).

1. Fit the gauge across opposite edges of the rear frame. Rotate it 90° and check the other pair. Keep it clear of the LEDs and PCB components. The gauge spans 161.6 mm, giving 0.8 mm clearance per side. Use calipers to check any interference.
2. Measure from the rear frame seating surface to the tallest LED. The panel must fit within 19.8 mm. For the adhesive version include the thickness of the tape and look for flat areas on the frame that accept 5–6 mm wide strips. Check that connectors and components fit inside the 146.4 × 146.4 mm opening and clear the four local tabs on the S2 body.
3. Try a screw in the smaller hole (Ø2.5 mm). The larger hole (Ø3.6 mm) matches the cover clearance hole. Adjust the CAD parameters before printing the body if needed. Scaling the entire assembly also changes the Pi mounting pattern.

## Print projects

Open each file as a project in Bambu Studio. Each contains one plate in its print orientation. The profiles use a **Bambu Lab P2S, 0.4 mm nozzle, Generic PETG, textured PEI plate, 0.20 mm layers, four walls, 15% infill and no supports**. Confirm that the plate and filament match your printer. Use the temperatures recommended by your filament manufacturer.

| Project | Orientation and parts | PETG | Print time |
| --- | --- | ---: | ---: |
| [00-fit](bambu/00-fit.3mf) | Gauge on its flat side | 7.5 g | 21 min |
| [01-body](bambu/01-body.3mf) | Body with rear rim on the plate | 279.6 g | 6 h 39 min |
| [02-back](bambu/02-back.3mf) | Rear cover with standoffs up | 72.0 g | 2 h 17 min |
| [03-feet](bambu/03-feet.3mf) | Both feet on their sides | 27.7 g | 51 min |
| **Complete enclosure excluding gauge** | **Three plates** | **379.3 g** | **9 h 47 min** |

These estimates come from reopening and slicing each project in Bambu Studio 02.09.02.65. Use [03-foot.3mf](bambu/03-foot.3mf) to print a single replacement foot. The [parts directory](parts/) contains STL and STEP files. The [STEP assembly](assembly.step) shows the placement of the feet and the electronics reference volumes. Check cable and plug clearances separately.

## Assembly

Gather four short screws for plastics around 3 × 12 mm for the cover, four M2.5 × 14 mm screws with low-profile nuts, insulating washers and a cable tie up to 2.5 mm wide. For the matrix, use the matching machine screws and washers described above with the S2 body or thin double-sided mounting tape for plastics (about 1 mm thick) with the original body. Choose the Pi screw length to suit your standoffs and the space below the Bonnet. This enclosure is designed for desktop use.

1. Shut down the Pi and unplug power and USB. Dry-fit all parts and check connector clearances.
2. Mount the Pi on the four 6 mm standoffs inside the rear cover. Insert the screws from the outside through the cover and standoffs. Keep metal hardware clear of both boards. The Bonnet should face the matrix. If space is tight, use suitable female-to-female spacers in place of the nuts.
3. Route the power plug through the nearer 20 × 31 mm opening. Use the adjacent slots for cable strain relief. Run the HUB75 ribbon to the panel input. Keep both the power and data cables free of compression and sharp bends. Check the [Bonnet wiring guide](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi/pinouts).
4. For the original **01-body**, mount the matrix from the front using strips of tape on the flat frame where it meets the perimeter ledge. Keep adhesive off the electronics and LEDs. Press only on the frame edges and center the panel. If there is too little flat contact area, adjust the ledge before bonding. For **01-body-s2**, use the four tabs described above.
5. Hand-tighten the four rear corner screws. Check that the cover closes without compressing electronics or blocking the vents. Place the feet about 57 mm to each side of the centerline with the lower lip toward the screen. Check the temperature in **Device stats** after startup.

![Rear vents, power cable openings and Pi mounting points](rear.png)

## Adjust dimensions and validate the model

[model.py](model.py) uses millimeters. The main parameters are `PANEL`, `GAP`, `DEPTH`, `LEDGE` and `SEAT`. For a different panel thickness, also change the reference solid in `assembly`. Running the script overwrites the generated parts and assembly. It checks solid validity, watertight meshes and collisions in the nominal assembly.

```sh
python -m pip install cadquery==2.8.0 trimesh==5.2.6
python model.py
python panel_s2.py
```

On Windows, [slice_p2s.py](slice_p2s.py) uses the local Bambu Studio installation. It writes editable 3MF projects, reopens and slices them for verification, and saves the estimates as JSON. It leaves printing to the operator.

```powershell
foreach ($file in Get-ChildItem -LiteralPath parts -Filter '*.stl') {
    python slice_p2s.py $file.FullName -o bambu --walls 4 --infill 15
}
```

For the screw-on variant, verify the local slice at the four bridge locations. This check expects the centered P2S plate generated by the script. It inspects the paths on the first two layers over the recesses. Keep the printer-specific G-code local.

```powershell
python slice_p2s.py parts/01-body-s2.stl -o bambu --walls 4 --infill 15 --keep-sliced
python check_s2_slice.py bambu/01-body-s2.gcode.3mf
```
