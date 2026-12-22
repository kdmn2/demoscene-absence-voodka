"""Compare one scene with the frames frozen from the Windows port, bit for bit.

P2 and P5 have complete timing traces, so a whole stream is compared by hash.
Every scene also has a few sampled frames, but only a log of the retraces that
presented something. Filling the gaps reproduces nearly all samples; the exact
retrace on which the music position changed is off by one in some places, so
both readings are tried.
"""
import csv
import hashlib
import pathlib
import subprocess
import sys
import tempfile

FRAME = 64000 + 768
STREAMS = {"p2": (0x0400, 0x0502), "p5": (0x1600, 0x1620)}
KNOWN_MISSES = {
    # Captured before commit 7c0abac restored the original 2/2/4 rotation of
    # P1. Undoing that one change reproduces both frames exactly.
    "p1_brighten_start", "p1_exit",
    # The water carries its whole history, which the sparse log cannot restore.
    "p5_live_water_mid",
}

voodka, baseline, scene = sys.argv[1], pathlib.Path(sys.argv[2]), sys.argv[3]


def rows(name):
    with open(baseline / name, newline="") as file:
        return list(csv.DictReader(file))


def replay(timeline, *options):
    with tempfile.TemporaryDirectory() as directory:
        subprocess.run([voodka, "--headless", "--scene", scene[1], "--timeline-replay", timeline,
                        "--record", directory, *options], check=True, timeout=120)
        return (pathlib.Path(directory) / "frames.raw").read_bytes()


def sparse_timeline(shift):
    known = {int(r["vbl_frame"]) + shift: int(r["modpos"])
             for r in rows(f"metadata/{scene}.frames.csv")}
    last = max(known)
    position, lines = known[last], []
    for frame in range(last, 0, -1):
        position = known.get(frame, position)
        lines.append(f"{frame} 0 {position} 0\n")
    lines.reverse()
    lines += [f"{last + i} 0 {0x2900} 0\n" for i in range(1, 6)]   # ends the scene
    return "".join(lines)


failed = False
if scene in STREAMS:
    first, last = STREAMS[scene]
    expected = next(r for r in rows("metadata/exact-timeline-hashes.csv") if r["scene"] == scene)
    raw = replay(baseline / "metadata" / expected["fixture"],
                 "--record-from", str(first), "--record-through", str(last))
    # The baseline recorder read the clock at present time and so stopped a few
    # frames earlier within the last music row; compare the frames it has.
    raw = raw[:int(expected["raw_bytes"])]
    same = hashlib.sha256(raw).hexdigest() == expected["raw_sha256"]
    print(f"stream: {len(raw) // FRAME} of {expected['frames']} frames, "
          f"{'identical' if same else 'DIFFERENT'}")
    failed |= not same

seen = set()
for shift in (-1, 0):
    with tempfile.NamedTemporaryFile("w", suffix=".txt") as file:
        file.write(sparse_timeline(shift))
        file.flush()
        raw = replay(file.name)
    seen |= {hashlib.sha256(raw[i:i + FRAME]).hexdigest() for i in range(0, len(raw), FRAME)}
for sample in rows("manifest.csv"):
    if sample["run_id"] != scene:
        continue
    name, found = sample["sample_id"], sample["raw_sha256"] in seen
    print(f"{name}: {'identical' if found else 'known miss' if name in KNOWN_MISSES else 'MISSING'}")
    failed |= not found and name not in KNOWN_MISSES
sys.exit(failed)
