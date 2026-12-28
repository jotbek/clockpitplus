"""Parametric desktop case for one 64x64 matrix. Millimetres, Z up for printing."""
from pathlib import Path
from math import sin, cos, radians
import cadquery as cq
import trimesh

OUT = Path(__file__).parent / "parts"
PANEL = 160.0
GAP = 0.8                  # nominal clearance per side
POCKET = PANEL + 2*GAP
DEPTH = 19.8               # includes the thickness of the mounting tape
SEAT = 60.0                # space from inner face of lid to panel support
LEDGE = 7.6
SIDE = 182.0
WALL = 3.2
LID = 3.2
HEIGHT = SEAT + DEPTH
BOLT = 83.0
POSTS = [(i*BOLT,j*BOLT) for i in (-1,1) for j in (-1,1)]
PI = [(i*29,j*11.5) for i in (-1,1) for j in (-1,1)]
ANGLE = 8.0
assert SIDE-POCKET >= 14 and DEPTH>=8 and SEAT>=45


def rounded(z, side, radius):
    a=side/2
    b=a-radius
    return (cq.Workplane('XY',origin=(0,0,z)).moveTo(-b,-a).lineTo(b,-a)
        .radiusArc((a,-b),-radius).lineTo(a,b).radiusArc((b,a),-radius)
        .lineTo(-b,a).radiusArc((-a,b),-radius).lineTo(-a,-b)
        .radiusArc((-b,-a),-radius).close().val())


def profile(*sections):
    return cq.Solid.makeLoft([rounded(*s) for s in sections],ruled=True)


def peg(x,y,r,z,h):
    return cq.Solid.makeCylinder(r,h,cq.Vector(x,y,z))


def slot(x,y,length,width,angle=0):
    return (cq.Workplane('XY',origin=(x,y,-1)).slot2D(length,width,angle)
            .extrude(LID+2).val())


def shell():
    # Build rear edge on bed. An inward ramp supports the entire panel ledge.
    h=HEIGHT
    body=profile((0,SIDE-1.2,9.4),(.6,SIDE,10),(h-12,SIDE,10),
                 (h-11,SIDE-2,9),(h-10,SIDE-2,9),(h-9,SIDE,10),
                 (h-2.4,SIDE,10),(h,SIDE-4.8,7.6))
    bore=SIDE-2*WALL
    throat=POCKET-2*LEDGE
    void=profile((-1,bore,6.8),(SEAT-24,bore,6.8),
                 (SEAT-2.8,throat,3.8),(SEAT+.2,throat,3.8))
    pocket=profile((SEAT,POCKET,1.3),(h-1,POCKET,1.3),(h+.5,POCKET+3,2.8))
    body=body.cut(void).cut(pocket)
    # Cylindrical posts overlap both side walls. A blind pilot is open on the bed.
    for x,y in POSTS:
        body=body.fuse(peg(x,y,5.8,0,20)).cut(peg(x,y,1.25,-1,16))
    return body.clean()


def lid():
    from vents import check, slots, stencil
    check()
    # Face on the bed, Pi mounting pillars pointing upwards.
    back=profile((0,SIDE-2,9),(1,SIDE,10),(LID-.6,SIDE,10),(LID,SIDE-1.2,9.4))
    cuts=[peg(x,y,1.8,-1,LID+2) for x,y in POSTS]
    for x,y in PI:
        back=back.fuse(peg(x,y,3.2,LID-.2,6.2))
        cuts.append(peg(x,y,1.45,-1,LID+9))
    for x,y,length,width in slots():
        cuts.append(slot(x,y,length,width,90))
    # The exterior is face down on the bed. Mirror X exactly once so
    # both lines read left to right from behind the assembled clock.
    for area in stencil():
        contour=[(-x,y) for x,y in list(area.exterior.coords)[:-1]]
        cuts.append(cq.Workplane("XY",origin=(0,0,-1)).polyline(contour)
                    .close().extrude(LID+2).val())
    for sign in (-1,1):
        # Either handedness of the Pi. A plug passes through the large aperture.
        cuts += [slot(sign*66,0,31,20,90)]
        for y in (-6,6):
            cuts += [slot(sign*49,y,7,3.0)]
    return back.cut(*cuts).clean()


def stand():
    # Profile in XY. X grows from rear to front and Y points up in use.
    a=radians(ANGLE)
    reach=HEIGHT+LID
    def p(x,y):
        return (round(x*cos(a)-y*sin(a),5),round(6+x*sin(a)+y*cos(a),5))
    points=[(-14,0),(-14,2),p(-6.2,8),p(-1.6,8),p(-.6,7),p(-.6,0),
            p(reach+.6,0),p(reach+.6,5.4),p(reach+1.6,6.4),p(reach+6.6,6.4),
            (reach+12,3),(reach+12,0)]
    return (cq.Workplane('XY').polyline(points).close().extrude(18)
            .faces('>Z or <Z').edges().chamfer(.55).val())


def gauge():
    # U-profile to test both outside dimensions before committing to a full print.
    a,b=POCKET/2,SIDE/2
    pts=[(-b,0),(b,0),(b,DEPTH+2.4),(a,DEPTH+2.4),(a,2.4),
         (-a,2.4),(-a,DEPTH+2.4),(-b,DEPTH+2.4)]
    g=cq.Workplane('XY').polyline(pts).close().extrude(9).val()
    return g.cut(peg((a+b)/2,11,1.25,-1,11)).cut(peg(-(a+b)/2,11,1.8,-1,11))


def export(name,part):
    assert part.isValid() and len(part.Solids())==1, name
    path=OUT/(name+'.stl')
    cq.exporters.export(part,str(path),tolerance=.025,angularTolerance=.12)
    cq.exporters.export(part,str(path.with_suffix('.step')))
    mesh=trimesh.load_mesh(path)
    assert mesh.is_volume and mesh.body_count==1 and mesh.is_winding_consistent,name
    assert min(mesh.bounds[0,2],0)>-.001 and max(mesh.extents)<246
    assert abs(mesh.volume/part.Volume()-1)<.001
    print(name, mesh.extents.round(2), round(mesh.volume/1000,2), 'cm3',flush=True)


def assembly(parts, filename='assembly.step', panel_offset=1.0, angle=ANGLE):
    # Standing on the two feet. Global axes in the STEP are X right, Y front, Z up.
    # Right-handed CAD axes require flipping X in the motion from the print position.
    adjustable='03-tilt-base' in parts
    if adjustable:
        from tilt import CENTER, WIDTH, corner, key_at
        if angle not in (0,8,16):
            raise ValueError("Choose 0, 8 or 16 degrees")
        origin=corner(angle)
        center,width=CENTER,WIDTH
        base=parts['03-tilt-base']
        insert=key_at(parts['03-tilt-key'],angle)
    else:
        if angle!=ANGLE:
            raise ValueError("The fixed feet support only the original angle")
        origin=(0.,6.)
        center,width=57.,18.
        base=parts['03-foot']
    def pose(p):
        return (p.translate((0,SIDE/2,LID)).rotate((0,0,0),(1,0,0),90-angle)
                .rotate((0,0,0),(0,0,1),180).translate((0,*origin)))
    def foot_at(part,x):
        return (part.rotate((0,0,0),(1,0,0),90)
                .rotate((0,0,0),(0,0,1),90).translate((x-width/2,0,0)))
    model=cq.Assembly(name='ClockpitPlus')
    charcoal=cq.Color(.15,.17,.19)
    copper=cq.Color(.93,.39,.14)
    fixed=[('Housing',pose(parts['01-body']),charcoal),
           ('Back',pose(parts['02-back'].translate((0,0,-LID))),charcoal)]
    for label,x in (('A',-center),('B',center)):
        fixed.append(('Foot-'+label,foot_at(base,x),charcoal if adjustable else copper))
        if adjustable:
            fixed.append(('Key-'+label,foot_at(insert,x),copper))
    # Envelopes for checking nominal fit only. Cables and plugs are not modelled.
    def envelope(x,y,z,offset):
        return pose(cq.Solid.makeBox(x,y,z,(-x/2,-y/2,offset)))
    refs=[('Panel-reference',envelope(PANEL,PANEL,17.6,SEAT+panel_offset),cq.Color(.05,.06,.07)),
          ('Pi-stack-reference',envelope(65,30,34,6),cq.Color(.13,.41,.27))]
    bodies=fixed+refs
    for i,(name,p,color) in enumerate(bodies):
        model.add(p,name=name,color=color)
        for other,q,_ in bodies[:i]:
            assert p.intersect(q).Volume()<.01, (name,other)
        assert p.BoundingBox().zmin>=-.001, name
    if filename:
        model.export(str(OUT.parent/filename))
    print(f'Nominal fit verified at {angle:g} degrees',flush=True)


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    parts={'00-fit':gauge(),'01-body':shell(),'02-back':lid(),'03-foot':stand()}
    for name,part in parts.items():
        export(name,part)
    foot=trimesh.load_mesh(OUT/'03-foot.stl')
    pair=trimesh.util.concatenate([foot,foot.copy().apply_translation([0,31,0])])
    assert pair.is_volume and pair.body_count==2
    pair.export(OUT/'03-feet.stl')
    assembly(parts)
