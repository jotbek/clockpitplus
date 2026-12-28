#!/usr/bin/env python3
"""Build a private PrBoom core for the optional Clockpit+ controller.

The working tree of the engine stays untouched. The private build adds
launch arguments, an effects-only check and a read-only status query.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

REVISION = "d8d620e2fbf52b7d728ac06274dc1adb41ddbd84"


def insert_after(path, marker, addition):
    source = path.read_text()
    if source.count(marker) != 1:
        raise RuntimeError(f"Unrecognized upstream layout in {path.name}")
    path.write_text(source.replace(marker, marker + addition))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path, help="Local libretro-prboom Git checkout")
    parser.add_argument("--output", type=Path, default=Path("build/game-core"))
    parser.add_argument("-j", type=int, default=1)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output) as tmp:
        tree = Path(tmp)
        # Extract tracked source from the exact revision, excluding the duplicate
        # resource archive. The core already embeds its own support data.
        with tempfile.TemporaryFile() as tar:
            subprocess.run(["git", "-C", str(args.checkout), "archive", REVISION,
                            "Makefile", "Makefile.common", "Makefile.prboomdata",
                            "COPYING", "src", "libretro", "deps", "tools", "data",
                            ":(exclude)src/prboom.wad"], stdout=tar, check=True)
            tar.seek(0)
            subprocess.run(["tar", "-xf", "-"], cwd=tree, stdin=tar, check=True)
        core = tree / "libretro/libretro.c"
        flags = ["-nomusic", "-skill", "2", "-warp", "1"]
        insert_after(core, 'argv[argc++] = strdup("prboom");', "".join(
            f'\n   argv[argc++] = strdup("{flag}");' for flag in flags))
        # The frontend checks this symbol before loading any content and checks
        # the engine flag before running its first frame.
        with core.open("a") as out:
            out.write(r'''
#include "../src/d_items.h"
RETRO_API unsigned retro_clockpit_sfx(void)
{
   return nomusicparm ? 1u : 0u;
}

/* Return the height above the classic status strip, or zero in menus.
   Keep the engine's types and data inside the core. */
RETRO_API unsigned retro_clockpit_status(int *values)
{
   const player_t *p;
   unsigned ammo = NUMAMMO;
   if (!values || gamestate != GS_LEVEL || menuactive != mnact_inactive ||
       (unsigned)displayplayer >= MAXPLAYERS || !playeringame[displayplayer])
      return 0;
   p = &players[displayplayer];
   if (!p->mo)
      return 0;
   if (weaponinfo && (unsigned)p->readyweapon < NUMWEAPONS)
      ammo = weaponinfo[p->readyweapon].ammo;
   values[0] = p->health;
   values[1] = p->armorpoints;
   values[2] = ammo < NUMAMMO ? p->ammo[ammo] : -1;
   return viewheight > 0 ? (unsigned)viewheight : 1u;
}
''')
        insert_after(tree / "libretro/link.T", "retro_api_version;",
                     "\n      retro_clockpit_sfx;\n      retro_clockpit_status;")
        cmd = ["make", f"-j{max(args.j, 1)}", "platform=unix", "HAVE_HW_RENDER=0",
               "HAVE_HW_GL=0", "HAVE_HW_VULKAN=0"]
        if os.getenv("CC"):
            cmd += ["CC=" + os.environ["CC"], "LD=" + os.environ["CC"]]
        subprocess.run(cmd, check=True, cwd=tree)
        symbols = subprocess.run(["nm", "-D", "--defined-only", "prboom_libretro.so"],
                       cwd=tree, check=True, stdout=subprocess.PIPE,
                       text=True).stdout
        for symbol in ("retro_clockpit_sfx", "retro_clockpit_status"):
            if " " + symbol not in symbols:
                raise RuntimeError(f"Missing core export {symbol}")
        for src, name in (("prboom_libretro.so", "clockpit-prboom.so"),
                          ("libretro/libretro-common/include/libretro.h", "libretro.h"),
                          ("COPYING", "COPYING")):
            shutil.copyfile(tree / src, args.output / (name + ".new"))
            (args.output / (name + ".new")).replace(args.output / name)
        print(f"Built PrBoom {REVISION} in {args.output}")


if __name__ == "__main__":
    main()
