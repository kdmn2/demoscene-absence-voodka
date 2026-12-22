"""Run the whole demo headless: every scene must draw, in order, and exit cleanly."""
import pathlib
import struct
import subprocess
import sys
import tempfile

STARTS = [0x0000, 0x0400, 0x0B40, 0x0D40, 0x1400, 0x1B40, 0x1C40, 0x2040, 0x2708]
FRAME = 64000 + 768

with tempfile.TemporaryDirectory() as directory:
    subprocess.run([sys.argv[1], "--headless", "--record", directory], check=True, timeout=600)
    meta = (pathlib.Path(directory) / "frames.meta").read_bytes()
    records = list(struct.iter_unpack("<QI", meta[8:]))
    distinct = [set() for _ in range(8)]
    with open(pathlib.Path(directory) / "frames.raw", "rb") as raw:
        for _, modpos in records:
            pixels = raw.read(FRAME)
            assert len(pixels) == FRAME, "frames.raw is shorter than frames.meta"
            for scene in range(8):
                if STARTS[scene] <= modpos < STARTS[scene + 1]:
                    distinct[scene].add(hash(pixels))
        assert not raw.read(1), "frames.raw is longer than frames.meta"

positions = [modpos for _, modpos in records]
assert positions == sorted(positions), "music position went backwards"
for scene, frames in enumerate(distinct, 1):
    print(f"P{scene}: {len(frames)} distinct frames")
    assert len(frames) > 50, f"P{scene} is not animating"
