#!/usr/bin/env python3
"""Generate the reverse proxy's Clockpit page with a static link to Clockpit+."""

import argparse
from pathlib import Path


STYLE = """<style>
#clockpit-switch{border-bottom:1px solid var(--stroke);background:var(--bg)}
#clockpit-switch .shell{display:flex;align-items:center;gap:6px;min-height:44px;font-size:13px}
#clockpit-device{color:var(--mute);margin-right:8px}
#clockpit-switch :is(a,[aria-current]){display:inline-flex;align-items:center;justify-content:center;
  white-space:nowrap;gap:8px;min-height:34px;padding:0 12px;border-radius:9px;font-weight:600}
#clockpit-switch [aria-current]{background:var(--wash);color:var(--orange)}
#clockpit-switch a{color:var(--secondary);text-decoration:none}
#clockpit-switch a:hover{background:var(--raised);color:var(--ink)}
#clockpit-switch a:focus-visible{outline:2px solid var(--focus);outline-offset:2px}
#clockpit-switch svg{width:15px;height:15px}
#clockpit-switch small{font:11px var(--mono);letter-spacing:-.03em}
@media(max-width:480px){
  #clockpit-device{display:none}
  #clockpit-switch :is(a,[aria-current]){flex:1;min-height:40px;padding:0 3px;gap:6px}
  #clockpit-switch .shell{min-height:48px;gap:3px;font-size:12px}
}
</style>"""

# Keep this outside #nav and #dashboard, which the Pico hides until login.
SWITCH = """<nav id="clockpit-switch" aria-labelledby="clockpit-device">
  <div class="shell">
    <span id="clockpit-device" data-pl="Urządzenie">Device</span>
    <span aria-current="page">
      <svg viewBox="0 0 24 24" aria-hidden="true"><path d="m5 12 4 4L19 6"/></svg>
      Clockpit <small>16×16</small>
    </span>
    <a href="/plus/">Clockpit+ <small>64×64</small>
      <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M4 12h16m-7-7 7 7-7 7"/></svg>
    </a>
  </div>
</nav>"""


def patch(html):
    # Keep both site entry points in English until a visitor chooses Polish.
    # The classic page still honors an explicit language preference.
    html = html.replace(
        "getPref('language',navigator.language.toLowerCase().startsWith('pl')?'pl':'en')",
        "getPref('language','en')",
        1,
    )
    if '<nav id="clockpit-switch"' in html:
        return html
    header = '<header class="top">'
    if html.count(header) != 1 or html.count("</head>") != 1:
        raise ValueError("Expected the original Clockpit web/index.html with one top header")
    newline = "\r\n" if "\r\n" in html else "\n"
    for anchor, block in (("</head>", STYLE), (header, SWITCH)):
        html = html.replace(anchor, block.replace("\n", newline) + newline + anchor, 1)
    return html


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Original Clockpit web/index.html")
    parser.add_argument("output", type=Path, help="Separate HTML file served at /")
    args = parser.parse_args()
    try:
        if args.output.exists() and args.output.samefile(args.source):
            parser.error("Choose an output path separate from the original page")
        html = args.source.read_bytes().decode("utf-8")
        args.output.write_bytes(patch(html).encode("utf-8"))
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
