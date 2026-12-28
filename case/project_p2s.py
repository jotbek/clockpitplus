"""Build the three-plate Clockpit+ project and re-slice the exact exported file."""
import argparse
import json
import re
import shutil
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path

import trimesh

from check_s2_slice import verify as check_bridges
from slice_p2s import BED, EXE, FILAMENT, PRINTER, PROCESS, run_studio, verify, write_presets

CASE = Path(__file__).resolve().parent
PROJECT = "ClockpitPlus-S2-P2S"
# Source stem, copy label, X/Y offsets from the middle of the plate (mm).
LAYOUT = (
    ("01  S2 body", (("01-body-s2", "", 0, 0),)),
    ("02  Vented back", (("02-back", "", 0, 0),)),
    ("03  Tilt feet and keys", (
        ("03-tilt-base", "-A", -12, 18), ("03-tilt-base", "-B", -12, -18),
        ("03-tilt-key", "-A", 63, 18), ("03-tilt-key", "-B", 63, -18),
    )),
)


def arrange(work):
    plates, expected = [], {}
    for i, (name, parts) in enumerate(LAYOUT, 1):
        objects = []
        for source, suffix, x, y in parts:
            mesh = trimesh.load_mesh(CASE / "parts" / (source + ".stl"))
            if not mesh.is_volume or mesh.body_count != 1:
                raise ValueError(f"{source} must be a single watertight solid")
            # Export unrotated input triangles with only a translation.
            mesh = trimesh.load_mesh(CASE / "parts" / (source + ".stl"), process=False)
            mesh.apply_translation([128-mesh.bounds[:, 0].mean(), 128-mesh.bounds[:, 1].mean(),
                                    -mesh.bounds[0, 2]])
            part = source + suffix
            mesh.export(work / (part + ".stl"))
            expected[part] = mesh.extents
            objects.append(dict(path=part+".stl", count=1, filaments=[1],
                                pos_x=[float(x)], pos_y=[float(y)], pos_z=[0.0]))
        plates.append(dict(plate_index=i, plate_name=name, need_arrange=False, objects=objects))
    (work / "layout.json").write_text(json.dumps(dict(plates=plates)), encoding="utf-8")
    return expected


def check_layout(project):
    verify(project, 4, False, items=6, plates=3)
    with zipfile.ZipFile(project) as archive:
        if archive.testzip() is not None:
            raise ValueError("Invalid 3MF archive")
        config = json.loads(archive.read("Metadata/project_settings.config"))
        if config["sparse_infill_density"] != "15%" or config["enable_support"] != "0":
            raise ValueError("Expected 15% infill and no supports")
        for path in archive.namelist():
            if path.endswith((".xml", ".config", ".model", ".rels")):
                if re.search(rb"(?i)\b[a-z]:[\\/]|/home/|/mnt/|/users/", archive.read(path)):
                    raise ValueError(f"Local file path found in {path}")
        meta = ET.fromstring(archive.read("Metadata/model_settings.config"))
        records = meta.findall("plate")
        if len(records) != len(LAYOUT):
            raise ValueError("Unexpected number of plates")
        for i, (node, (name, pieces)) in enumerate(zip(records, LAYOUT), 1):
            values = {v.get("key"): v.get("value") for v in node.findall("metadata")}
            if (values["plater_id"] != str(i) or values["plater_name"] != name or
                    len(node.findall("model_instance")) != len(pieces) or
                    archive.getinfo(values["thumbnail_file"]).file_size < 500):
                raise ValueError(f"Unexpected contents of plate {i}")


def duration(seconds):
    return f"{seconds//3600}:{seconds//60%60:02}:{seconds%60:02}"


def export(exe, out):
    with tempfile.TemporaryDirectory(prefix="clockpit-p2s-") as tmp:
        work = Path(tmp)
        printer, process, material = write_presets(exe, work, 4, 15, False)
        expected = arrange(work)
        project = work / (PROJECT + ".3mf")
        run_studio(exe, work, "--load-settings", f"{printer};{process}",
                   "--load-filaments", material, "--load-assemble-list", "layout.json",
                   "--export-3mf", project.name)
        check_layout(project)
        # Reopen the delivery file without any preset or bed overrides.
        proof = work / "validation.gcode.3mf"
        result = run_studio(exe, work, "--slice", "0", "--export-3mf", proof.name, project)
        details = verify(proof, 4, True, items=6, plates=3)
        check_bridges(proof)
        if len(result["sliced_plates"]) != 3 or result["wall_loops"] != 4:
            raise ValueError("Incomplete slice or unexpected wall count")
        plates = []
        for i, (plate, info, (label, parts)) in enumerate(zip(result["sliced_plates"], details, LAYOUT), 1):
            if (plate["id"] != i or plate.get("warning_message") or info["support_used"] or
                    info["infill"] != "15%" or len(plate["filaments"]) != 1):
                raise ValueError(f"Check the slice on plate {i}")
            names = sorted(source+suffix for source, suffix, _, _ in parts)
            if sorted(o["name"].removesuffix("_1") for o in plate["objects"]) != names:
                raise ValueError(f"Wrong set of objects on plate {i}")
            for obj in plate["objects"]:
                size = expected[obj["name"].removesuffix("_1")]
                bounds = obj["bbox"]
                if abs(bounds["z"]) > .01 or any(abs(bounds[k]-v) > .02 for k, v in
                                                zip(("width", "depth", "height"), size)):
                    raise ValueError(f"Scale or bed placement mismatch for {obj['name']}")
            grams = plate["filaments"][0]["total_used_g"]
            seconds = round(plate["total_predication"])
            if not (grams > 0 and seconds > 0):
                raise ValueError("Invalid material or time estimate")
            plates.append(dict(name=label, parts=names, layers=info["layers"], grams=round(grams, 3),
                               seconds=seconds, duration=duration(seconds), support_used=False))
        seconds = sum(p["seconds"] for p in plates)
        summary = dict(project=project.name, studio=details[0]["studio"], printer=PRINTER,
                       process=PROCESS, filament=FILAMENT, bed=BED, layer_mm=.2, walls=4,
                       infill="15%", plates=plates, seconds=seconds, duration=duration(seconds),
                       grams=round(sum(p["grams"] for p in plates), 3))
        out.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(project, out / project.name)
        (out / (PROJECT+".slice.json")).write_text(json.dumps(summary, indent=2)+"\n",
                                                  encoding="utf-8", newline="\n")
        print(f"{project.name} · 3 plates · {summary['grams']} g · {summary['duration']}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("-o", "--out", type=Path, default=CASE / "bambu")
    cli.add_argument("--studio", type=Path, default=EXE)
    args = cli.parse_args()
    export(args.studio.resolve(), args.out.resolve())
