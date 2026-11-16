/*
 * Tests for SDL_rotozoom: size calculations, exact pixel mappings (identity, flips, 90 degree
 * rotations, integer shrinking), format handling (8-bit palettes, 24/32-bit) and a golden image
 * for smoothed rotation/zoom.
 */
#include <math.h>

#include "gfxtest.h"

#include "SDL_rotozoom.h"

/* 32-bit RGBA test pattern (R in the lowest byte, the layout used by the rotozoomer internally)
   with unique pixel values. */
static SDL_Surface *create_pattern32(int w, int h)
{
	int x, y;
	SDL_Surface *s = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
	if (s == NULL) {
		return NULL;
	}
	for (y = 0; y < h; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);
		for (x = 0; x < w; x++) {
			row[x] = 0xFF000000u | (Uint32)((x * 255 / (w - 1)) << 16) | (Uint32)((y * 255 / (h - 1)) << 8) | (Uint32)((x ^ y) & 0xFF);
		}
	}
	return s;
}

static Uint32 get32(SDL_Surface *s, int x, int y)
{
	return *(Uint32 *)((Uint8 *)s->pixels + y * s->pitch + x * 4);
}

static int test_size_functions(void *arg)
{
	int w, h;
	(void)arg;
	zoomSurfaceSize(10, 20, 2.0, 3.0, &w, &h);
	GfxTest_AssertCheck(w == 20 && h == 60, "zoomSurfaceSize 10x20 * (2,3) = %dx%d (expected 20x60)", w, h);
	zoomSurfaceSize(10, 20, 0.5, 0.5, &w, &h);
	GfxTest_AssertCheck(w == 5 && h == 10, "zoomSurfaceSize 10x20 * 0.5 = %dx%d (expected 5x10)", w, h);
	zoomSurfaceSize(10, 20, -1.0, -1.0, &w, &h);
	GfxTest_AssertCheck(w == 10 && h == 20, "zoomSurfaceSize with negative (flip) factors = %dx%d (expected 10x20)", w, h);
	zoomSurfaceSize(10, 20, 0.0, 0.0, &w, &h);
	GfxTest_AssertCheck(w >= 1 && h >= 1, "zoomSurfaceSize with zero factors gives at least 1x1 (%dx%d)", w, h);
	rotozoomSurfaceSize(10, 20, 0.0, 1.0, &w, &h);
	GfxTest_AssertCheck(w == 10 && h == 20, "rotozoomSurfaceSize angle 0 = %dx%d (expected 10x20)", w, h);
	rotozoomSurfaceSize(10, 20, 90.0, 1.0, &w, &h);
	GfxTest_AssertCheck(w >= 20 && w <= 22 && h >= 10 && h <= 12, "rotozoomSurfaceSize angle 90 = %dx%d (expected ~20x10)", w, h);
	rotozoomSurfaceSize(10, 10, 45.0, 1.0, &w, &h);
	GfxTest_AssertCheck(w >= 14 && w <= 16 && h >= 14 && h <= 16, "rotozoomSurfaceSize 10x10 angle 45 = %dx%d (expected ~15x15)", w, h);
	return TEST_COMPLETED;
}

/* ROTO-001: zoomx/zoomy were mixed up in _rotozoomSurfaceSizeTrig. */
static int test_size_xy(void *arg)
{
	int w, h;
	(void)arg;
	rotozoomSurfaceSizeXY(10, 20, 0.0, 2.0, 0.5, &w, &h);
	GfxTest_AssertCheck(w == 20 && h == 10, "rotozoomSurfaceSizeXY angle 0 zoom (2,0.5) = %dx%d (expected 20x10)", w, h);
	rotozoomSurfaceSizeXY(10, 20, 90.0, 2.0, 0.5, &w, &h);
	GfxTest_AssertCheck(w >= 10 && w <= 12 && h >= 20 && h <= 22, "rotozoomSurfaceSizeXY angle 90 zoom (2,0.5) = %dx%d (expected ~10x20)", w, h);
	return TEST_COMPLETED;
}

static int test_zoom_identity_and_flip(void *arg)
{
	SDL_Surface *src, *dst;
	int x, y, errors;
	(void)arg;
	src = create_pattern32(17, 13);
	if (!GfxTest_AssertCheck(src != NULL, "Create pattern")) {
		return TEST_ABORTED;
	}

	dst = zoomSurface(src, 1.0, 1.0, SMOOTHING_OFF);
	GfxTest_AssertCheck(dst && dst->w == 17 && dst->h == 13, "zoom 1.0 keeps the size");
	errors = 0;
	for (y = 0; dst && y < 13; y++) {
		for (x = 0; x < 17; x++) {
			errors += get32(dst, x, y) != get32(src, x, y);
		}
	}
	GfxTest_AssertCheck(dst && errors == 0, "zoom 1.0 is the identity (%d differing pixels)", errors);
	GfxTest_AssertCheck(dst && dst->format->Amask == src->format->Amask && dst->format->Rmask == src->format->Rmask,
		"zoom keeps the RGBA masks of a 32-bit source");
	SDL_FreeSurface(dst);

	dst = zoomSurface(src, -1.0, 1.0, SMOOTHING_OFF);
	errors = 0;
	for (y = 0; dst && y < 13; y++) {
		for (x = 0; x < 17; x++) {
			errors += get32(dst, x, y) != get32(src, 16 - x, y);
		}
	}
	GfxTest_AssertCheck(dst && errors == 0, "zoom (-1,1) mirrors horizontally (%d differing pixels)", errors);
	SDL_FreeSurface(dst);

	dst = zoomSurface(src, 1.0, -1.0, SMOOTHING_OFF);
	errors = 0;
	for (y = 0; dst && y < 13; y++) {
		for (x = 0; x < 17; x++) {
			errors += get32(dst, x, y) != get32(src, x, 12 - y);
		}
	}
	GfxTest_AssertCheck(dst && errors == 0, "zoom (1,-1) mirrors vertically (%d differing pixels)", errors);
	SDL_FreeSurface(dst);

	dst = zoomSurface(src, 2.0, 2.0, SMOOTHING_OFF);
	errors = 0;
	for (y = 0; dst && y < 26; y++) {
		for (x = 0; x < 34; x++) {
			errors += get32(dst, x, y) != get32(src, x / 2, y / 2);
		}
	}
	GfxTest_AssertCheck(dst && dst->w == 34 && dst->h == 26 && errors == 0, "zoom 2.0 duplicates pixels (%d differing pixels)", errors);
	SDL_FreeSurface(dst);

	SDL_FreeSurface(src);
	return TEST_COMPLETED;
}

static int test_rotate90(void *arg)
{
	SDL_Surface *src, *r1, *r4, *tmp;
	int x, y, i, errors;
	(void)arg;
	src = create_pattern32(17, 13);
	if (!GfxTest_AssertCheck(src != NULL, "Create pattern")) {
		return TEST_ABORTED;
	}

	r1 = rotateSurface90Degrees(src, 1);
	GfxTest_AssertCheck(r1 && r1->w == 13 && r1->h == 17, "One clockwise turn swaps width and height");
	errors = 0;
	for (y = 0; r1 && y < 13; y++) {
		for (x = 0; x < 17; x++) {
			/* clockwise: src(x, y) -> dst(h-1-y, x) */
			errors += get32(r1, 12 - y, x) != get32(src, x, y);
		}
	}
	GfxTest_AssertCheck(r1 && errors == 0, "One clockwise turn maps pixels correctly (%d differing pixels)", errors);
	SDL_FreeSurface(r1);

	r4 = rotateSurface90Degrees(src, 0);
	for (i = 0; i < 4 && r4; i++) {
		tmp = rotateSurface90Degrees(r4, 1);
		SDL_FreeSurface(r4);
		r4 = tmp;
	}
	errors = 0;
	for (y = 0; r4 && y < 13; y++) {
		for (x = 0; x < 17; x++) {
			errors += get32(r4, x, y) != get32(src, x, y);
		}
	}
	GfxTest_AssertCheck(r4 && errors == 0, "Four turns are the identity (%d differing pixels)", errors);
	SDL_FreeSurface(r4);

	tmp = rotateSurface90Degrees(src, -1);
	GfxTest_AssertCheck(tmp && tmp->w == 13 && tmp->h == 17, "Negative turns (-1 = 3 clockwise) are accepted");
	errors = 0;
	for (y = 0; tmp && y < 13; y++) {
		for (x = 0; x < 17; x++) {
			/* counter-clockwise: src(x, y) -> dst(y, w-1-x) */
			errors += get32(tmp, y, 16 - x) != get32(src, x, y);
		}
	}
	GfxTest_AssertCheck(tmp && errors == 0, "Three clockwise turns map pixels correctly (%d differing pixels)", errors);
	SDL_FreeSurface(tmp);
	GfxTest_AssertCheck(rotateSurface90Degrees(NULL, 1) == NULL, "NULL source returns NULL");

	SDL_FreeSurface(src);
	return TEST_COMPLETED;
}

static int test_shrink(void *arg)
{
	SDL_Surface *src, *dst;
	int x, y;
	(void)arg;
	src = SDL_CreateRGBSurface(SDL_SWSURFACE, 8, 6, 32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
	if (!GfxTest_AssertCheck(src != NULL, "Create surface")) {
		return TEST_ABORTED;
	}
	/* checkerboard of 0 and 200: the 2x2 averages are 100 */
	for (y = 0; y < 6; y++) {
		for (x = 0; x < 8; x++) {
			*(Uint32 *)((Uint8 *)src->pixels + y * src->pitch + x * 4) = ((x + y) & 1) ? 0xFFC8C8C8u : 0xFF000000u;
		}
	}
	dst = shrinkSurface(src, 2, 2);
	GfxTest_AssertCheck(dst && dst->w == 4 && dst->h == 3, "shrinkSurface(2,2) halves the size");
	if (dst) {
		Uint32 p = get32(dst, 1, 1);
		GfxTest_AssertCheck((p & 0x00FFFFFF) == 0x00646464, "shrinkSurface averages 2x2 blocks (0x%08x)", (unsigned int)p);
	}
	SDL_FreeSurface(dst);
	GfxTest_AssertCheck(shrinkSurface(NULL, 2, 2) == NULL, "NULL source returns NULL");
	SDL_FreeSurface(src);
	return TEST_COMPLETED;
}

static int same_palette(SDL_Surface *a, SDL_Surface *b)
{
	int i;
	SDL_Palette *pa = a->format->palette, *pb = b->format->palette;
	if (pa == NULL || pb == NULL || pa->ncolors != pb->ncolors) {
		return 0;
	}
	for (i = 0; i < pa->ncolors; i++) {
		if (pa->colors[i].r != pb->colors[i].r || pa->colors[i].g != pb->colors[i].g || pa->colors[i].b != pb->colors[i].b) {
			return 0;
		}
	}
	return 1;
}

static int test_formats(void *arg)
{
	SDL_Surface *src8, *src24, *dst;
	int x, y, errors;
	(void)arg;
	src8 = GfxTest_LoadData("sample8.bmp");
	src24 = GfxTest_LoadData("sample24.bmp");
	if (src8 == NULL || src24 == NULL) {
		SDL_FreeSurface(src8);
		SDL_FreeSurface(src24);
		return TEST_ABORTED;
	}
	GfxTest_AssertCheck(src8->format->BitsPerPixel == 8 && src8->format->palette != NULL, "sample8.bmp is an 8-bit palette image");

	dst = zoomSurface(src8, 0.5, 0.5, SMOOTHING_OFF);
	GfxTest_AssertCheck(dst && dst->format->BitsPerPixel == 8 && dst->format->palette, "8-bit source stays 8-bit with palette");
	GfxTest_AssertCheck(dst && same_palette(dst, src8), "Palette is copied");
	SDL_FreeSurface(dst);

	dst = zoomSurface(src8, 1.0, 1.0, SMOOTHING_ON);
	errors = 0;
	for (y = 0; dst && y < src8->h; y++) {
		for (x = 0; x < src8->w; x++) {
			errors += GfxTest_GetPixel(dst, x, y) != GfxTest_GetPixel(src8, x, y);
		}
	}
	GfxTest_AssertCheck(dst && dst->w == src8->w && dst->h == src8->h && errors == 0,
		"8-bit zoom 1.0 keeps the palette indices (%d differing pixels)", errors);
	SDL_FreeSurface(dst);

	dst = rotozoomSurface(src8, 30.0, 1.0, SMOOTHING_ON);
	GfxTest_AssertCheck(dst && dst->format->BitsPerPixel == 8 && same_palette(dst, src8), "8-bit rotozoom result is 8-bit with the source palette (smoothing ignored)");
	SDL_FreeSurface(dst);

	dst = shrinkSurface(src8, 2, 2);
	GfxTest_AssertCheck(dst && dst->format->BitsPerPixel == 8 && same_palette(dst, src8), "8-bit shrink result is 8-bit with the source palette");
	SDL_FreeSurface(dst);

	dst = rotozoomSurface(src24, 30.0, 0.5, SMOOTHING_ON);
	GfxTest_AssertCheck(dst && dst->format->BitsPerPixel == 32, "24-bit source is converted to 32-bit");
	SDL_FreeSurface(dst);
	dst = zoomSurface(src24, 0.5, 0.5, SMOOTHING_ON);
	GfxTest_AssertCheck(dst && dst->format->BitsPerPixel == 32, "24-bit zoom result is 32-bit");
	SDL_FreeSurface(dst);

	GfxTest_AssertCheck(rotozoomSurface(NULL, 30.0, 1.0, SMOOTHING_ON) == NULL, "rotozoomSurface NULL source returns NULL");
	GfxTest_AssertCheck(zoomSurface(NULL, 1.0, 1.0, SMOOTHING_ON) == NULL, "zoomSurface NULL source returns NULL");
	SDL_FreeSurface(src8);
	SDL_FreeSurface(src24);
	return TEST_COMPLETED;
}

/* Blits four transformed versions of a 24x24 pattern into the quadrants of a canvas. */
static int test_golden_rotozoom(void *arg)
{
	SDL_Surface *canvas, *src, *tile[4];
	int i;
	(void)arg;
	canvas = GfxTest_CreateCanvas(64, 64, 32);
	src = create_pattern32(24, 24);
	if (canvas == NULL || src == NULL) {
		SDL_FreeSurface(canvas);
		SDL_FreeSurface(src);
		return TEST_ABORTED;
	}
	tile[0] = rotozoomSurface(src, 30.0, 1.0, SMOOTHING_OFF);
	tile[1] = rotozoomSurface(src, 30.0, 1.0, SMOOTHING_ON);
	tile[2] = rotozoomSurfaceXY(src, 0.0, 1.25, 0.75, SMOOTHING_ON);
	tile[3] = zoomSurface(src, 0.6, 1.3, SMOOTHING_ON);
	for (i = 0; i < 4; i++) {
		SDL_Rect dst = {(Sint16)((i % 2) * 32), (Sint16)((i / 2) * 32), 32, 32};
		SDL_Rect clip = {0, 0, 32, 32};
		if (GfxTest_AssertCheck(tile[i] != NULL, "Tile %d created", i)) {
			SDL_SetAlpha(tile[i], 0, 255); /* copy the color channels without blending */
			SDL_BlitSurface(tile[i], &clip, canvas, &dst);
			SDL_FreeSurface(tile[i]);
		}
	}
	SDL_FreeSurface(src);
	GfxTest_CompareGolden(canvas, "rotozoom");
	SDL_FreeSurface(canvas);
	return TEST_COMPLETED;
}

/* 8-bit zoom with flips (ROTO-002: signed step tables) must map pixels like the 32-bit path. */
static int test_zoom_8bit_flip(void *arg)
{
	SDL_Surface *src, *dst;
	int x, y, errors, fx, fy;
	(void)arg;
	src = SDL_CreateRGBSurface(SDL_SWSURFACE, 9, 7, 8, 0, 0, 0, 0);
	if (!GfxTest_AssertCheck(src != NULL, "Create 8-bit surface")) {
		return TEST_ABORTED;
	}
	for (y = 0; y < 7; y++) {
		for (x = 0; x < 9; x++) {
			((Uint8 *)src->pixels)[y * src->pitch + x] = (Uint8)(y * 9 + x);
		}
	}
	for (fy = 0; fy < 2; fy++) {
		for (fx = 0; fx < 2; fx++) {
			double zx = fx ? -2.0 : 2.0, zy = fy ? -3.0 : 3.0;
			dst = zoomSurface(src, zx, zy, SMOOTHING_OFF);
			errors = 0;
			for (y = 0; dst && y < 21; y++) {
				for (x = 0; x < 18; x++) {
					int sx = fx ? 8 - x / 2 : x / 2;
					int sy = fy ? 6 - y / 3 : y / 3;
					errors += ((Uint8 *)dst->pixels)[y * dst->pitch + x] != (Uint8)(sy * 9 + sx);
				}
			}
			GfxTest_AssertCheck(dst && dst->w == 18 && dst->h == 21 && errors == 0, "8-bit zoom (%g,%g) maps pixels correctly (%d differing pixels)", zx,
				zy, errors);
			SDL_FreeSurface(dst);
		}
	}
	GfxTest_AssertCheck(shrinkSurface(src, 0, 1) == NULL, "shrinkSurface factorx=0 returns NULL (ROTO-003)");
	GfxTest_AssertCheck(shrinkSurface(src, 1, -2) == NULL, "shrinkSurface factory<0 returns NULL (ROTO-003)");
	SDL_FreeSurface(src);
	return TEST_COMPLETED;
}

/* Rotozoom with different horizontal and vertical zoom factors (ROTO-001). */
static int test_golden_rotozoom_xy(void *arg)
{
	SDL_Surface *canvas, *src, *tile[4];
	int i;
	(void)arg;
	canvas = GfxTest_CreateCanvas(64, 64, 32);
	src = create_pattern32(16, 16);
	if (canvas == NULL || src == NULL) {
		SDL_FreeSurface(canvas);
		SDL_FreeSurface(src);
		return TEST_ABORTED;
	}
	tile[0] = rotozoomSurfaceXY(src, 30.0, 1.75, 0.75, SMOOTHING_OFF);
	tile[1] = rotozoomSurfaceXY(src, 30.0, 1.75, 0.75, SMOOTHING_ON);
	tile[2] = rotozoomSurfaceXY(src, 90.0, 0.5, 1.5, SMOOTHING_OFF);
	tile[3] = rotozoomSurfaceXY(src, -45.0, -1.25, 0.75, SMOOTHING_ON);
	for (i = 0; i < 4; i++) {
		SDL_Rect dst = {(Sint16)((i % 2) * 32), (Sint16)((i / 2) * 32), 32, 32};
		SDL_Rect clip = {0, 0, 32, 32};
		if (GfxTest_AssertCheck(tile[i] != NULL, "Tile %d created", i)) {
			SDL_SetAlpha(tile[i], 0, 255); /* copy the color channels without blending */
			SDL_BlitSurface(tile[i], &clip, canvas, &dst);
			SDL_FreeSurface(tile[i]);
		}
	}
	SDL_FreeSurface(src);
	GfxTest_CompareGolden(canvas, "rotozoom_xy");
	SDL_FreeSurface(canvas);
	return TEST_COMPLETED;
}
/* Non-finite and huge factors are rejected instead of converting NaN/inf/huge sizes to int (ROTO-004). */
static int test_invalid_factors(void *arg)
{
	SDL_Surface *src = create_pattern32(16, 16);
	int w = -1, h = -1;
	(void)arg;
	if (!GfxTest_AssertCheck(src != NULL, "Create pattern")) {
		return TEST_ABORTED;
	}
	GfxTest_AssertCheck(zoomSurface(src, NAN, 1.0, SMOOTHING_OFF) == NULL, "zoomSurface(NaN) returns NULL");
	GfxTest_AssertCheck(zoomSurface(src, 1.0, INFINITY, SMOOTHING_OFF) == NULL, "zoomSurface(inf) returns NULL");
	GfxTest_AssertCheck(zoomSurface(src, 1e12, 1.0, SMOOTHING_OFF) == NULL, "zoomSurface(1e12) returns NULL");
	GfxTest_AssertCheck(rotozoomSurface(src, NAN, 1.0, SMOOTHING_OFF) == NULL, "rotozoomSurface(angle NaN) returns NULL");
	GfxTest_AssertCheck(rotozoomSurface(src, 30.0, INFINITY, SMOOTHING_OFF) == NULL, "rotozoomSurface(zoom inf) returns NULL");
	GfxTest_AssertCheck(rotozoomSurfaceXY(src, 30.0, 1e12, 1.0, SMOOTHING_OFF) == NULL, "rotozoomSurfaceXY(1e12) returns NULL");
	zoomSurfaceSize(16, 16, NAN, 1.0, &w, &h);
	GfxTest_AssertCheck(w == 0 && h == 0, "zoomSurfaceSize(NaN) is 0x0 (%dx%d)", w, h);
	zoomSurfaceSize(16, 16, 1e12, 1.0, &w, &h);
	GfxTest_AssertCheck(w == 0 && h == 0, "zoomSurfaceSize(1e12) is 0x0 (%dx%d)", w, h);
	rotozoomSurfaceSize(16, 16, 30.0, 1e12, &w, &h);
	GfxTest_AssertCheck(w == 0 && h == 0, "rotozoomSurfaceSize(1e12) is 0x0 (%dx%d)", w, h);
	rotozoomSurfaceSizeXY(16, 16, NAN, 1.0, 1.0, &w, &h);
	GfxTest_AssertCheck(w == 0 && h == 0, "rotozoomSurfaceSizeXY(angle NaN) is 0x0 (%dx%d)", w, h);
	zoomSurfaceSize(1000, 1, 100.0, 1.0, &w, &h);
	GfxTest_AssertCheck(w == 100000 && h == 1, "large valid zoom is kept (%dx%d)", w, h);
	SDL_FreeSurface(src);
	return TEST_COMPLETED;
}
static const GfxTestCase sizeRef = {test_size_functions, "rotozoom_size", "Size calculations", TEST_ENABLED};
static const GfxTestCase sizeXYRef = {test_size_xy, "rotozoom_size_xy", "rotozoomSurfaceSizeXY (ROTO-001)", TEST_ENABLED};
static const GfxTestCase zoom8Ref = {test_zoom_8bit_flip, "rotozoom_zoom_8bit_flip", "8-bit zoom with flips (ROTO-002, ROTO-003)", TEST_ENABLED};
static const GfxTestCase goldenXYRef = {test_golden_rotozoom_xy, "golden_rotozoom_xy", "Golden image: rotozoom XY (ROTO-001)", TEST_ENABLED};
static const GfxTestCase zoomRef = {test_zoom_identity_and_flip, "rotozoom_zoom_identity_flip", "Zoom identity, flips, 2x", TEST_ENABLED};
static const GfxTestCase rot90Ref = {test_rotate90, "rotozoom_rotate90", "rotateSurface90Degrees", TEST_ENABLED};
static const GfxTestCase shrinkRef = {test_shrink, "rotozoom_shrink", "shrinkSurface", TEST_ENABLED};
static const GfxTestCase formatsRef = {test_formats, "rotozoom_formats", "8/24/32-bit handling", TEST_ENABLED};
static const GfxTestCase goldenRef = {test_golden_rotozoom, "golden_rotozoom", "Golden image: rotozoom", TEST_ENABLED};

static const GfxTestCase invalidRef = {test_invalid_factors, "rotozoom_invalid_factors", "NaN, infinite and huge factors (ROTO-004)", TEST_ENABLED};

static const GfxTestCase *rotozoomTests[] = {&sizeRef, &sizeXYRef, &zoomRef, &rot90Ref, &shrinkRef, &formatsRef, &zoom8Ref, &goldenRef, &goldenXYRef, &invalidRef, NULL};

const GfxTestSuite rotozoomTestSuite = {"Rotozoom", NULL, rotozoomTests, NULL};
