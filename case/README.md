# Clockpit+ desktop enclosure

A PETG enclosure for a 64×64 P2.5 RGB matrix, a Raspberry Pi Zero 2 W and an Adafruit RGB Matrix Bonnet. The assembled shell measures **182 × 182 × 83 mm**. Two removable feet tilt the display back by 8°. The front opening exposes the full matrix. There is 60 mm of space from the panel seat to the rear cover.

![Enclosure rendering with the Black hole animation](clockpit.png)

The rendering comes from the CAD model. The nominal assembly passed the digital clearance checks and the projects were sliced in Bambu Studio. A physical print and fit check on the specific S2 panel are still outstanding.

## Check the fit first

**Print [00-fit.3mf](bambu/00-fit.3mf) first.** The reference panel measures 160 × 160 × 17.6 mm, based on the [comparable Adafruit 3649 panel](https://www.adafruit.com/product/3649). S2 variants can have different rear frames and connector positions. The design accepts different matrix screw patterns. The Pi mounts use the 58 × 23 mm spacing in the [Zero 2 W mechanical drawing](https://datasheets.raspberrypi.com/rpizero2/raspberry-pi-zero-2-w-mechanical-drawing.pdf).

1. Fit the gauge across opposite edges of the rear frame. Rotate it 90° and check the other pair. Keep it clear of the LEDs and PCB components. The gauge spans 161.6 mm, giving 0.8 mm clearance per side. Use calipers to check any interference.
2. Measure from the rear frame seating surface to the tallest LED. The panel and mounting tape together must fit within 19.8 mm. Look for flat areas on the frame that accept 5–6 mm wide tape. Check that the connectors and components fit inside the 146.4 × 146.4 mm opening.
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

Gather four short plastic screws around 3 × 12 mm, four M2.5 × 14 mm screws with low-profile nuts, insulating washers, thin double-sided mounting tape for plastics (about 1 mm thick) and a cable tie up to 2.5 mm wide. Choose the Pi screw length to suit your standoffs and the space below the Bonnet. This enclosure is designed for desktop use.

1. Shut down the Pi and unplug power and USB. Dry-fit all parts and check connector clearances before applying tape.
2. Mount the Pi on the four 6 mm standoffs inside the rear cover. Insert the screws from the outside through the cover and standoffs. Keep metal hardware clear of both boards. The Bonnet should face the matrix. If space is tight, use suitable female-to-female spacers in place of the nuts.
3. Route the power plug through the nearer 20 × 31 mm opening. Use the adjacent slots for cable strain relief. Run the HUB75 ribbon to the panel input. Keep both the power and data cables free of compression and sharp bends. Check the [Bonnet wiring guide](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi/pinouts).
4. Mount the matrix from the front using strips of tape on the flat frame where it meets the perimeter ledge. Keep adhesive off the electronics and LEDs. Press only on the frame edges and center the panel. If there is too little flat contact area, adjust the ledge before bonding.
5. Hand-tighten the four rear corner screws. Check that the cover closes without compressing electronics or blocking the vents. Place the feet about 57 mm to each side of the centerline with the lower lip toward the screen. Check the temperature in **Device stats** after startup.

![Rear vents, power cable openings and Pi mounting points](rear.png)

## Adjust dimensions and validate the model

[model.py](model.py) uses millimeters. The main parameters are `PANEL`, `GAP`, `DEPTH`, `LEDGE` and `SEAT`. For a different panel thickness, also change the reference solid in `assembly`. Running the script overwrites the generated parts and assembly. It checks solid validity, watertight meshes and collisions in the nominal assembly.

```sh
python -m pip install cadquery==2.8.0 trimesh==5.2.6
python model.py
```

On Windows, [slice_p2s.py](slice_p2s.py) uses the local Bambu Studio installation. It writes editable 3MF projects, reopens and slices them for verification, and saves the estimates as JSON. It leaves printing to the operator.

```powershell
foreach ($file in Get-ChildItem -LiteralPath parts -Filter '*.stl') {
    python slice_p2s.py $file.FullName -o bambu --walls 4 --infill 15
}
```
