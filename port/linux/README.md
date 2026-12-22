# VOODKA for Linux

A native x86-64 Linux build of VOODKA (Absence, 1996). It runs the same scene,
geometry and tracker assembly as the Windows port in `../`, with SDL3 in place
of the Win32, Direct3D 11 and WASAPI code. It draws the exact (Classic)
renderer; the experimental Enhanced renderer of `VOODKA_REFERENCE.exe` is not
ported.

## Build and run

Needs CMake 3.24+, a C++17 compiler, NASM and the SDL3 development package. On
Ubuntu:

```sh
sudo apt install build-essential cmake nasm libsdl3-dev
cmake -S port/linux -B port/linux/build
cmake --build port/linux/build -j
port/linux/build/voodka
```

The binary contains all data and music. `voodka --help` lists the options.
Esc quits, Space pauses, F or F11 toggles fullscreen.

## How it fits together

`DemoStart32` and everything below it is shared with Windows and is not modified
for Linux. It needs about 20 functions from its platform; `src/` provides them:

| File | Role |
|---|---|
| `services.cpp` | arena, embedded archive, and the small functions the demo imports |
| `clock.cpp` | 70 Hz retrace emulation, timeline replay |
| `audio.cpp` | feeds the NASM tracker/mixer to SDL and derives the song position |
| `video.cpp` | palette conversion, window, keys, frame recorder |
| `main.cpp` | command line and startup |

Things to keep in mind when changing it:

- **Calling convention.** The assembly uses the Microsoft x64 ABI. Every
  function that crosses the boundary must be declared `VK_ASM` (implemented in
  assembly) or `VK_EXPORT` (called from assembly).
- **x87 precision.** Windows runs x87 code at 53 bits and Linux at 64. Code that
  calls into the assembly holds an `X87Precision53`, on every thread.
- **The music is the clock.** Scenes follow `ModPos`, so it reports what is
  audible, not what has been mixed. A song running late or early moves the
  whole demo.
- **File name case.** The DOS manifest does not match the case of the files on
  disk; `cmake/StageDane.cmake` links them under the names it expects.

## Tests

```sh
ctest --test-dir port/linux/build -j --output-on-failure
```

They need no display or sound card.

- `audio.golden`: the entire soundtrack is bit-identical to the Windows port.
- `archive.original`: the packed data is byte-identical to the archive inside
  the 1996 `VOODKA.EXE`.
- `frames.p1` to `frames.p8`: replay recorded Windows timing and compare frames
  bit for bit with `reference/captures/renderer-contract-baseline`. Three of the
  44 samples are known misses; `tests/check_frames.py` says why.
- `demo.full_run`: all eight scenes play in order and the program exits.
