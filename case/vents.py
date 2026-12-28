"""Two-line ventilation stencil, seen from outside the enclosure. Units in mm."""
import math
from shapely import affinity
from shapely.geometry import LineString, Point, box
from shapely.ops import unary_union

MAIN = "clockpit+"
BYLINE = "by jbk"


def arc(x, y, radius, start, end):
    return [(x+radius*math.cos(math.radians(a)), y+radius*math.sin(math.radians(a)))
            for a in [start+(end-start)*i/round(abs(end-start)/5)
                      for i in range(round(abs(end-start)/5)+1)]]


def stroke(points, width=3.8):
    return LineString(points).buffer(width/2, quad_segs=12)


def glyph(c):
    # Open counters leave the centers of o, p and b attached to the lid.
    if c == "c":
        return stroke(arc(6,6,6,40,320))
    if c == "l":
        return stroke([(0,18), (0,3)] + arc(3,3,3,180,270)[1:] + [(4,0)])
    if c == "o":
        return unary_union([stroke(arc(6,6,6,122,238)), stroke(arc(6,6,6,-58,58))])
    if c == "k":
        return unary_union([stroke([(0,18),(0,0)]),stroke([(10,12),(0,5)]),
                            stroke([(4.3,8),(10.8,0)])])
    if c in ("p","b"):
        stem=stroke([(0,-5.7 if c=="p" else 18),(0,6)])
        return unary_union([stem,stroke(arc(6,6,6,180,35)),stroke(arc(6,6,6,-35,-180))])
    if c == "i":
        return unary_union([stroke([(0,0),(0,11.3)]),Point(0,18).buffer(2.05,quad_segs=12)])
    if c == "t":
        return unary_union([stroke([(2.8,17),(2.8,4)]+arc(6.8,4,4,180,270)[1:]+[(8,0)]),
                            stroke([(0,11),(8,11)])])
    if c == "+":
        return unary_union([stroke([(0,7),(13,7)]),stroke([(6.5,.5),(6.5,13.5)])])
    if c == "y":
        return unary_union([stroke([(0,12),(5.5,.5)]),
                            stroke([(11,12),(4.5,-2.8),(2.8,-5.2),(1,-5.7)])])
    if c == "j":
        return unary_union([stroke([(5,11.3),(5,-1)]+arc(.3,-1,4.7,0,-90)[1:]+[(0,-5.7)]),
                            Point(5,18).buffer(2.05,quad_segs=12)])
    raise ValueError(c)


def line(text, scale, baseline, spacing):
    items=[]
    x=0
    for ch in text:
        if ch==" ":
            x+=7
            continue
        shape=affinity.scale(glyph(ch),scale,scale,origin=(0,0))
        shape=affinity.translate(shape,xoff=x-shape.bounds[0],yoff=baseline)
        items.append(shape)
        x=shape.bounds[2]+spacing
    return affinity.translate(unary_union(items),xoff=-(x-spacing)/2)


def stencil():
    text=unary_union([line(MAIN,1,51.7,3.45),line(BYLINE,.78,25.9,3.2)])
    return [p.simplify(.035,preserve_topology=True) for p in text.geoms]


def slots():
    # Keep the original bottom intake. The upper exhaust follows the top
    # edge, then turns down either side of the lettering.
    for i in range(-9,10):
        length=42-.21*i*i
        yield (8*i,-(74-length/2),length,4.4)
        yield (8*i,79,9,4.4)
    for sign in (-1,1):
        for i in range(5):
            yield (sign*(43+7.5*i),31.4,20.6,4.1)
        yield (sign*81,46.6,50.4,4.4)


def check():
    letters=stencil()
    shapes=letters.copy()
    for x,y,length,width in slots():
        run=(length-width)/2
        shapes.append(LineString([(x,y-run),(x,y+run)]).buffer(width/2))
    obstacles=[box(-34,-17,34,17)]
    for sign in (-1,1):
        obstacles.append(box(sign*66-11,-16,sign*66+11,16))
        obstacles.append(box(sign*49-4,-8,sign*49+4,8))
        for t in (-1,1):
            obstacles.append(Point(sign*83,t*83).buffer(5.8))
    distances=[]
    for i,shape in enumerate(shapes):
        assert shape.is_valid and not shape.interiors, i
        assert box(-85,-85,85,85).contains(shape)
        for j,other in enumerate(shapes[:i]+obstacles):
            gap=shape.distance(other)
            distances.append((gap,i,j))
    print("Minimum ligament or component clearance", min(distances))
    print("Letter cut area",round(sum(p.area for p in letters),1))
    original=2*sum(4.4*(42-.21*i*i-4.4)+math.pi*2.2**2 for i in range(-9,10))
    amount=sum(p.area for p in shapes)
    print("Vent area in mm2",round(original,1),"to",round(amount,1))
    assert min(distances)[0]>=2.0
    assert amount>=original
    outside=box(-91,-91,91,91).difference(unary_union(shapes))
    assert outside.geom_type=="Polygon" and outside.buffer(-.85).geom_type=="Polygon"


if __name__=="__main__":
    check()
