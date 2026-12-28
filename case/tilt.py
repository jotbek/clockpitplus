"""Two matching angled desktop feet and a pair of removable lift-out keys.

Local axes for a foot resting on the print bed are X from back to front,
Y up from the desk, Z across the foot. All dimensions in millimetres.
"""
from math import cos, radians, sin, tan
import cadquery as cq
import trimesh
from model import HEIGHT, LID, OUT, SIDE, SEAT, PANEL, export, peg

WIDTH = 18.
HEEL = 8.5
REST = 17.6
R = 4.8
HEAD = 21.5
SIDE_GAP = .30
REAR_STOP = (-3., 22.4)
SLOTS = {8:70.5, 16:55.}
CENTER = 57.
STORE = 16.9
PARK = 3.8
RIDGE = 2.
FINGERS = 2.8
PAD = .4
REACH = HEIGHT+LID


def base_level(angle):
    """The two round bearings share a tangent. Solve for the slot floor."""
    return REST+(SLOTS[angle]-HEEL)*tan(radians(angle))-HEAD


def prism(points, level, height):
    return (cq.Workplane("XZ",origin=(0,level,0)).polyline(points).close()
            .extrude(-height).val())


def base():
    # The round rear stop and the first bearing remain in contact at every
    # position. The low center bay accepts the key on its side at zero tilt.
    body=(cq.Workplane("XY").moveTo(-21,0).lineTo(-21,2.5)
        .lineTo(-6,18).lineTo(-6,REAR_STOP[1])
        .threePointArc((-3,REAR_STOP[1]+3),(0,REAR_STOP[1]))
        .lineTo(0,REST-R).lineTo(HEEL-R,REST-R)
        .threePointArc((HEEL,REST),(HEEL+R,REST-R))
        .lineTo(HEEL+R,11).lineTo(16.2,11).lineTo(16.2,PARK)
        .lineTo(39.1,PARK).lineTo(39.1,12).lineTo(43.1,16)
        .lineTo(76.1,16).lineTo(77.5,REST).lineTo(REACH+1.4,REST)
        .lineTo(REACH+1.4,22.3)
        .threePointArc((87.1,25),(89.8,22.3))
        .lineTo(92,1.8).lineTo(90.2,0).close().extrude(WIDTH)
        .faces(">Z or <Z").edges().chamfer(.4).val())
    for angle,x in SLOTS.items():
        w=R+SIDE_GAP
        notch=[(x-w,-1),(x+w,-1),(x+w,WIDTH+1),(x-w,WIDTH+1),
               (x-w,WIDTH/2+FINGERS+PAD),(x-w-RIDGE-PAD,WIDTH/2),
               (x-w,WIDTH/2-FINGERS-PAD)]
        body=body.cut(prism(notch,base_level(angle),25))
        # One dimple for 8 degrees, two for 16. A recess prints facing up.
        for dx in ((0,) if angle==8 else (-2,2)):
            body=body.cut(peg(x+dx,2.4,1.15,WIDTH-.8,1.8))
    return body.clean()


def key():
    part=(cq.Workplane("XY").moveTo(-R+.45,0).lineTo(R-.45,0)
          .lineTo(R,.45).lineTo(R,HEAD-R)
          .threePointArc((0,HEAD),(-R,HEAD-R))
          .lineTo(-R,.45).close().extrude(WIDTH)
          .faces(">Z or <Z").edges().chamfer(.35).val())
    # The triangular guide resists sideways motion. Both slopes print from
    # the bed up with no suspended shelves. It always points to the rear.
    z=WIDTH/2
    rib=prism([(-R+.3,z-FINGERS),(-R,z-FINGERS),(-R-RIDGE,z),
               (-R,z+FINGERS),(-R+.3,z+FINGERS)],.8,5.8)
    return part.fuse(rib).clean()


def key_at(part,angle):
    if angle==0:
        return part.rotate((0,0,0),(0,0,1),-90).translate((STORE,PARK+R,0))
    return part.translate((SLOTS[angle],base_level(angle),0))


def corner(angle):
    """Outer rear lower corner of the shell in a seated position."""
    c,s=cos(radians(angle)),sin(radians(angle))
    along=REAR_STOP[0]*c+REAR_STOP[1]*s+3
    normal=-HEEL*s+(REST-R)*c+R
    return (c*along-s*normal,s*along+c*normal)


def verify(foot,insert):
    assert HEAD-2*R>10
    for angle in (0,8,16):
        x,y=corner(angle)
        placed=key_at(insert,angle)
        c,s=cos(radians(angle)),sin(radians(angle))
        # Check an unchamfered envelope, including the lid and the bezel.
        case=(cq.Solid.makeBox(REACH,SIDE,WIDTH,(0,0,0))
              .rotate((0,0,0),(0,0,1),angle).translate((x,y,0)))
        assert foot.intersect(placed).Volume()<.001
        assert foot.intersect(case).Volume()<.001
        assert placed.intersect(case).Volume()<.001
        assert foot.distance(case)<.001
        if angle:
            assert placed.distance(case)<.001
            assert placed.distance(foot)<.001
            assert base_level(angle)>4.4 and 16-base_level(angle)>6
            assert abs((SLOTS[angle]-HEEL)*tan(radians(angle))-
                       (base_level(angle)+HEAD-REST))<.001
            # The wrong orientation cannot seat below the guide.
            wrong=insert.rotate((0,0,0),(0,1,0),180).translate(
                (SLOTS[angle],base_level(angle),WIDTH))
            assert foot.intersect(wrong).Volume()>1
        else:
            assert (case.distance(placed)>2 and placed.distance(foot)<.001)
        # Geometric support interval for vertical loading. This is a range
        # of assumed balance points, not a measured center of mass.
        rear=HEEL-R*s
        front=SLOTS[angle]-R*s if angle else 78.5
        margins=(x+38*c-101*s-rear, front-(x+66*c-78*s))
        assert min(margins)>2.0
        print(f"{angle:2d} deg, seat ({x:.2f},{y:.2f}), "
              f"projected margins {margins[0]:.1f}/{margins[1]:.1f} mm")
    return True


def set_mesh():
    foot=trimesh.load_mesh(OUT/"03-tilt-base.stl")
    pin=trimesh.load_mesh(OUT/"03-tilt-key.stl")
    parts=[]
    for i in range(2):
        parts.append(foot.copy().apply_translation([0,31*i,0]))
        parts.append(pin.copy().apply_translation([106,31*i,0]))
    assembly=trimesh.util.concatenate(parts)
    assert assembly.is_volume and assembly.body_count==4
    assembly.export(OUT/"03-tilt-pair.stl")


if __name__=="__main__":
    foot,insert=base(),key()
    verify(foot,insert)
    export("03-tilt-base",foot)
    export("03-tilt-key",insert)
    set_mesh()
