"""Screw-on body for the S2 rear frame. The printed corner fit the reference panel."""
import cadquery as cq
from model import (PANEL, POCKET, GAP, SIDE, SEAT, WALL, LEDGE, OUT,
                   assembly, export, lid, peg, shell)

# Distances in mm, measured to the center of each brass insert.
SPACING = 90.0              # measured between inserts on the same S2 edge
INSET = 6.0                 # nominal, slot fit confirmed on the reference S2 panel
TAB = 3.6                   # 18 layers at 0.20 mm, also used in the test print
SLOT_L, SLOT_W = 9.4, 5.6   # overall length and width
ACCESS = 15.6               # bridge between lateral supports
EAR = 22.0
Y = PANEL/2-INSET
X = SPACING/2
NEAR = Y-7.5
FAR = POCKET/2
LOW = SEAT-TAB
assert X-EAR/2 > 20 and X+EAR/2 < NEAR
assert 5 <= INSET <= 7.5 and FAR-Y >= 5.5
assert SLOT_L/2 < ACCESS/2-2 and SLOT_W/2 < FAR-Y-2
assert EAR >= ACCESS+6


def box(x0,y0,z0,x1,y1,z1):
    return cq.Solid.makeBox(x1-x0,y1-y0,z1-z0,(x0,y0,z0))


def opening(x,y,z,angle=0):
    return (cq.Workplane("XY",origin=(x,y,z-1)).slot2D(SLOT_L,SLOT_W,angle)
            .extrude(TAB+2).val())


def corner():
    """Positive X/Y corner. Lay flat on the back of the panel, lips pointing down."""
    extent = FAR+3.2
    low = X-EAR/2
    # A thin L-shaped fence repeats the full-size pocket and seating thickness.
    foot = box(low,NEAR,0,extent,extent,TAB).fuse(box(NEAR,low,0,extent,extent,TAB))
    edges = box(low,FAR,TAB,extent,extent,TAB+4).fuse(box(FAR,low,TAB,extent,extent,TAB+4))
    # Fill just the inside radius of the front pocket on the two fences.
    r=1.3
    fillet=box(FAR-r,FAR-r,TAB,FAR,FAR,TAB+4).cut(peg(FAR-r,FAR-r,r,TAB-1,6))
    result=foot.fuse(edges).fuse(fillet)
    result=result.cut(opening(X,Y,0)).cut(opening(Y,X,0,90)).clean()
    # Keep the long side of the slot parallel to the adjacent outer edge.
    return result.translate((-low,-low,0))


def s2_body():
    body=shell()
    bore=SIDE/2-WALL
    # Wedges approach each mounting ear from either side. A clear path from
    # the rear gives the driver and washer a flat recess inside the old ramp.
    start=LOW-(bore+.3-NEAR)*1.17
    for x in (-X,X):
        wedge=(cq.Workplane("YZ",origin=(x-EAR/2,0,0))
               .polyline([(bore+.3,start),(bore+.3,SEAT),(NEAR,SEAT),(NEAR,LOW)])
               .close().extrude(EAR).val())
        pocket=box(x-ACCESS/2,NEAR-1,-1,x+ACCESS/2,FAR+1,LOW)
        hole=opening(x,Y,LOW)
        # A plain rounded opening here would start as a closed path in midair.
        # Leave a long slit on the first 0.20 mm bridge layer so both straight
        # sides land on the two ribs. The second layer spans just the slot width.
        first=box(x-ACCESS/2,Y-SLOT_W/2,LOW-1,x+ACCESS/2,Y+SLOT_W/2,LOW+.20)
        second=box(x-SLOT_L/2,Y-SLOT_W/2,LOW-1,x+SLOT_L/2,Y+SLOT_W/2,LOW+.40)
        for sign in (-1,1):
            def place(part):
                return part if sign>0 else part.mirror("XZ")
            body=body.fuse(place(wedge)).cut(place(pocket)).cut(place(hole))
            body=body.cut(place(first)).cut(place(second))
    return body.clean()


def inspect(body,gauge):
    # Test the nominal insert and the four corners of a conservative M4
    # tolerance box. The checks describe clearance only, not the thread size.
    assert abs(POCKET-PANEL-2*GAP)<1e-6
    assert NEAR < FAR-LEDGE
    clear=box(-PANEL/2,-PANEL/2,SEAT,PANEL/2,PANEL/2,SEAT+17.6)
    assert body.intersect(clear).Volume()<.001
    low=X-EAR/2
    def check_clear(shape,item,description):
        assert shape.intersect(item).Volume()<.001, description
    for x in (-X,X):
        for y in (-Y,Y):
            for dx,dy in [(0,0),(-1.5,-.5),(-1.5,.5),(1.5,-.5),(1.5,.5)]:
                # A continuous 10 mm envelope tests washer, head and driver access.
                check_clear(body,peg(x+dx,y+dy,5,-1,LOW+1),"driver or washer")
                check_clear(body,peg(x+dx,y+dy,2,LOW-1,TAB+2),"shaft")
                if x>0 and y>0:
                    for gx,gy in [(x+dx,y+dy),(y+dy,x+dx)]:
                        check_clear(gauge,peg(gx-low,gy-low,2,-1,TAB+2),"gauge")
            # Confirm a real flat washer seat at each slot, not just an open bore.
            washer=peg(x,y,5,LOW,.1)
            assert body.intersect(washer).Volume()>2.4
            assert body.intersect(peg(x,y,5,LOW+.6,.1)).Volume()>3.1
    print("S2 access and nominal panel envelope verified",flush=True)


def s2_assembly(body,back,foot,insert):
    parts={"01-body":body,"02-back":back,"03-tilt-base":foot,"03-tilt-key":insert}
    for angle in (0,8,16):
        assembly(parts,filename="assembly-s2.step" if angle==8 else None,
                 panel_offset=0,angle=angle)


if __name__=="__main__":
    from tilt import base, key
    OUT.mkdir(exist_ok=True)
    coupon=corner()
    export("00-s2-corner",coupon)
    body=s2_body()
    inspect(body,coupon)
    export("01-body-s2",body)
    s2_assembly(body,lid(),base(),key())
