#include "gfxtest.h"

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

GfxTestOptions gfxtest_options = {GFXTEST_GOLDEN_DIR, GFXTEST_DATA_DIR, GFXTEST_FONT_DIR, "failed", 0};

/* --- Assertions and logging ------------------------------------------------------------------ */

static const char *current_suite = NULL;
static const char *current_test = NULL;
static int asserts_passed = 0;
static int asserts_failed = 0;

static void vlog(const char *prefix, const char *format, va_list ap)
{
	fputs(prefix, stdout);
	vfprintf(stdout, format, ap);
	fputc('\n', stdout);
	fflush(stdout);
}

void GfxTest_Log(const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	vlog("  ", format, ap);
	va_end(ap);
}

int GfxTest_AssertCheckImpl(const char *file, int line, int condition, const char *format, ...)
{
	char message[1024];
	va_list ap;
	const char *base = file;
	const char *p;

	for (p = file; *p; p++) {
		if (*p == '/' || *p == '\\') {
			base = p + 1;
		}
	}
	va_start(ap, format);
	vsnprintf(message, sizeof(message), format, ap);
	va_end(ap);
	message[sizeof(message) - 1] = '\0';

	if (condition) {
		asserts_passed++;
		printf("  Assert '%s': Passed\n", message);
	} else {
		asserts_failed++;
		printf("  Assert '%s': FAILED (%s:%d)\n", message, base, line);
	}
	fflush(stdout);
	return condition;
}

/* --- Crash reporting ------------------------------------------------------------------------- */

static void crash_handler(int sig)
{
	fprintf(stdout, "CRASH: signal %d in test '%s' of suite '%s'\n", sig, current_test ? current_test : "(none)",
		current_suite ? current_suite : "(none)");
	fflush(stdout);
	_Exit(3);
}

/* --- Runner ---------------------------------------------------------------------------------- */

int GfxTest_RunSuites(const GfxTestSuite **suites, const char *filter, int run_disabled)
{
	int s, t, matched = 0;
	int total_passed = 0, total_failed = 0, total_skipped = 0;

	signal(SIGSEGV, crash_handler);
	signal(SIGFPE, crash_handler);
	signal(SIGILL, crash_handler);
	signal(SIGABRT, crash_handler);

	for (s = 0; suites[s]; s++) {
		const GfxTestSuite *suite = suites[s];
		int suite_match = (filter == NULL) || (strcmp(filter, suite->name) == 0);
		int passed = 0, failed = 0, skipped = 0, ran = 0;

		for (t = 0; suite->testCases[t]; t++) {
			const GfxTestCase *tc = suite->testCases[t];
			int result;

			if (!suite_match && strcmp(filter, tc->name) != 0) {
				continue;
			}
			if (!ran) {
				printf("===== Suite '%s' =====\n", suite->name);
				ran = 1;
			}
			matched++;
			if (!tc->enabled && !run_disabled) {
				printf("--- Test '%s' (%s): SKIPPED (disabled)\n", tc->name, tc->description);
				skipped++;
				continue;
			}

			printf("--- Test '%s' (%s)\n", tc->name, tc->description);
			fflush(stdout);
			current_suite = suite->name;
			current_test = tc->name;
			asserts_passed = asserts_failed = 0;
			GfxTest_RandomSeed(GfxTest_Crc32(tc->name, strlen(tc->name)));

			if (suite->setUp) {
				suite->setUp(NULL);
			}
			result = tc->testCase(NULL);
			if (suite->tearDown) {
				suite->tearDown(NULL);
			}

			if (result == TEST_ABORTED || asserts_failed > 0) {
				printf("--- Test '%s': FAILED (%d asserts passed, %d failed%s)\n", tc->name, asserts_passed, asserts_failed,
					result == TEST_ABORTED ? ", aborted" : "");
				failed++;
			} else {
				printf("--- Test '%s': Passed (%d asserts)\n", tc->name, asserts_passed);
				passed++;
			}
			fflush(stdout);
			current_test = NULL;
		}
		if (ran) {
			printf("===== Suite '%s': %d passed, %d failed, %d skipped (disabled) =====\n", suite->name, passed, failed,
				skipped);
		}
		total_passed += passed;
		total_failed += failed;
		total_skipped += skipped;
	}

	if (matched == 0) {
		printf("No suite or test matches the filter '%s'\n", filter ? filter : "");
		fflush(stdout);
		return 2;
	}
	printf("===== Total: %d passed, %d failed, %d skipped (disabled) =====\n", total_passed, total_failed, total_skipped);
	fflush(stdout);
	return total_failed ? 1 : 0;
}

/* --- PRNG and CRC32 ---------------------------------------------------------------------------- */

static Uint32 rng_state = 0x12345678u;

void GfxTest_RandomSeed(Uint32 seed)
{
	rng_state = seed ? seed : 0x12345678u;
}

Uint32 GfxTest_RandomUint32(void)
{
	Uint32 x = rng_state;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	rng_state = x;
	return x;
}

Uint8 GfxTest_RandomUint8(void)
{
	return (Uint8)(GfxTest_RandomUint32() >> 24);
}

int GfxTest_RandomIntRange(int min, int max)
{
	Uint32 range = (Uint32)(max - min) + 1u;
	if (range == 0) {
		return (int)GfxTest_RandomUint32();
	}
	return min + (int)(GfxTest_RandomUint32() % range);
}

Uint32 GfxTest_Crc32(const void *data, size_t length)
{
	const Uint8 *p = (const Uint8 *)data;
	Uint32 crc = 0xFFFFFFFFu;
	size_t i;
	int k;
	for (i = 0; i < length; i++) {
		crc ^= p[i];
		for (k = 0; k < 8; k++) {
			crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
		}
	}
	return crc ^ 0xFFFFFFFFu;
}

/* --- Surfaces ---------------------------------------------------------------------------------- */

SDL_Surface *GfxTest_CreateCanvas(int w, int h, int bpp)
{
	SDL_Surface *s = NULL;
	switch (bpp) {
		case 8:
			s = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 8, 0, 0, 0, 0);
			if (s) {
				/* 3-3-2 palette */
				SDL_Color colors[256];
				int i;
				for (i = 0; i < 256; i++) {
					colors[i].r = (Uint8)(((i >> 5) & 7) * 255 / 7);
					colors[i].g = (Uint8)(((i >> 2) & 7) * 255 / 7);
					colors[i].b = (Uint8)((i & 3) * 255 / 3);
					colors[i].unused = 0;
				}
				SDL_SetColors(s, colors, 0, 256);
			}
			break;
		case 16:
			s = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 16, 0xF800, 0x07E0, 0x001F, 0);
			break;
		case 24:
			s = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 24, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
			break;
		case 32:
			s = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
			break;
		default:
			break;
	}
	if (s == NULL) {
		GfxTest_AssertCheck(0, "Create %dx%d canvas with %d bpp: %s", w, h, bpp, SDL_GetError());
		return NULL;
	}
	GfxTest_ClearCanvas(s, 0, 0, 0);
	return s;
}

void GfxTest_ClearCanvas(SDL_Surface *canvas, Uint8 r, Uint8 g, Uint8 b)
{
	SDL_SetClipRect(canvas, NULL);
	SDL_FillRect(canvas, NULL, SDL_MapRGB(canvas->format, r, g, b));
}

Uint32 GfxTest_GetPixel(SDL_Surface *s, int x, int y)
{
	const Uint8 *p;
	Uint32 v = 0;
	if (x < 0 || y < 0 || x >= s->w || y >= s->h) {
		return 0;
	}
	if (SDL_MUSTLOCK(s)) {
		SDL_LockSurface(s);
	}
	p = (const Uint8 *)s->pixels + y * s->pitch + x * s->format->BytesPerPixel;
	switch (s->format->BytesPerPixel) {
		case 1:
			v = *p;
			break;
		case 2:
			v = *(const Uint16 *)p;
			break;
		case 3:
#if SDL_BYTEORDER == SDL_LIL_ENDIAN
			v = (Uint32)p[0] | ((Uint32)p[1] << 8) | ((Uint32)p[2] << 16);
#else
			v = ((Uint32)p[0] << 16) | ((Uint32)p[1] << 8) | (Uint32)p[2];
#endif
			break;
		case 4:
			v = *(const Uint32 *)p;
			break;
		default:
			break;
	}
	if (SDL_MUSTLOCK(s)) {
		SDL_UnlockSurface(s);
	}
	return v;
}

Uint32 GfxTest_GetRGB(SDL_Surface *s, int x, int y)
{
	Uint8 r, g, b;
	SDL_GetRGB(GfxTest_GetPixel(s, x, y), s->format, &r, &g, &b);
	return ((Uint32)r << 16) | ((Uint32)g << 8) | (Uint32)b;
}

int GfxTest_CountPixelsNot(SDL_Surface *s, Uint32 rgb)
{
	int x, y, count = 0;
	for (y = 0; y < s->h; y++) {
		for (x = 0; x < s->w; x++) {
			if (GfxTest_GetRGB(s, x, y) != rgb) {
				count++;
			}
		}
	}
	return count;
}

/* Converts to 24-bit RGB with the same blit SDL_SaveBMP uses, so canvases of any depth compare
   exactly with the stored BMPs. */
static SDL_Surface *to_rgb24(SDL_Surface *src)
{
	SDL_Surface *dst;
	Uint32 flags = src->flags & (SDL_SRCALPHA | SDL_SRCCOLORKEY);
	Uint8 alpha = src->format->alpha;
	Uint32 colorkey = src->format->colorkey;

	dst = SDL_CreateRGBSurface(SDL_SWSURFACE, src->w, src->h, 24, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
	if (dst == NULL) {
		return NULL;
	}
	if (flags & SDL_SRCALPHA) {
		SDL_SetAlpha(src, 0, alpha);
	}
	if (flags & SDL_SRCCOLORKEY) {
		SDL_SetColorKey(src, 0, colorkey);
	}
	SDL_BlitSurface(src, NULL, dst, NULL);
	if (flags & SDL_SRCALPHA) {
		SDL_SetAlpha(src, SDL_SRCALPHA, alpha);
	}
	if (flags & SDL_SRCCOLORKEY) {
		SDL_SetColorKey(src, SDL_SRCCOLORKEY, colorkey);
	}
	return dst;
}

int GfxTest_CompareSurfaces(SDL_Surface *a, SDL_Surface *b)
{
	SDL_Surface *ca, *cb;
	int x, y, diff = 0;

	if (a == NULL || b == NULL || a->w != b->w || a->h != b->h) {
		return -1;
	}
	ca = to_rgb24(a);
	cb = to_rgb24(b);
	if (ca == NULL || cb == NULL) {
		SDL_FreeSurface(ca);
		SDL_FreeSurface(cb);
		return -1;
	}
	for (y = 0; y < ca->h; y++) {
		const Uint8 *ra = (const Uint8 *)ca->pixels + y * ca->pitch;
		const Uint8 *rb = (const Uint8 *)cb->pixels + y * cb->pitch;
		for (x = 0; x < ca->w; x++) {
			if (memcmp(ra + 3 * x, rb + 3 * x, 3) != 0) {
				diff++;
			}
		}
	}
	SDL_FreeSurface(ca);
	SDL_FreeSurface(cb);
	return diff;
}

const char *GfxTest_Path(char *buf, size_t size, const char *dir, const char *file)
{
	snprintf(buf, size, "%s/%s", dir, file);
	buf[size - 1] = '\0';
	return buf;
}

SDL_Surface *GfxTest_LoadData(const char *file)
{
	char path[1024];
	SDL_Surface *s = SDL_LoadBMP(GfxTest_Path(path, sizeof(path), gfxtest_options.data_dir, file));
	GfxTest_AssertCheck(s != NULL, "Load %s: %s", path, s ? "ok" : SDL_GetError());
	return s;
}

void *GfxTest_ReadFile(const char *dir, const char *file, size_t *size)
{
	char path[1024];
	FILE *f;
	long n;
	void *data = NULL;

	*size = 0;
	f = fopen(GfxTest_Path(path, sizeof(path), dir, file), "rb");
	if (f == NULL) {
		GfxTest_AssertCheck(0, "Open %s", path);
		return NULL;
	}
	if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0) {
		data = malloc((size_t)n);
		if (data && fread(data, 1, (size_t)n, f) == (size_t)n) {
			*size = (size_t)n;
		} else {
			free(data);
			data = NULL;
		}
	}
	fclose(f);
	GfxTest_AssertCheck(data != NULL, "Read %s (%u bytes)", path, (unsigned int)*size);
	return data;
}

int GfxTest_CompareGolden(SDL_Surface *canvas, const char *name)
{
	char file[256], path[1024];
	SDL_Surface *golden;
	int diff;

	snprintf(file, sizeof(file), "%s.bmp", name);
	file[sizeof(file) - 1] = '\0';
	GfxTest_Path(path, sizeof(path), gfxtest_options.golden_dir, file);

	if (gfxtest_options.generate) {
		int result = SDL_SaveBMP(canvas, path);
		GfxTest_AssertCheck(result == 0, "Write golden image %s", path);
		return result;
	}

	golden = SDL_LoadBMP(path);
	if (!GfxTest_AssertCheck(golden != NULL, "Load golden image %s", path)) {
		return -1;
	}
	diff = GfxTest_CompareSurfaces(canvas, golden);
	SDL_FreeSurface(golden);
	GfxTest_AssertCheck(diff == 0, "Canvas matches golden image %s (%d differing pixels)", file, diff);
	if (diff != 0) {
		char out[1024];
		GfxTest_Path(out, sizeof(out), gfxtest_options.output_dir, file);
		if (SDL_SaveBMP(canvas, out) == 0) {
			GfxTest_Log("Actual image written to %s", out);
		}
	}
	return diff;
}
