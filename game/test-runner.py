#!/usr/bin/env python3
"""Exercise the local libretro bridge. No pictures or audio are written."""
import array
import os
from pathlib import Path
import socket
import struct
import sys
import tempfile
import time
import zlib

root = Path(sys.argv[1]).resolve()
name = "doom2.wad" if (root / "doom2.wad").exists() else "freedoom2.wad"
left, right = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
with tempfile.TemporaryDirectory() as saves:
    pid = os.fork()
    if pid == 0:
        left.close()
        os.dup2(right.fileno(), 3, inheritable=True)
        os.set_inheritable(3, True)
        os.execl("build/clockpitplus-game", "clockpitplus-game", str(root), saves, name)
    right.close()
    left.settimeout(8)
    peak, samples, loud, motion, supply = 0, 0, 0, set(), set()
    started = time.monotonic()
    try:
        for i in range(125):
            held = 0 if i < 12 else 1 << (9 if i < 42 else 7 if i < 77 else 4)
            left.send(struct.pack("=HHHH", held, 0, 0, i))
            msg = left.recv(100000)
            palette = 12
            pixels = palette + 256*2
            samples_start = pixels + 320*200
            status = samples_start + 1024*4
            assert len(msg) == status+8, ("packet", len(msg))
            health, armor, ammo, acknowledged = struct.unpack_from("=hhhH", msg, status)
            assert struct.unpack_from("=I", msg, 8)[0] in (168, 200)
            if 6 <= i < 42:
                assert 0 <= health <= 200 and 0 <= armor <= 200 and ammo >= 0
                assert acknowledged <= i and i - acknowledged < 3
                supply.add(ammo)
            seq, count = struct.unpack_from("=II", msg)
            assert seq == i + 1 and count <= 1024, (seq, count)
            if i == 0:
                first = time.monotonic()
            if i >= 12:
                motion.add(zlib.crc32(msg[palette:samples_start]))
                colors = len(set(msg[pixels:samples_start]))
            pcm = array.array("h", msg[samples_start:samples_start+count*4])
            high = max(map(abs, pcm), default=0)
            if high:
                loud += 1
            peak = max(peak, high)
            samples += count
        elapsed = time.monotonic() - first
        print(f"Start {first-started:.3f}s | {124/elapsed:.2f} fps | {len(motion)} indexed frames "
              f"| {colors} indexed colors | {samples} stereo frames | {loud} audible packets | peak {peak}")
        assert len(motion) >= 30 and colors > 20 and peak > 256 and loud >= 4
        assert len(supply) > 1, "The counters must follow the actual shots"
        print(f"PASS  Real player telemetry, ammo {max(supply)} to {min(supply)}")
        assert abs(samples / 16000 - elapsed) < 0.3
        left.send(struct.pack("=HHI", 0, 0, 1))
        left.settimeout(.18)
        try:
            while left.recv(100000):
                pass
            raise AssertionError("exited during pause")
        except socket.timeout:
            pass
        left.send(struct.pack("=HHI", 0, 0, 0))
        left.settimeout(1)
        assert left.recv(100000)
    finally:
        left.close()
        _, status = os.waitpid(pid, 0)
        print("Player exit", os.waitstatus_to_exitcode(status))
    assert status == 0
