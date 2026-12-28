#!/usr/bin/env python3
"""Build a private PrBoom core for the optional Clockpit+ controller.

The working tree of the engine stays untouched. Only the launch arguments
and a small check for the sound-effects-only build differ from upstream.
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
            out.write("\nRETRO_API unsigned retro_clockpit_sfx(void)\n"
                      "{\n   return nomusicparm ? 1u : 0u;\n}\n")
        insert_after(tree / "libretro/link.T", "retro_api_version;",
                     "\n      retro_clockpit_sfx;")
        cmd = ["make", f"-j{max(args.j, 1)}", "platform=unix", "HAVE_HW_RENDER=0",
               "HAVE_HW_GL=0", "HAVE_HW_VULKAN=0"]
        if os.getenv("CC"):
            cmd += ["CC=" + os.environ["CC"], "LD=" + os.environ["CC"]]
        subprocess.run(cmd, check=True, cwd=tree)
        symbols = subprocess.run(["nm", "-D", "--defined-only", "prboom_libretro.so"],
                       cwd=tree, check=True, stdout=subprocess.PIPE,
                       text=True).stdout
        if " retro_clockpit_sfx" not in symbols:
            raise RuntimeError("The core does not export the sound mode check")
        for src, name in (("prboom_libretro.so", "clockpit-prboom.so"),
                          ("libretro/libretro-common/include/libretro.h", "libretro.h"),
                          ("COPYING", "COPYING")):
            shutil.copyfile(tree / src, args.output / (name + ".new"))
            (args.output / (name + ".new")).replace(args.output / name)
        print(f"Built PrBoom {REVISION} in {args.output}")


if __name__ == "__main__":
    main()
