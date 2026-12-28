"""Export an editable Bambu Studio P2S project, reopen it locally and validate one plate.

python slice_p2s.py part.stl -o out
The default outputs are part.3mf and part.slice.json. Add --keep-sliced to
retain a separate part.gcode.3mf. The source STL and installed presets are read-only.
"""
import argparse
import json
import math
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path

import trimesh


EXE = Path("C:/Program Files/Bambu Studio/bambu-studio.exe")
PRINTER = "Bambu Lab P2S 0.4 nozzle"
PROCESS = "0.20mm Standard @BBL P2S"
FILAMENT = "Generic PETG @BBL P2S"
BED = "Textured PEI Plate"


def flatten(path):
    """CLI imports need explicit parent settings and included G-code templates."""
    data = json.loads(path.read_text(encoding="utf-8-sig"))
    parent = data.pop("inherits", None)
    inherited = flatten(path.with_name(parent + ".json")) if parent else {}
    for template in data.pop("include", []):
        inherited.update(flatten(path.with_name(template + ".json")))
    inherited.update(data)
    return inherited


def run_studio(exe, work, *args):
    # result.json is the reliable status channel for the Windows GUI build.
    result = work / "result.json"
    result.unlink(missing_ok=True)
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = subprocess.SW_HIDE
    command = [exe, "--orient", "0", "--arrange", "0", "--outputdir", work, *args]
    proc = subprocess.run(command, cwd=work, capture_output=True, timeout=600,
                          startupinfo=startup, creationflags=subprocess.CREATE_NO_WINDOW)
    status = json.loads(result.read_text(encoding="utf-8-sig")) if result.exists() else {}
    if proc.returncode or status.get("return_code") != 0:
        detail = status.get("error_string") or proc.stderr.decode(errors="replace")[-1200:]
        raise RuntimeError(f"Bambu Studio exit {proc.returncode}, {detail or 'missing result.json'}")
    return status


def write_presets(exe, work, walls, infill, supports):
    root = exe.parent / "resources/profiles/BBL"
    settings = []
    for kind, name in (("machine", PRINTER), ("process", PROCESS), ("filament", FILAMENT)):
        config = flatten(root / kind / (name + ".json"))
        if kind == "process":
            config.update(wall_loops=str(walls), curr_bed_type=BED,
                          enable_support="1" if supports else "0")
            if infill is not None:
                config["sparse_infill_density"] = f"{infill}%"
        target = work / f"{kind}.json"
        target.write_text(json.dumps(config), encoding="utf-8")
        settings.append(target)
    return settings


def verify(project, walls, sliced, *, items=1, plates=1):
    with zipfile.ZipFile(project) as archive:
        config = json.loads(archive.read("Metadata/project_settings.config"))
        expected = {
            "printer_settings_id": PRINTER, "print_settings_id": PROCESS,
            "filament_settings_id": [FILAMENT], "filament_type": ["PETG"],
            "nozzle_diameter": ["0.4"], "wall_loops": str(walls), "layer_height": "0.2",
            "curr_bed_type": BED, "printable_area": ["0x0", "256x0", "256x256", "0x256"],
        }
        for key, value in expected.items():
            if config.get(key) != value:
                raise ValueError(f"{project.name} setting {key} is {config.get(key)!r}, expected {value!r}")
        if float(config["filament_density"][0]) <= 0 or len(config["machine_start_gcode"]) < 300:
            raise ValueError("Incomplete material or machine profile")
        # A build item and a component can each have a separate transform.
        model = ET.fromstring(archive.read("3D/3dmodel.model"))
        if len(model.findall(".//{*}item")) != items:
            raise ValueError(f"Expected {items} build items")
        for node in model.iter():
            if "transform" in node.attrib:
                basis = list(map(float, node.attrib["transform"].split()[:9]))
                if basis != [1,0,0, 0,1,0, 0,0,1]:
                    raise ValueError(f"Unexpected rotation or scale in {project.name}")
        gcode = {name for name in archive.namelist() if name.endswith(".gcode")}
        expected = {f"Metadata/plate_{i+1}.gcode" for i in range(plates)} if sliced else set()
        if gcode != expected:
            raise ValueError("Unexpected project type or plate count")
        if not sliced:
            return
        meta = ET.fromstring(archive.read("Metadata/slice_info.config"))
        records = meta.findall("./plate")
        if len(records) != plates:
            raise ValueError(f"Expected {plates} plate records")
        results = []
        for i, record in enumerate(records, start=1):
            plate = {node.get("key"): node.get("value") for node in record.findall("metadata")}
            if plate.get("index") != str(i):
                raise ValueError("Unexpected plate order")
            results.append(plate_info(archive, i, plate, config))
        return results if plates > 1 else results[0]


def plate_info(archive, index, plate, config):
    if plate.get("outside") != "false":
        raise ValueError("Object outside the printable area")
    with archive.open(f"Metadata/plate_{index}.gcode") as stream:
        header = stream.read(1024).decode("utf-8", errors="replace")
    return {
        "studio": re.search(r"; BambuStudio ([^\r\n]+)", header).group(1),
        "layers": int(re.search(r"total layer number: (\d+)", header).group(1)),
        "support_used": plate.get("support_used") == "true",
        "infill": config["sparse_infill_density"],
        "nozzle_c": float(config["nozzle_temperature"][0]),
        "bed_c": float(config["textured_plate_temp"][0]),
        "density_g_cm3": float(config["filament_density"][0]),
    }


def slice_part(stl, out, *, walls=4, infill=None, supports=False, keep_sliced=False, exe=EXE):
    stl, out, exe = Path(stl).resolve(), Path(out).resolve(), Path(exe).resolve()
    if stl.suffix.lower() != ".stl" or not stl.is_file():
        raise ValueError(f"Expected a single STL file, got {stl}")
    if walls < 1 or (infill is not None and not 0 <= infill <= 100):
        raise ValueError("Check walls and infill")
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="p2s-", dir=Path(__file__).parent.resolve()) as temp:
        work = Path(temp)
        settings = write_presets(exe, work, walls, infill, supports)
        # Centre by translation only. Auto-arranging can rotate the part.
        mesh = trimesh.load_mesh(stl, process=False)
        if mesh.is_empty or not all(0 < n <= 256.001 for n in mesh.extents):
            raise ValueError(f"Empty or oversized object, extents {mesh.extents}")
        size = mesh.extents.tolist()
        mesh.apply_translation([128-mesh.bounds[:,0].mean(), 128-mesh.bounds[:,1].mean(),
                                -mesh.bounds[0,2]])
        source = work / stl.name
        mesh.export(source)
        project = work / "editable.3mf"
        sliced = work / "validation.3mf"
        run_studio(exe, work, "--load-settings", f"{settings[0]};{settings[1]}",
                   "--load-filaments", settings[2], "--export-3mf", project.name, source)
        verify(project, walls, False)
        # Reload the exact project being delivered. No settings are passed on this run.
        result = run_studio(exe, work, "--slice", "0", "--export-3mf", sliced.name, project)
        info = verify(sliced, walls, True)
        plate, = result["sliced_plates"]
        obj, = plate["objects"]
        bbox = obj["bbox"]
        for axis, key in enumerate(("width", "depth", "height")):
            if not math.isclose(size[axis], bbox[key], abs_tol=.02):
                raise ValueError(f"Part dimensions changed during slicing, {size} versus {bbox}")
        grams = sum(f["total_used_g"] for f in plate["filaments"])
        seconds = round(plate["total_predication"])
        if not grams > 0 or not seconds > 0 or result["wall_loops"] != walls:
            raise ValueError("Invalid slice statistics")
        info.update(stl=stl.name, project=stl.stem+".3mf", printer=PRINTER, process=PROCESS,
                    filament=FILAMENT, bed=BED, layer_mm=.2, walls=walls,
                    size_mm=[round(v,3) for v in size], grams=round(grams,3), seconds=seconds,
                    duration=f"{seconds//3600}:{seconds//60%60:02}:{seconds%60:02}",
                    warning=plate.get("warning_message", ""))
        shutil.copyfile(project, out / info["project"])
        if keep_sliced:
            shutil.copyfile(sliced, out / (stl.stem+".gcode.3mf"))
        (out / (stl.stem+".slice.json")).write_text(
            json.dumps({**info, "studio_result":result}, indent=2), encoding="utf-8")
        return info


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stl", type=Path)
    parser.add_argument("-o", "--out", type=Path, default=Path(__file__).parent / "out")
    parser.add_argument("--walls", type=int, default=4)
    parser.add_argument("--infill", type=int, help="Override the Standard profile percentage")
    parser.add_argument("--supports", action="store_true")
    parser.add_argument("--keep-sliced", action="store_true")
    args = parser.parse_args()
    print(json.dumps(slice_part(**vars(args)), indent=2))
