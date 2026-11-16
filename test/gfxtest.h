/*
 * Minimal test harness for the SDL_gfx automated tests (SDL 1.2 has no SDL_test library).
 *
 * Provides test suites/cases with name filtering, assertions that log pass/fail with file:line,
 * a deterministic PRNG, CRC32 and exact surface comparison against golden BMP images.
 *
 * Golden "canvases" are SDL_Surfaces (default 64x64, 32-bit RGB without alpha) cleared to opaque
 * black, so the tests run headless and are deterministic.
 */
#ifndef SDL_GFX_GFXTEST_H
#define SDL_GFX_GFXTEST_H

#include <stddef.h>

#include "SDL.h"

#define GFXTEST_CANVAS_W 64
#define GFXTEST_CANVAS_H 64

/* Test case / suite states and results */
#define TEST_ENABLED   1
#define TEST_DISABLED  0
#define TEST_COMPLETED 0
#define TEST_ABORTED   -1

typedef int (*GfxTestCaseFp)(void *arg);
typedef void (*GfxTestFixtureFp)(void *arg);

typedef struct GfxTestCase {
	GfxTestCaseFp testCase;
	const char *name;
	const char *description; /* disabled tests name the finding ID here */
	int enabled;
} GfxTestCase;

typedef struct GfxTestSuite {
	const char *name;
	GfxTestFixtureFp setUp;
	const GfxTestCase **testCases; /* NULL terminated */
	GfxTestFixtureFp tearDown;
} GfxTestSuite;

/* Command line options shared by all suites (set by main). */
typedef struct GfxTestOptions {
	const char *golden_dir; /* reference images and checksums */
	const char *data_dir; /* sample images (test/data) */
	const char *font_dir; /* .fnt fonts (Fonts/) */
	const char *output_dir; /* actual images of failed comparisons */
	int generate; /* write golden images instead of comparing */
} GfxTestOptions;

extern GfxTestOptions gfxtest_options;

/*
 * Runs all test cases of the suites whose suite name or test case name equals 'filter' (all if
 * NULL). Disabled test cases are listed as skipped unless run_disabled is set. Returns 0 if no test
 * failed, 1 otherwise (2 if the filter matched nothing).
 */
int GfxTest_RunSuites(const GfxTestSuite **suites, const char *filter, int run_disabled);

/* Records an assertion; returns 'condition'. Use GfxTest_AssertCheck. */
int GfxTest_AssertCheckImpl(const char *file, int line, int condition, const char *format, ...);
#define GfxTest_AssertCheck(condition, ...) GfxTest_AssertCheckImpl(__FILE__, __LINE__, (condition) ? 1 : 0, __VA_ARGS__)

/* Prints an informational message (flushed immediately). */
void GfxTest_Log(const char *format, ...);

/* Deterministic xorshift32 PRNG; reseeded before each test case. */
void GfxTest_RandomSeed(Uint32 seed);
Uint32 GfxTest_RandomUint32(void);
Uint8 GfxTest_RandomUint8(void);
/* Uniform integer in [min, max]. */
int GfxTest_RandomIntRange(int min, int max);

/* CRC-32 (IEEE 802.3, as used by zlib/PNG). */
Uint32 GfxTest_Crc32(const void *data, size_t length);

/* Creates a w x h surface of the given depth (8: 3-3-2 palette, 16: RGB565, 24: RGB888,
   32: XRGB8888) cleared to opaque black. */
SDL_Surface *GfxTest_CreateCanvas(int w, int h, int bpp);
void GfxTest_ClearCanvas(SDL_Surface *canvas, Uint8 r, Uint8 g, Uint8 b);

/* Raw pixel value at (x, y) for 1..4 bytes per pixel (0 outside the surface). */
Uint32 GfxTest_GetPixel(SDL_Surface *s, int x, int y);
/* Pixel at (x, y) as 0x00RRGGBB (decoded with SDL_GetRGB). */
Uint32 GfxTest_GetRGB(SDL_Surface *s, int x, int y);
/* Non-zero when running on sdl12-compat (SDL 1.2 API on top of SDL2) instead of classic SDL 1.2. */
int GfxTest_IsSdl12Compat(void);
/* Counts the pixels whose RGB value differs from 0x00RRGGBB. */
int GfxTest_CountPixelsNot(SDL_Surface *s, Uint32 rgb);

/* Number of pixels whose RGB values differ (-1 if the sizes differ). */
int GfxTest_CompareSurfaces(SDL_Surface *a, SDL_Surface *b);

/*
 * Compares the canvas with <golden_dir>/<name>.bmp without tolerance (or writes it in --generate
 * mode). Records an assertion; returns 0 if the images match. On a mismatch the actual image is
 * written to <output_dir>/<name>.bmp. BMPs are saved by SDL_SaveBMP: 8-bit canvases keep their
 * palette, all other depths are stored as 24-bit.
 */
int GfxTest_CompareGolden(SDL_Surface *canvas, const char *name);

/* Loads <data_dir>/<file> (caller frees). */
SDL_Surface *GfxTest_LoadData(const char *file);

/* Reads <dir>/<file> into a malloc'ed buffer (caller frees with free()); NULL on error. */
void *GfxTest_ReadFile(const char *dir, const char *file, size_t *size);

/* Builds "<dir>/<file>" into buf. */
const char *GfxTest_Path(char *buf, size_t size, const char *dir, const char *file);

#endif
