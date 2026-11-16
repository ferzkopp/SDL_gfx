# SDL_gfx code review

Review of SDL_gfx 2.0.27 done with the 2026 modernization. SDL_gfx is in maintenance mode: only
correctness, security and portability findings are fixed. Finding IDs are shared with SDL2_gfx
(see `docs/CODE_REVIEW.md` in the SDL2_gfx repository for the shared findings in detail); each fix
commit references the IDs, and every finding has a test case in `test/`.

## Method

| Tool / technique | Result (2.0.27 → now) |
|---|---|
| Golden-image and unit tests (`test/`, custom harness) | 6 suites; tests documenting bugs were disabled until the fix |
| MSVC 19.51 `/analyze` (`scripts/analyze.ps1`) | 15 → 0 |
| clang-tidy 23 (`.clang-tidy`) | 100 → 0 |
| cppcheck 2.22 | 8 → 0 |
| Manual review and comparison with SDL2_gfx | see below |
| Linux (Mint 22.3): GCC 13 `-Wall -Wextra -Werror`, clang 18 ASan + UBSan, classic SDL-1.2 and sdl12-compat 1.2.78 | SA-106 (GCC/clang warnings), TOOL-002 (sdl12-compat); the UBSan findings of SDL2_gfx in the shared code (PRIM-018 to PRIM-020, ROTO-006 to ROTO-009) |

## Findings

Severity: **critical** (wrong results in common use), **high** (crash, memory safety, or clearly
wrong output), **medium**, **low**.

| ID | Sev. | Area | Summary | Fix commit |
|---|---|---|---|---|
| IMGF-002 | critical | imageFilter | Without `USE_MMX` (every x64 build) the MMX helpers returned -1 unnoticed and only the last `length % 8` bytes were computed. | "Replace the MMX image filters with portable C" |
| IMGF-001 | high | imageFilter | Convolution/Sobel filters existed only as 32-bit x86 MMX assembly; elsewhere they returned without computing. Now portable C with the semantics of the assembly (verified against it in a 32-bit build). | same |
| IMGF-006 | high | imageFilter | Copy shortcuts (`AddByte` with C=0, `ShiftRight` with N=0, ...) called `memcpy` with swapped arguments: the input was overwritten, the output never written. | same |
| ROTO-001 | high | rotozoom | `rotozoomSurfaceXY`/`rotozoomSurfaceSizeXY` mixed up `zoomx` and `zoomy` (GitHub SDL_gfx#2). | "Fix rotozoom with different x/y zoom, 8-bit flips and NULL FPS manager" |
| ROTO-002 | high | rotozoom | 8-bit zoom with negative factors stored signed steps in `Uint32` tables: wild pointer and crash on 64-bit. | same |
| ROTO-004 | medium | rotozoom | NaN/infinite angles or zoom factors and sizes beyond the `int` range were converted to `int` (undefined behavior, garbage sizes). | "Reject NaN, infinite and huge rotozoom parameters" |
| PRIM-019 | medium | primitives | `aaellipseColor` used 32-bit error terms that overflow for radii above about 1200: large anti-aliased ellipses were drawn with a wrong shape (`ellipseColor`/`filledEllipseColor` use a different algorithm and are correct). Found in SDL2_gfx by UBSan. | fixed ("Fix undefined behavior found by the Linux sanitizers") — 64-bit error terms; test `api_ellipse_large` |
| ROTO-008 | medium | rotozoom | The 16.16 source positions overflowed 32 bits for small zoom factors or large surfaces; the unsmoothed paths truncated the position to `short` (wrong pixels from sources wider than 32767). | fixed ("Fix undefined behavior found by the Linux sanitizers") — 64-bit positions |
| PRIM-018, PRIM-020, ROTO-006, ROTO-007, ROTO-009 | low | primitives, rotozoom | Undefined behavior shared with SDL2_gfx: signed shifts in the anti-aliased line step (here lines are clipped to the surface first, so only surfaces higher than 32767 pixels were affected), unchecked `double` to `Sint16` conversion of bezier points, left shifts of negative values, division by zero for a smooth zoom to one pixel, pointer arithmetic on the NULL pixels of an empty `shrinkSurface` result. | fixed ("Fix undefined behavior found by the Linux sanitizers") |
| TOOL-002 | low | tests | With sdl12-compat the golden comparisons failed: the harness converted canvases with the SDL blitter, and sdl12-compat (SDL2) expands 5/6-bit channels to the full range (31 -> 255 instead of 248) and blends glyph blits with ±1 different rounding; it also does not maintain the `locked` field, so the locked-surface checks of `SDL_gfxBlitRGBA` cannot work. | fixed ("Make the test harness independent of the SDL 1.2 provider") — own pixel conversion with the classic expansion, ±1 tolerance on sdl12-compat, lock checks skipped there |
| PRIM-008 | high | primitives | Most primitives dereferenced a NULL surface. | "Fix NULL handling, full-turn arcs and thick lines in the primitives" |
| TOOL-001 | high | imageFilter | MSVC 19.51 `/O2` miscompiles `abs()` of a byte difference (`SDL_imageFilterAbsDiff` wrong in Release). | "Work around MSVC 19.51 optimizer bug" |
| PORT-001 | high | primitives | Local MSVC `lrint()` replacement: C2169 in Release builds. | "Fix MSVC Release build" |
| BLIT-001 | medium | blit | `GFX_ALPHA_BLEND` used unsigned arithmetic: a source darker than the destination wrapped around (off by one, bits leaking into the neighboring channel). | "Fix blending of darker sources, alpha offset and DLL exports" |
| BLIT-002 | medium | blit | `SDL_gfxSetAlpha`/`SDL_gfxMultiplyAlpha` assumed the alpha byte of `0xFF000000`: RGBA8888 surfaces got their red channel modified. | same |
| FRM-001 | medium | framerate | `SDL_initFramerate(NULL)`/`SDL_setFramerate(NULL, …)` crashed. | "Fix rotozoom with ..." |
| FRM-002 | medium | framerate | `SDL_framerateDelay` delayed for up to 49 days when the target was in the past across a wrap of the 32-bit tick counter; the float target time lost precision in long runs. | "Make SDL_framerateDelay robust for long runs" |
| IMGF-003 | medium | imageFilter | `ShiftRightUint`/`ShiftLeftUint` skipped the last word and tail bytes (unaligned reads). | "Replace the MMX image filters ..." |
| IMGF-005 | medium | imageFilter | `ClipToRange` shortcut tested `Tmax == 25` (typo): clipping to [0, 25] did nothing. | same |
| PRIM-002 | medium | primitives | Global polygon intersection buffer: leaked and not thread-safe (without the `...MT` parameters). | "Rewrite polygon fill: thread-safe buffer, 64-bit intersections, clipped rows" |
| PRIM-006 | medium | primitives | Dead, inverted `realloc` failure code in the polygon fill (the failure itself was handled). | same |
| PRIM-007 | medium | primitives | Polygon edge intersections and their sort comparator overflowed `int` for polygons spanning more than 32767 pixels. | same |
| PRIM-009 | medium | primitives | NULL vertex arrays, texture or string crashed `bezier`, `texturedPolygon`, `string`. | "Fix NULL handling, ..." |
| PRIM-011 | medium | primitives | Semi-transparent thick lines were drawn twice (alpha 160 blended to 219 instead of 159). | same |
| PRIM-013 | medium | primitives | `texturedPolygon` returned 1 on success and -1 for polygons outside the surface. | "Rewrite polygon fill ..." |
| PERF-001 | medium | primitives | Polygon fill scanned all rows of the polygon, not only the clipping rectangle (huge pies took seconds). | same |
| SA-101 | medium | primitives | Pie vertex buffer: `sizeof(Uint16)` for `Sint16`, analyzer-unprovable bound (no actual overflow). | "Resolve static analysis findings" |
| SA-102 | medium | primitives | Negative shift false positives in `arcColor`, unreachable clipping conditions, run-time comparison of two constants. | same |
| SA-103 | medium | primitives | `realloc` through a `char *` in the polygon buffer code. | removed with the polygon fill rewrite |
| SA-104 | medium | rotozoom | Unchecked temporary surfaces, dead stores. | "Fix rotozoom with ..." / "Resolve static analysis findings" |
| IMGF-004 | low | imageFilter | `NormalizeLinear` truncated the scale factor; `Cmax == Cmin` returned 0 without writing. | "Replace the MMX image filters ..." |
| PRIM-005 | low | primitives | `arcColor(…, 0, 360)` drew nothing. | "Fix NULL handling, ..." |
| PRIM-010 | low | primitives | A zero-length thick line of width w was a (1.5 w)² off-centre box. | same |
| PRIM-016 | low | primitives | Semi-transparent primitives blend some pixels twice. Fixed for filled/textured polygons (spans meeting at a vertex); the outlines of roundedRectangle, ellipse, pie, trigon, polygon and bezier still blend shared vertices/joints twice (fixed in SDL2_gfx; documented by the disabled test `api_blend_once_outlines`). | partly fixed ("Blend polygon spans meeting at a vertex once"); wontfix for the outlines: SDL_gfx is kept as historic code, the change would need a rework of every outline primitive |
| FONT-002 | low | primitives/text | `gfxPrimitivesSetFont` accepted any glyph size (offset overflow for huge glyphs). | "Reject oversized custom fonts" |
| PRIM-014 | low | primitives | `texturedPolygon` maps x as `x - texture_dx` but y as `y + texture_dy`. | documented, behavior kept |
| BLIT-003 | low | blit | `GFX_ALPHA_ADJUST_ARRAY` was declared in the header but not exported from the DLL. | "Fix blending of darker sources, ..." |
| BLD-001 | low | headers | Export macros only handled `_MSC_VER` (MinGW/Cygwin DLLs). | same / "Replace the MMX image filters ..." |
| SA-105 | low | blit | Unparenthesized macro arguments in `SDL_gfxBlitFunc.h`, switches without default. | "Resolve static analysis findings" |
| SA-106 | low | craft | GCC/clang warnings not reported by MSVC: `GFX_DUFFS_LOOP4` fall throughs (now marked with `GFX_FALLTHROUGH`), a `//` comment ending in a backslash, `(void)` prototypes; demos: out-of-bounds reads in `TestGfxPrimitives` (element 512 of 512-element arrays), `char` color values, binary font files opened in text mode by `TestFonts`. | fixed ("Fix GCC warnings in the library and demos", "Fix out-of-bounds reads in the TestGfxPrimitives demo") |

PRIM-003 (radii between 0 and 1) does not apply to the integer API. ROTO-005 (palette lost by `rotateSurface90Degrees`)
does not apply either: here the function accepts only 32-bit surfaces.
