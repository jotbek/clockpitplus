"""Check the first two layers above each of the four S2 screw recesses.

For the centered P2S project with a 0.20 mm layer height, 0.4 mm nozzle
and relative extrusion. Only reads the local slice, no printer connection.
"""
import argparse
import re
from pathlib import Path
from zipfile import ZipFile

from panel_s2 import ACCESS, LOW, SLOT_W, X, Y

CENTER=128.
BEARINGS=[(CENTER+i*X,CENTER+j*Y) for i in (-1,1) for j in (-1,1)]


def check_layer(lines, index):
    passes={p:0 for p in BEARINGS}
    previous=None
    extruding=False
    for line in lines:
        if not line.startswith(("G0 ","G1 ","G2 ","G3 ")):
            continue
        fields={key:float(v) for key,v in re.findall(r"([XYE])(-?[0-9.]+)",line.split(";")[0])}
        if "X" not in fields and "Y" not in fields:
            continue
        pos=(fields.get("X",(previous or (0,0))[0]),fields.get("Y",(previous or (0,0))[1]))
        current=fields.get("E",0)>0
        if previous and current:
            for x,y in BEARINGS:
                x0,y0=previous[0]-x,previous[1]-y
                x1,y1=pos[0]-x,pos[1]-y
                if max(abs(x0),abs(y0))>12:
                    continue
                across=ACCESS/2-.28
                slit=SLOT_W/2-.28
                if (not extruding and abs(x0)<across and abs(y0)<(7.5 if index==1 else slit)):
                    raise ValueError(f"Unanchored start on layer {index} at {previous}")
                if index==1 and min(x0,x1)<-across and max(x0,x1)>across and abs(y1-y0)<.2:
                    passes[x,y]+=1
                if (index==2 and min(y0,y1)<-slit and max(y0,y1)>slit and
                        abs(x0)<ACCESS/2 and abs(x1-x0)<.2):
                    passes[x,y]+=1
        previous=pos
        extruding=current
    if min(passes.values())<2:
        raise ValueError(f"Missing straight bridge paths on layer {index}, counts {passes}")
    print(f"Layer {index} at Z={LOW+.2*index:.1f} mm, straight passes {list(passes.values())}")


def verify(path):
    layers={1:[],2:[]}
    index=0
    with ZipFile(path) as archive,archive.open("Metadata/plate_1.gcode") as stream:
        for raw in stream:
            if raw.startswith(b"; Z_HEIGHT: "):
                height=float(raw.split(b":",1)[1])
                index=round((height-LOW)/.2)
                if index>2:
                    break
            if index in layers:
                layers[index].append(raw.decode("ascii",errors="replace"))
    for number,lines in layers.items():
        check_layer(lines,number)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("slice",type=Path)
    verify(parser.parse_args().slice)
