# Building SDL_gfx

SDL_gfx is built with CMake (3.21 or newer) against an installed SDL 1.2. Two SDL 1.2 providers are
supported and tested:

| Provider | Description | Setup script option |
|---|---|---|
| Classic SDL 1.2 (default) | [libsdl-org/SDL-1.2](https://github.com/libsdl-org/SDL-1.2), pinned commit, built with its VisualC solution (Windows) or autotools (Linux) | `-Sdl 1-classic` / `--sdl 1-classic` |
| sdl12-compat | [libsdl-org/sdl12-compat](https://github.com/libsdl-org/sdl12-compat) `release-1.2.78`: the SDL 1.2 API on top of SDL2 (needs SDL2 at runtime) | `-Sdl 1-compat` / `--sdl 1-compat` |

The repository ships helper scripts that build the chosen provider locally, plus CMake presets for
Windows (MSVC + Ninja) and Linux.

- [Directory layout](#directory-layout)
- [Windows](#windows)
- [Linux](#linux)
- [VS Code](#vs-code)
- [Tests](#tests)
- [Build options](#build-options)
- [API documentation](#api-documentation)
- [Using an installed SDL_gfx](#using-an-installed-sdl_gfx)

## Directory layout

The scripts and presets assume this layout (the folder that contains the repository is called
`<root>`; any name works):

```
<root>\
  SDL_gfx\                         this repository
  external\SDL-1.2\                classic SDL 1.2 source (or external\sdl12-compat\ + external\SDL2\)
  build\...                        SDL build trees
  install\sdl1\                    SDL 1.2 install prefix; the presets use it as CMAKE_PREFIX_PATH and install prefix
```

`install\sdl1\sdl-provider.txt` records which provider is installed; switching providers replaces the
prefix. A different SDL location can be used with `-DCMAKE_PREFIX_PATH=<prefix>` or the `SDLDIR`
environment variable (CMake's FindSDL module), or with a git-ignored `CMakeUserPresets.json`.

## Windows

Requirements: Windows 10/11 x64, [Visual Studio 2022 or later](https://visualstudio.microsoft.com/)
with the *Desktop development with C++* workload, Git, CMake â‰¥ 3.21, Python 3.

1. Install the remaining tools (Ninja, LLVM clang-format/clang-tidy, Doxygen, cppcheck; optional
   Graphviz and GitHub CLI) system-wide via winget. Open a new terminal afterwards.

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup-tools-windows.ps1
   ```

2. Build and install SDL 1.2 into `<root>\install\sdl1` â€” classic SDL 1.2 (default):

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdl-windows.ps1
   ```

   or sdl12-compat (builds SDL2 into `<root>\install\sdl2` first if needed):

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\setup-sdl-windows.ps1 -Sdl 1-compat
   ```

   Classic SDL 1.2 is built with its 2010-era Visual Studio solution, retargeted on the fly to the
   installed toolset (x64, `Release`); the script creates `include\SDL_config.h` from
   `SDL_config.h.default` as documented by SDL 1.2.

3. Configure, build and test. Command-line builds need the MSVC environment, which
   `scripts\devshell.ps1` sets up in the current PowerShell session:

   ```powershell
   . .\scripts\devshell.ps1
   cmake --preset win-debug
   cmake --build --preset win-debug
   ctest --preset win-debug
   cmake --install build\win-debug        # installs into <root>\install\sdl1
   ```

   Executables, `SDL_gfx.dll`, the SDL runtime DLL(s), sample images and fonts end up in
   `build\<preset>\bin`.

Available presets: `win-debug`, `win-release` (RelWithDebInfo), `win-analyze` (MSVC `/analyze`).

## Linux

Requirements: a recent Debian/Ubuntu or Fedora. The tool script installs compilers, CMake, Ninja,
autotools, analysis tools and the SDL build dependencies.

```bash
./scripts/setup-tools-linux.sh
./scripts/setup-sdl-linux.sh                 # classic SDL 1.2 into <root>/install/sdl1
# or: ./scripts/setup-sdl-linux.sh --sdl 1-compat
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug
```

A distribution package (`libsdl1.2-dev`, which is sdl12-compat on current distributions) works as
well; the presets fall back to the system SDL when `<root>/install/sdl1` does not exist.

Available presets: `linux-debug`, `linux-release`.

Verified on Linux Mint 22.3 (Ubuntu 24.04 base) with GCC 13, and with clang 18 AddressSanitizer +
UndefinedBehaviorSanitizer, against both providers. The golden images are the same for both: the test harness converts
pixels itself; with sdl12-compat the golden comparisons allow ±1 per channel (SDL2 blends the glyph blits of the text
functions with different rounding) and the locked-surface checks are skipped (sdl12-compat does not maintain the
`locked` field; TOOL-002 in [CODE_REVIEW.md](CODE_REVIEW.md)).

`--sdl 1-compat` replaces the classic installation in `<root>/install/sdl1`. To keep both, install sdl12-compat into
another dependency root and point CMake at it; sdl12-compat loads SDL2 at run time:

```bash
./scripts/setup-sdl-linux.sh --sdl 1-compat --deps-root ../build/compat-deps
cmake --preset linux-debug -B build/linux-compat -DCMAKE_PREFIX_PATH=$PWD/../build/compat-deps/install/sdl1
cmake --build build/linux-compat
LD_LIBRARY_PATH=$PWD/../build/compat-deps/install/sdl2/lib ctest --test-dir build/linux-compat -LE timing
```

## VS Code

Open the repository folder (or the multi-root `.code-workspace` of the modernization workspace).
Recommended extensions are listed in `.vscode/extensions.json` (CMake Tools, C/C++).

- CMake Tools reads `CMakePresets.json`; pick a configure preset in the status bar. On Windows,
  CMake Tools sets up the MSVC environment automatically (no devshell needed).
- *Build*, *Test* (CTest) and *Debug* are available from the status bar / CMake side bar.
- `.vscode/launch.json` debugs the selected launch target with the working directory set to the
  executable folder, where the sample images and fonts are copied.

## Tests

`ctest --preset <preset>` runs the automated tests (the presets skip the `timing` label):

| CTest name | Labels | Content |
|---|---|---|
| `Primitives` | golden, unit | Golden-image test per primitive family (edge cases: reversed/degenerate coordinates, clipping at the canvas border, alpha blending, text with the built-in and `Fonts/*.fnt` fonts in all rotations) on 32-bit surfaces, a subset of the scenes on 8/16/24-bit surfaces, `...Color` vs `...RGBA` equivalence, parameter validation, `SDL_SetClipRect` clipping on all depths |
| `Rotozoom` | golden, unit | Size calculations, exact zoom/flip/90° rotation/shrink mappings, 8-bit palette and 24/32-bit handling, golden image |
| `ImageFilter` | unit | Every byte filter against its documented formula (lengths 0..67, unaligned buffers, canary bytes) on the C path, characterization checksums, convolution/Sobel parameter validation |
| `Framerate` | unit | Parameter validation and frame counting |
| `FramerateTiming` | timing | Delay accuracy (machine dependent; run with `ctest --test-dir build/<preset> -L timing`) |
| `BlitFunc` | unit | `SDL_gfxBlitRGBA` blend formula, clipping and return values; `SDL_gfxSetAlpha` / `SDL_gfxMultiplyAlpha` |
| `package.find_package` | package | Installs into a scratch prefix and builds/runs a `find_package(SDL_gfx)` consumer |

SDL 1.2 has no `SDL_test` library, so the suites use a small harness in `test/gfxtest.h`/`gfxtest.c`
(suites and test cases, assertions logged with file:line, a seeded xorshift32 PRNG, CRC-32, exact
surface comparison). Everything is built into one executable, `gfxtests`:

```
gfxtests [--filter <suite|test>] [--golden-dir <dir>] [--data-dir <dir>] [--font-dir <dir>]
         [--output-dir <dir>] [--generate] [--run-disabled] [--help]
```

`--help` lists all suites and test cases. Drawing is headless on software `SDL_Surface`s (64x64,
cleared to opaque black); the result is compared with `test/golden/sdl1/*.bmp` without tolerance.
32-bit (XRGB8888), 16-bit (RGB565) and 24-bit canvases are stored as 24-bit BMPs, 8-bit canvases
(3-3-2 palette) as 8-bit BMPs. On a mismatch the actual image is written to
`build/<preset>/test/failed/`.

Golden images capture the behavior of the code when they were generated. After an intentional change,
regenerate them and review the image diff before committing (reference the finding in the commit):

```powershell
cmake --build --preset win-debug --target gfxtests_generate_golden
```

Test cases that document a known bug are present but disabled (listed as skipped) with the finding ID
in their description; they are enabled together with the fix. `gfxtests --run-disabled --filter <test>`
runs a disabled test case to reproduce the finding.

## Code style and static analysis

- Formatting is defined in `.clang-format` (tabs, Linux brace style, existing line breaks kept).
  Run `scripts/format.ps1` (Windows) or `scripts/format.sh` (Linux) to format all sources, or add
  `-Check` / `--check` to verify only. Files in `.clang-format-ignore` are skipped. The bulk
  reformatting commit is listed in `.git-blame-ignore-revs`; enable it locally with
  `git config blame.ignoreRevsFile .git-blame-ignore-revs`.
- `scripts/analyze.ps1` runs MSVC `/analyze` (preset `win-analyze`), clang-tidy (`.clang-tidy`) and
  cppcheck on the library sources and writes reports to `build/analysis/`; `scripts/analyze.sh` runs
  clang-tidy and cppcheck on Linux. Use `-Strict` / `--strict` to fail on any finding.

## Build options

| Option | Default | Description |
|---|---|---|
| `SDLGFX_SHARED` | `ON` | Build the shared library (`SDL_gfx::SDL_gfx`) |
| `SDLGFX_STATIC` | `OFF` | Build the static library (`SDL_gfx::SDL_gfx-static`) |
| `SDLGFX_DEMOS` | top-level | Build the interactive demo programs in `demo/` |
| `SDLGFX_TESTS` | top-level | Build the CTest suites in `test/` |
| `SDLGFX_INSTALL` | top-level | Generate install rules |
| `SDLGFX_WERROR` | `OFF` | Treat warnings as errors |
| `SDLGFX_ANALYZE` | `OFF` | Run the MSVC code analyzer on the library sources |
| `SDLGFX_DOCS` | top-level | Add the `docs` target (Doxygen HTML, needs Doxygen; Graphviz optional) |

## API documentation

`cmake --build --preset win-release --target docs` generates the HTML reference from the Doxygen comments in
`build/<preset>/docs/html/index.html` (Doxygen is found in `C:\Program Files\doxygen` or on `PATH`). Doxygen
warnings, e.g. an undocumented public function or parameter, fail the target. The HTML is not committed.

## Using an installed SDL_gfx

Installed files: headers in `include/SDL/`, the library, `lib/cmake/SDL_gfx/` (CMake package) and
`lib/pkgconfig/SDL_gfx.pc`.

CMake (SDL 1.2 is located with CMake's FindSDL module):

```cmake
find_package(SDL_gfx REQUIRED CONFIG)
target_link_libraries(app PRIVATE SDL_gfx::SDL_gfx ${SDLMAIN_LIBRARY})
```

pkg-config:

```bash
cc app.c $(pkg-config --cflags --libs SDL_gfx) -o app
```

Headers are included like the SDL 1.2 headers: `#include "SDL_gfxPrimitives.h"`.
