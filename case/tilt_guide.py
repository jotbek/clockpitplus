"""Generate a small side-view assembly card from the actual printed parts."""
from shapely import Polygon, union_all
import trimesh
from tilt import SLOTS, STORE, PARK, R, REACH, OUT, base_level, corner


def outline(name):
    mesh=trimesh.load_mesh(OUT/("03-tilt-"+name+".stl"))
    triangles=[Polygon(t[:, :2]) for t in mesh.triangles]
    solid=union_all([p for p in triangles if p.area>1e-6],grid_size=.001)
    coords=solid.simplify(.05).exterior.coords
    return "M"+" ".join(f"{x:g},{y:g}" for x,y in coords)+"Z"


def guide():
    lines=['''<svg xmlns="http://www.w3.org/2000/svg" width="920" height="1000" viewBox="0 0 920 1000" role="img" aria-labelledby="title description">
<title id="title">Three angles for Clockpit+</title>
<desc id="description">Side view, screen to the right. Lift off the enclosure first. Stow the key flat for zero degrees. Use the one-dot slot for eight degrees and the two-dot slot for sixteen. The small ridge faces back.</desc>
<rect width="920" height="1000" rx="22" fill="#f3f5f6"/>
<defs>
<linearGradient id="fade" x2="0" y2="1"><stop stop-color="#f3f5f6"/><stop offset="1" stop-color="#f3f5f6" stop-opacity="0"/></linearGradient>''',
           f'<path id="base" d="{outline("base")}" fill="#243340"/>',
           f'<path id="key" d="{outline("key")}" fill="#fa702a" stroke="#ad4722" stroke-width=".34"/>',
           '''<clipPath id="window"><rect width="126" height="51" x="-26" y="-2"/></clipPath>
</defs>
<g font-family="Arial, Helvetica, sans-serif" fill="#1e303d">
<text x="44" y="58" font-weight="700" font-size="32">Tilt settings</text>
<g font-size="20" letter-spacing="2" fill="#435a6b" font-weight="700">
<text x="270" y="58">BACK</text>
<text x="868" y="58" text-anchor="end">SCREEN →</text></g>''']
    for i,angle in enumerate([0,8,16]):
        bottom=345+282*i
        label=['Store flat','One dot','Two dots'][i]
        x,y=corner(angle)
        pos=(f"translate({SLOTS[angle]} {base_level(angle)})" if angle else
             f"translate({STORE} {PARK+R}) rotate(-90)")
        lines.append(f'''<path d="M44 {bottom-262} H876" stroke="#c6d1d9" stroke-width="2"/>
<text x="44" y="{bottom-126}" font-size="65" font-weight="700">{angle}°</text>
<text x="46" y="{bottom-76}" font-size="30" fill="#475e70">{label}</text>
<g transform="translate(380 {bottom}) scale(5.1 -5.1)" clip-path="url(#window)">
<g transform="translate({x:.4f} {y:.4f}) rotate({angle})">
<path d="M0 0H{REACH}V80H0Z" fill="#becdd6" stroke="#8599a8" stroke-width=".35"/>
<path d="M{REACH-3} 6V80" stroke="#478096" stroke-width="2.6"/>
</g>
<use href="#key" transform="{pos}"/>
<use href="#base"/>
<g fill="#e1e9ed"><circle cx="53" cy="2.4" r="1.15"/><circle cx="57" cy="2.4" r="1.15"/><circle cx="70.5" cy="2.4" r="1.15"/></g>
<path d="M-25 -.6H96" stroke="#718491" stroke-width=".48"/>
</g>
<rect x="232" y="{bottom-250}" width="660" height="73" fill="url(#fade)"/>''')
    lines.append('''<rect x="45" y="943" width="25" height="25" rx="5" fill="#fa702a"/>
<text x="87" y="964" font-size="25">Lift off the case first. Set both keys to the same position.</text>
</g></svg>''')
    return "\n".join(lines)+"\n"


if __name__=="__main__":
    (OUT.parent/"tilt.svg").write_text(guide(), encoding="utf-8", newline="\n")
