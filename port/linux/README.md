# VOODKA for Linux

A native x86-64 Linux build of VOODKA (Absence, 1996). It runs the same scene,
geometry and tracker assembly as the Windows port in `../`, with SDL3 in place
of the Win32, Direct3D 11 and WASAPI code. By default it draws the original
picture bit for bit; the Windows port's Enhanced renderer is optional.

## Build and run

Needs CMake 3.24+, a C++20 compiler, NASM and the SDL3 development package. On
Ubuntu:

```sh
sudo apt install build-essential cmake nasm libsdl3-dev
cmake -S port/linux -B port/linux/build
cmake --build port/linux/build -j
port/linux/build/voodka
```

The binary contains all data and music. `voodka --gui` shows a settings screen first,
and `voodka --help` lists the same settings as options.
Esc quits, Space pauses, F or F11 toggles fullscreen.

The settings screen works with the arrow keys and Enter or with the mouse. Start
saves the choices in `~/.local/share/voodka/settings.ini` for the next `--gui`;
without `--gui` they are ignored. Other options given with `--gui` change what
the screen starts with.

## Enhanced renderer

`voodka --renderer enhanced` smooths edges and textures, uses per-pixel depth
and shows truecolor where the scene allows it. The picture stays 320x200: it is
drawn larger and averaged down.

| Option | Effect |
|---|---|
| `--aa MODE` | `none`, `coverage4`, `adaptive`, `ssaa2` (default) or `ssaa4` (slow) |
| `--post-aa fxaa` | extra edge smoothing on truecolor frames |
| `--texture-filter nearest` | keep blocky textures |
| `--lighting` | upstream's experimental lighting |
| `--fixed-quality` | do not drop to a lower resolution when frames run late |
| `--workers N` | number of render threads |

What to expect, all of it from the shared renderer:

- Scene 3 looks the same as the original without `--lighting`; scenes 6 and 7
  are 2D effects and never change.
- Surfaces get extra shading, so geometry stays visible during white flashes.
- `--lighting` is unfinished: scene 3 shows ghost images and scene 4 a stray
  logo.

Four threads of an i5-13500 hold 70 fps with the default options. With
`--fixed-quality` the same machine drops to about 45 fps in the heaviest second.

`VOODKA_LOG=1` prints the renderer's own messages.

## How it fits together

`DemoStart32` and everything below it is shared with Windows and is not modified
for Linux. It needs about 20 functions from its platform; `src/` provides them:

| File | Role |
|---|---|
| `services.cpp` | arena, embedded archive, and the small functions the demo imports |
| `clock.cpp` | 70 Hz retrace emulation, timeline replay |
| `audio.cpp` | feeds the NASM tracker/mixer to SDL and derives the song position |
| `video.cpp` | palette conversion, window, keys, frame recorder |
| `settings.cpp` | the `--gui` settings screen |
| `enhanced.cpp` | sets up the shared C++ Enhanced renderer |
| `abi_bridge.cpp` | connects that renderer to the assembly |
| `main.cpp` | command line and startup |

Things to keep in mind when changing it:

- **Calling convention.** The assembly uses the Microsoft x64 ABI. Every
  function that crosses the boundary must be declared `VK_ASM` (implemented in
  assembly) or `VK_EXPORT` (called from assembly). The shared C++ renderer cannot
  be marked like that, so `abi_bridge.h` forwards its calls under `ms_` names. A
  new function called from the assembly goes into `abi_bridge_names.inc`.
- **No fused multiply-add.** The renderer is compiled with `-ffp-contract=off`,
  as GCC would otherwise round differently from the Windows build.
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
- `enhanced.scenes`: the Enhanced renderer gives the same frames for any number
  of threads and stays close to the original.
- `demo.full_run`: all eight scenes play in order and the program exits.

Configure with `-DVOODKA_UPSTREAM_TESTS=ON` to also build and run the Windows
port's own Enhanced renderer tests.
