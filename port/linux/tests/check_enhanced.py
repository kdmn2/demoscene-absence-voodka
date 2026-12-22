"""Check the Enhanced renderer in short stretches of every scene.

There are no reference frames for it, so this checks what must hold anyway: the
result does not depend on the number of threads, and it is a refined version of
the original picture rather than a copy or something else.
"""
import pathlib
import subprocess
import sys
import tempfile

PIXELS = 320 * 200
# scene, first and last ModPos, whether the picture changes: 6 and 7 are 2D, and
# without lighting the shared renderer keeps the original object in scene 3
STRETCHES = [(1, 0x0210, 0x0216, True), (2, 0x0800, 0x0803, True), (3, 0x0C10, 0x0C16, False),
             (4, 0x1000, 0x1003, True), (5, 0x1A10, 0x1A13, True), (6, 0x1C00, 0x1C03, False),
             (7, 0x1D00, 0x1D03, False), (8, 0x2210, 0x2213, True)]


def record(scene, first, last, *options):
    with tempfile.TemporaryDirectory() as directory:
        subprocess.run([sys.argv[1], "--headless", "--scene", str(scene), "--modpos", str(first),
                        "--record", directory, "--record-from", str(first),
                        "--record-through", str(last), *options], check=True, timeout=120)
        rgba = pathlib.Path(directory) / "frames.rgba"
        return (rgba if rgba.exists() else pathlib.Path(directory) / "frames.raw").read_bytes()


def to_rgb(raw, frame):
    start = frame * (PIXELS + 768)
    palette = raw[start + PIXELS:start + PIXELS + 768]
    colors = [bytes((v * 255 + 31) // 63 for v in palette[i:i + 3]) for i in range(0, 768, 3)]
    return b"".join(colors[index] for index in raw[start:start + PIXELS])


failed = False
for scene, first, last, changes in STRETCHES:
    exact = record(scene, first, last)
    enhanced = record(scene, first, last, "--renderer", "enhanced", "--workers", "1")
    threaded = record(scene, first, last, "--renderer", "enhanced", "--workers", "4")
    frames = len(exact) // (PIXELS + 768)
    problems = []
    if frames == 0 or len(enhanced) != frames * PIXELS * 4:
        problems.append("wrong number of frames")
    else:
        if enhanced != threaded:
            problems.append("depends on the number of threads")
        # The last frame, as scenes open with a flash that hides the original.
        shown = enhanced[-PIXELS * 4:]
        shown = [value for i, value in enumerate(shown) if i % 4 != 3]
        original = to_rgb(exact, frames - 1)
        difference = sum(abs(a - b) for a, b in zip(shown, original)) / len(original)
        print(f"scene {scene}: {frames} frames, mean difference from the original {difference:.2f}")
        if (difference > 0) != changes:
            problems.append("enhanced nothing" if changes else "changed unexpectedly")
        if difference > 25:
            problems.append("does not resemble the original")
    for problem in problems:
        print(f"scene {scene}: {problem}")
    failed |= bool(problems)
sys.exit(failed)
