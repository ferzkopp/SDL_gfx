/*
 * Tests for SDL_gfxBlitFunc: SDL_gfxBlitRGBA (RGBA->RGBA blit that blends the color channels with
 * an adjusted source alpha and keeps/accumulates the destination alpha), SDL_gfxSetAlpha and
 * SDL_gfxMultiplyAlpha. All checks are exact pixel comparisons on small 32-bit surfaces.
 *
 * Implemented blit formula (SDL_gfxBlitFunc.c, _SDL_gfxBlitBlitterRGBA):
 *   A' = GFX_ALPHA_ADJUST_ARRAY[sA]
 *   dC = dC + (sC - dC) * A' / 255   for C in R, G, B
 *   dA = dA | A'
 */
#include "gfxtest.h"

#include "SDL_gfxBlitFunc.h"

#define AMASK 0xFF000000u

static SDL_Surface *create_argb(int w, int h)
{
	SDL_Surface *s = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, AMASK);
	GfxTest_AssertCheck(s != NULL, "Create %dx%d ARGB surface", w, h);
	return s;
}

static Uint32 *pixel32(SDL_Surface *s, int x, int y)
{
	return (Uint32 *)((Uint8 *)s->pixels + y * s->pitch + x * 4);
}

static Uint32 argb(Uint32 a, Uint32 r, Uint32 g, Uint32 b)
{
	return (a << 24) | (r << 16) | (g << 8) | b;
}

/* Measures the alpha adjustment table through the blitter: white with alpha i over transparent
   black yields A' in every channel. GFX_ALPHA_ADJUST_ARRAY itself is not exported from the DLL. */
static int measure_alpha_table(Uint32 table[256])
{
	SDL_Surface *src = create_argb(256, 1), *dst = create_argb(256, 1);
	int i, ok = 1, result;
	if (src == NULL || dst == NULL) {
		SDL_FreeSurface(src);
		SDL_FreeSurface(dst);
		return 0;
	}
	for (i = 0; i < 256; i++) {
		*pixel32(src, i, 0) = argb((Uint32)i, 255, 255, 255);
		*pixel32(dst, i, 0) = 0;
	}
	result = SDL_gfxBlitRGBA(src, NULL, dst, NULL);
	GfxTest_AssertCheck(result == 1, "SDL_gfxBlitRGBA returns 1 when a blit was performed (%d)", result);
	for (i = 0; i < 256; i++) {
		Uint32 p = *pixel32(dst, i, 0);
		Uint32 a = p >> 24;
		table[i] = a;
		if (((p >> 16) & 0xFF) != a || ((p >> 8) & 0xFF) != a || (p & 0xFF) != a) {
			GfxTest_Log("alpha %d: unexpected pixel 0x%08x", i, (unsigned int)p);
			ok = 0;
		}
	}
	SDL_FreeSurface(src);
	SDL_FreeSurface(dst);
	return ok;
}

static int test_alpha_table(void *arg)
{
	Uint32 t[256];
	int i, monotonic = 1, brighter = 1;
	(void)arg;
	GfxTest_AssertCheck(measure_alpha_table(t), "White over transparent black gives A' in all channels");
	for (i = 1; i < 256; i++) {
		monotonic &= t[i] >= t[i - 1];
		brighter &= t[i] >= (Uint32)i;
	}
	GfxTest_AssertCheck(t[0] == 0 && t[255] == 255, "A'(0) = 0 and A'(255) = 255 (%u, %u)", (unsigned int)t[0], (unsigned int)t[255]);
	GfxTest_AssertCheck(t[1] == 15 && t[128] == 180, "A'(1) = 15 and A'(128) = 180 (%u, %u)", (unsigned int)t[1], (unsigned int)t[128]);
	GfxTest_AssertCheck(monotonic, "The adjusted alpha is monotonic");
	GfxTest_AssertCheck(brighter, "The adjusted alpha is never below the source alpha");
	for (i = 0; i < 256; i++) {
		monotonic &= GFX_ALPHA_ADJUST_ARRAY[i] == t[i];
	}
	/* links only if the table is exported from the DLL (BLIT-003) */
	GfxTest_AssertCheck(monotonic, "GFX_ALPHA_ADJUST_ARRAY matches the blitter");
	return TEST_COMPLETED;
}

/* Blits random pixels and compares with the formula. darker != 0 makes every source channel
   darker than the destination channel, otherwise brighter or equal. */
static int check_blend(int darker)
{
	Uint32 t[256];
	SDL_Surface *src, *dst;
	Uint32 expected[16 * 16];
	int x, y, c, errors = 0;

	if (!measure_alpha_table(t)) {
		return TEST_ABORTED;
	}
	src = create_argb(16, 16);
	dst = create_argb(16, 16);
	if (src == NULL || dst == NULL) {
		SDL_FreeSurface(src);
		SDL_FreeSurface(dst);
		return TEST_ABORTED;
	}
	for (y = 0; y < 16; y++) {
		for (x = 0; x < 16; x++) {
			Uint32 s[3], d[3], e[3];
			Uint32 sa = (Uint32)GfxTest_RandomIntRange(0, 255);
			Uint32 da = (Uint32)GfxTest_RandomIntRange(0, 255);
			for (c = 0; c < 3; c++) {
				if (darker) {
					d[c] = (Uint32)GfxTest_RandomIntRange(1, 255);
					s[c] = (Uint32)GfxTest_RandomIntRange(0, (int)d[c] - 1);
				} else {
					d[c] = (Uint32)GfxTest_RandomIntRange(0, 255);
					s[c] = (Uint32)GfxTest_RandomIntRange((int)d[c], 255);
				}
				e[c] = (Uint32)((int)d[c] + (((int)s[c] - (int)d[c]) * (int)t[sa]) / 255);
			}
			*pixel32(src, x, y) = argb(sa, s[0], s[1], s[2]);
			*pixel32(dst, x, y) = argb(da, d[0], d[1], d[2]);
			expected[y * 16 + x] = argb(da | t[sa], e[0], e[1], e[2]);
		}
	}
	GfxTest_AssertCheck(SDL_gfxBlitRGBA(src, NULL, dst, NULL) == 1, "SDL_gfxBlitRGBA returns 1");
	for (y = 0; y < 16; y++) {
		for (x = 0; x < 16; x++) {
			if (*pixel32(dst, x, y) != expected[y * 16 + x]) {
				if (errors == 0) {
					GfxTest_Log("first mismatch at (%d,%d): 0x%08x expected 0x%08x", x, y, (unsigned int)*pixel32(dst, x, y),
						(unsigned int)expected[y * 16 + x]);
				}
				errors++;
			}
		}
	}
	GfxTest_AssertCheck(errors == 0, "Blended pixels match the formula with %s source colors (%d of 256 differ)",
		darker ? "darker" : "brighter or equal", errors);
	SDL_FreeSurface(src);
	SDL_FreeSurface(dst);
	return TEST_COMPLETED;
}

static int test_blend_brighter(void *arg)
{
	(void)arg;
	return check_blend(0);
}

/* BLIT-001: GFX_ALPHA_BLEND computed (sC - dC) with unsigned operands, so a
   source channel darker than the destination wraps around: the result is off by one and the
   overflow bits are OR'ed into the neighboring channel/alpha by GFX_PIXEL_FROM_RGBA. */
static int test_blend_darker(void *arg)
{
	(void)arg;
	return check_blend(1);
}

/* Source rectangle clipping, destination clip rectangle and return values. */
static int test_clipping(void *arg)
{
	SDL_Surface *src, *dst;
	SDL_Rect clip = {2, 2, 4, 4};
	SDL_Rect sr, dr;
	int x, y, errors, result;
	const Uint32 white = argb(255, 255, 255, 255);
	(void)arg;

	src = create_argb(8, 8);
	dst = create_argb(8, 8);
	if (src == NULL || dst == NULL) {
		SDL_FreeSurface(src);
		SDL_FreeSurface(dst);
		return TEST_ABORTED;
	}
	SDL_FillRect(src, NULL, white);

	SDL_FillRect(dst, NULL, 0);
	SDL_SetClipRect(dst, &clip);
	dr.x = 0;
	dr.y = 0;
	dr.w = 8;
	dr.h = 8;
	result = SDL_gfxBlitRGBA(src, NULL, dst, &dr);
	SDL_SetClipRect(dst, NULL);
	errors = 0;
	for (y = 0; y < 8; y++) {
		for (x = 0; x < 8; x++) {
			int inside = x >= 2 && x < 6 && y >= 2 && y < 6;
			errors += *pixel32(dst, x, y) != (inside ? white : 0u);
		}
	}
	GfxTest_AssertCheck(result == 1 && errors == 0, "Blit honors the destination clip rectangle (result %d, %d wrong pixels)", result, errors);

	/* source rectangle partly outside the source: the destination position is shifted */
	SDL_FillRect(dst, NULL, 0);
	sr.x = -2;
	sr.y = -3;
	sr.w = 4;
	sr.h = 5;
	dr.x = 1;
	dr.y = 1;
	result = SDL_gfxBlitRGBA(src, &sr, dst, &dr);
	errors = 0;
	for (y = 0; y < 8; y++) {
		for (x = 0; x < 8; x++) {
			int inside = x >= 3 && x < 5 && y >= 4 && y < 6;
			errors += *pixel32(dst, x, y) != (inside ? white : 0u);
		}
	}
	GfxTest_AssertCheck(result == 1 && errors == 0, "Source rectangle is clipped to the source surface (result %d, %d wrong pixels)", result, errors);

	/* destination partly outside: clipped against the surface */
	SDL_FillRect(dst, NULL, 0);
	dr.x = 6;
	dr.y = -6;
	result = SDL_gfxBlitRGBA(src, NULL, dst, &dr);
	errors = 0;
	for (y = 0; y < 8; y++) {
		for (x = 0; x < 8; x++) {
			int inside = x >= 6 && y < 2;
			errors += *pixel32(dst, x, y) != (inside ? white : 0u);
		}
	}
	GfxTest_AssertCheck(result == 1 && errors == 0, "Destination rectangle is clipped to the surface (result %d, %d wrong pixels)", result, errors);

	/* fully clipped: nothing drawn, returns 0 */
	SDL_FillRect(dst, NULL, 0);
	dr.x = 100;
	dr.y = 100;
	result = SDL_gfxBlitRGBA(src, NULL, dst, &dr);
	GfxTest_AssertCheck(result == 0, "Fully clipped blit returns 0 (%d)", result);
	GfxTest_AssertCheck(GfxTest_CountPixelsNot(dst, 0) == 0, "Fully clipped blit does not draw");

	SDL_FreeSurface(src);
	SDL_FreeSurface(dst);
	return TEST_COMPLETED;
}

static int test_blit_invalid(void *arg)
{
	SDL_Surface *s = create_argb(4, 4), *d = create_argb(4, 4);
	(void)arg;
	if (s == NULL || d == NULL) {
		SDL_FreeSurface(s);
		SDL_FreeSurface(d);
		return TEST_ABORTED;
	}
	GfxTest_AssertCheck(SDL_gfxBlitRGBA(NULL, NULL, d, NULL) == -1, "SDL_gfxBlitRGBA(src=NULL) returns -1");
	GfxTest_AssertCheck(SDL_gfxBlitRGBA(s, NULL, NULL, NULL) == -1, "SDL_gfxBlitRGBA(dst=NULL) returns -1");
	if (GfxTest_IsSdl12Compat()) {
		/* sdl12-compat does not maintain the 'locked' field of SDL 1.2 surfaces */
		GfxTest_Log("sdl12-compat: locked surface checks skipped");
	} else {
		SDL_LockSurface(d);
		GfxTest_AssertCheck(SDL_gfxBlitRGBA(s, NULL, d, NULL) == -1, "SDL_gfxBlitRGBA with a locked destination returns -1");
		SDL_UnlockSurface(d);
		SDL_LockSurface(s);
		GfxTest_AssertCheck(SDL_gfxBlitRGBA(s, NULL, d, NULL) == -1, "SDL_gfxBlitRGBA with a locked source returns -1");
		SDL_UnlockSurface(s);
	}
	SDL_FreeSurface(s);
	SDL_FreeSurface(d);
	return TEST_COMPLETED;
}

/* --- SDL_gfxSetAlpha / SDL_gfxMultiplyAlpha ------------------------------------------------- */

static void fill_random_pixels(SDL_Surface *s)
{
	int x, y;
	for (y = 0; y < s->h; y++) {
		for (x = 0; x < s->w; x++) {
			*pixel32(s, x, y) = GfxTest_RandomUint32();
		}
	}
}

/* Checks that the alpha channel (mask amask) of every pixel equals expect(old alpha) and that the
   color channels are unchanged. */
static int alpha_errors(SDL_Surface *s, const Uint32 *before, Uint32 amask, int mode, Uint8 a)
{
	int x, y, errors = 0;
	int ashift = amask == AMASK ? 24 : 0;
	for (y = 0; y < s->h; y++) {
		for (x = 0; x < s->w; x++) {
			Uint32 old = before[y * s->w + x];
			Uint32 oldA = (old & amask) >> ashift;
			Uint32 newA = mode == 0 ? a : (oldA * a) >> 8;
			Uint32 expected = (old & ~amask) | (newA << ashift);
			errors += *pixel32(s, x, y) != expected;
		}
	}
	return errors;
}

static int run_alpha_functions(Uint32 rmask, Uint32 gmask, Uint32 bmask, Uint32 amask)
{
	static const Uint8 values[] = {0, 1, 127, 128, 254};
	Uint32 before[7 * 3];
	SDL_Surface *s = SDL_CreateRGBSurface(SDL_SWSURFACE, 7, 3, 32, rmask, gmask, bmask, amask);
	int i, x, y, r;

	if (!GfxTest_AssertCheck(s != NULL, "Create surface with Amask 0x%08x", (unsigned int)amask)) {
		return TEST_ABORTED;
	}
	for (i = 0; i < (int)sizeof(values); i++) {
		fill_random_pixels(s);
		for (y = 0; y < 3; y++) {
			for (x = 0; x < 7; x++) {
				before[y * 7 + x] = *pixel32(s, x, y);
			}
		}
		r = SDL_gfxSetAlpha(s, values[i]);
		GfxTest_AssertCheck(r == 1 && alpha_errors(s, before, amask, 0, values[i]) == 0,
			"SDL_gfxSetAlpha(%u) sets the alpha channel (Amask 0x%08x) and keeps the colors (result %d)", values[i], (unsigned int)amask, r);

		fill_random_pixels(s);
		for (y = 0; y < 3; y++) {
			for (x = 0; x < 7; x++) {
				before[y * 7 + x] = *pixel32(s, x, y);
			}
		}
		r = SDL_gfxMultiplyAlpha(s, values[i]);
		GfxTest_AssertCheck(r == 1 && alpha_errors(s, before, amask, 1, values[i]) == 0,
			"SDL_gfxMultiplyAlpha(%u) scales the alpha channel (Amask 0x%08x) by a/256 and keeps the colors (result %d)", values[i], (unsigned int)amask, r);
	}

	fill_random_pixels(s);
	for (y = 0; y < 3; y++) {
		for (x = 0; x < 7; x++) {
			before[y * 7 + x] = *pixel32(s, x, y);
		}
	}
	r = SDL_gfxMultiplyAlpha(s, 255);
	i = 0;
	for (y = 0; y < 3; y++) {
		for (x = 0; x < 7; x++) {
			i += *pixel32(s, x, y) != before[y * 7 + x];
		}
	}
	GfxTest_AssertCheck(r == 0 && i == 0, "SDL_gfxMultiplyAlpha(255) is a no-op returning 0 (result %d, %d changed pixels)", r, i);
	SDL_FreeSurface(s);
	return TEST_COMPLETED;
}

static int test_alpha_functions(void *arg)
{
	(void)arg;
	return run_alpha_functions(0x00FF0000, 0x0000FF00, 0x000000FF, AMASK);
}

/* BLIT-002: the alpha byte offset was hardcoded (byte 3 on little-endian)
   instead of being derived from Amask, so RGBA8888 surfaces get their red channel modified. */
static int test_alpha_functions_rgba(void *arg)
{
	(void)arg;
	return run_alpha_functions(0xFF000000, 0x00FF0000, 0x0000FF00, 0x000000FF);
}

static int test_alpha_invalid(void *arg)
{
	SDL_Surface *s24 = SDL_CreateRGBSurface(SDL_SWSURFACE, 4, 4, 24, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
	SDL_Surface *s16 = SDL_CreateRGBSurface(SDL_SWSURFACE, 4, 4, 16, 0xF800, 0x07E0, 0x001F, 0);
	SDL_Surface *s8 = SDL_CreateRGBSurface(SDL_SWSURFACE, 4, 4, 8, 0, 0, 0, 0);
	(void)arg;
	GfxTest_AssertCheck(SDL_gfxSetAlpha(NULL, 1) == -1, "SDL_gfxSetAlpha(NULL) returns -1");
	GfxTest_AssertCheck(SDL_gfxMultiplyAlpha(NULL, 1) == -1, "SDL_gfxMultiplyAlpha(NULL) returns -1");
	GfxTest_AssertCheck(s24 && SDL_gfxSetAlpha(s24, 1) == -1, "SDL_gfxSetAlpha on a 24-bit surface returns -1");
	GfxTest_AssertCheck(s16 && SDL_gfxSetAlpha(s16, 1) == -1, "SDL_gfxSetAlpha on a 16-bit surface returns -1");
	GfxTest_AssertCheck(s8 && SDL_gfxSetAlpha(s8, 1) == -1, "SDL_gfxSetAlpha on an 8-bit surface returns -1");
	GfxTest_AssertCheck(s24 && SDL_gfxMultiplyAlpha(s24, 1) == -1, "SDL_gfxMultiplyAlpha on a 24-bit surface returns -1");
	GfxTest_AssertCheck(s8 && SDL_gfxMultiplyAlpha(s8, 255) == -1, "SDL_gfxMultiplyAlpha(255) on an 8-bit surface returns -1");
	SDL_FreeSurface(s24);
	SDL_FreeSurface(s16);
	SDL_FreeSurface(s8);
	return TEST_COMPLETED;
}

static const GfxTestCase alphaTableRef = {test_alpha_table, "blit_alpha_table", "Adjusted source alpha (GFX_ALPHA_ADJUST_ARRAY)", TEST_ENABLED};
static const GfxTestCase blendBrighterRef = {test_blend_brighter, "blit_blend_brighter", "Blend formula, source brighter than destination", TEST_ENABLED};
static const GfxTestCase blendDarkerRef = {test_blend_darker, "blit_blend_darker", "Blend formula, source darker than destination (BLIT-001)", TEST_ENABLED};
static const GfxTestCase clippingRef = {test_clipping, "blit_clipping", "Clipping and return values", TEST_ENABLED};
static const GfxTestCase blitInvalidRef = {test_blit_invalid, "blit_invalid", "Invalid parameters return -1", TEST_ENABLED};
static const GfxTestCase alphaRef = {test_alpha_functions, "blit_set_multiply_alpha", "SDL_gfxSetAlpha / SDL_gfxMultiplyAlpha on ARGB8888", TEST_ENABLED};
static const GfxTestCase alphaRgbaRef = {test_alpha_functions_rgba, "blit_set_multiply_alpha_rgba", "SDL_gfxSetAlpha / SDL_gfxMultiplyAlpha on RGBA8888 (BLIT-002)", TEST_ENABLED};
static const GfxTestCase alphaInvalidRef = {test_alpha_invalid, "blit_alpha_invalid", "SDL_gfxSetAlpha / SDL_gfxMultiplyAlpha invalid surfaces", TEST_ENABLED};

static const GfxTestCase *blitFuncTests[] = {
	&alphaTableRef, &blendBrighterRef, &blendDarkerRef, &clippingRef, &blitInvalidRef, &alphaRef, &alphaRgbaRef, &alphaInvalidRef, NULL};

const GfxTestSuite blitFuncTestSuite = {"BlitFunc", NULL, blitFuncTests, NULL};
