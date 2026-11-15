/*
 * Unit tests for SDL_imageFilter: every byte-wise filter is checked against the formula documented
 * in SDL_imageFilter.h, for all lengths 0..67 and unaligned buffer offsets, including a canary
 * check that no byte beyond 'length' is written.
 *
 * The suite runs on the portable C path (SDL_imageFilterMMXoff). Functions without an unambiguous
 * documented formula are covered by characterization checksums (current behavior). The
 * convolution/Sobel filters have no C implementation; their documented behavior is captured by
 * disabled tests (IMGF-001).
 */
#include <stdio.h>
#include <string.h>

#include "gfxtest.h"

#include "SDL_imageFilter.h"

#define MAXLEN       67
#define PAD          8
#define CANARY       0xA5
#define ARRAYSIZE(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef int (*Filter2)(unsigned char *, unsigned char *, unsigned char *, unsigned int);
typedef unsigned char (*Ref2)(unsigned char, unsigned char);

static unsigned char sat(int v)
{
	return (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

static unsigned char ref_add(unsigned char a, unsigned char b)
{ return sat(a + b); }
static unsigned char ref_mean(unsigned char a, unsigned char b)
{ return (unsigned char)(a / 2 + b / 2); }
static unsigned char ref_sub(unsigned char a, unsigned char b)
{ return sat(a - b); }
static unsigned char ref_absdiff(unsigned char a, unsigned char b)
{ return (unsigned char)(a > b ? a - b : b - a); }
static unsigned char ref_mult(unsigned char a, unsigned char b)
{ return sat(a * b); }
static unsigned char ref_multnor(unsigned char a, unsigned char b)
{ return (unsigned char)(a * b); }
static unsigned char ref_multdiv2(unsigned char a, unsigned char b)
{ return sat((a / 2) * b); }
static unsigned char ref_multdiv4(unsigned char a, unsigned char b)
{ return sat((a / 2) * (b / 2)); }
static unsigned char ref_and(unsigned char a, unsigned char b)
{ return (unsigned char)(a & b); }
static unsigned char ref_or(unsigned char a, unsigned char b)
{ return (unsigned char)(a | b); }
static unsigned char ref_div(unsigned char a, unsigned char b)
{ return (unsigned char)(b == 0 ? 255 : a / b); }

static void fill_random(unsigned char *buf, int n)
{
	int i;
	for (i = 0; i < n; i++) {
		buf[i] = GfxTest_RandomUint8();
	}
	/* Make sure the extreme values are always present. */
	if (n > 2) {
		buf[0] = 0;
		buf[1] = 255;
	}
}

static void setup(void *arg)
{
	(void)arg;
	SDL_imageFilterMMXoff();
}

static void teardown(void *arg)
{
	(void)arg;
	SDL_imageFilterMMXon();
}

static int check_binary(const char *name, Filter2 f, Ref2 ref)
{
	unsigned char s1[MAXLEN + PAD], s2[MAXLEN + PAD], d[MAXLEN + 2 * PAD];
	unsigned int len, off, i;
	int errors = 0;

	for (len = 0; len <= MAXLEN; len++) {
		for (off = 0; off < 4; off++) {
			unsigned char *dst = d + PAD + off;
			fill_random(s1 + off, (int)len);
			fill_random(s2 + off, (int)len);
			memset(d, CANARY, sizeof(d));
			if (f(s1 + off, s2 + off, dst, len) != 0) {
				errors++;
				continue;
			}
			for (i = 0; i < len; i++) {
				if (dst[i] != ref(s1[off + i], s2[off + i])) {
					if (errors == 0) {
						GfxTest_Log("%s: first mismatch len=%u off=%u i=%u: f(%u,%u)=%u expected %u", name, len, off, i,
							s1[off + i], s2[off + i], dst[i], ref(s1[off + i], s2[off + i]));
					}
					errors++;
					break;
				}
			}
			if (dst[-1] != CANARY || dst[len] != CANARY) {
				if (errors == 0) {
					GfxTest_Log("%s: canary overwritten len=%u off=%u", name, len, off);
				}
				errors++;
			}
		}
	}
	GfxTest_AssertCheck(errors == 0, "%s matches the documented formula for lengths 0..%d (errors: %d)", name, MAXLEN, errors);
	return errors;
}

#define BINARY_TEST(fn, ref)                         \
	static int test_##fn(void *arg)                  \
	{                                                \
		(void)arg;                                   \
		check_binary(#fn, SDL_imageFilter##fn, ref); \
		return TEST_COMPLETED;                       \
	}                                                \
	static const GfxTestCase test_##fn##_ref = {test_##fn, "imageFilter" #fn, "SDL_imageFilter" #fn, TEST_ENABLED};

BINARY_TEST(Add, ref_add)
BINARY_TEST(Mean, ref_mean)
BINARY_TEST(Sub, ref_sub)
BINARY_TEST(AbsDiff, ref_absdiff)
BINARY_TEST(Mult, ref_mult)
BINARY_TEST(MultNor, ref_multnor)
BINARY_TEST(MultDivby2, ref_multdiv2)
BINARY_TEST(MultDivby4, ref_multdiv4)
BINARY_TEST(BitAnd, ref_and)
BINARY_TEST(BitOr, ref_or)
BINARY_TEST(Div, ref_div)

/* Unary filters with byte parameters: op selects the documented formula. */
enum UnaryOp {
	U_NEG,
	U_ADDBYTE,
	U_ADDBYTETOHALF,
	U_SUBBYTE,
	U_SHR,
	U_MULTBYBYTE,
	U_SHRMULT,
	U_SHLBYTE,
	U_SHL,
	U_BINARIZE,
	U_CLIP,
	U_ADDUINT,
	U_SUBUINT,
	U_SHRUINT,
	U_SHLUINT
};

static unsigned char ref_unary(int op, unsigned char s, unsigned char p1, unsigned char p2)
{
	switch (op) {
		case U_NEG:
			return (unsigned char)~s;
		case U_ADDBYTE:
			return sat(s + p1);
		case U_ADDBYTETOHALF:
			return sat(s / 2 + p1);
		case U_SUBBYTE:
			return sat(s - p1);
		case U_SHR:
			return (unsigned char)(s >> p1);
		case U_MULTBYBYTE:
			return sat(s * p1);
		case U_SHRMULT:
			return sat((s >> p1) * p2);
		case U_SHLBYTE:
			return (unsigned char)(s << p1);
		case U_SHL:
			return sat(s << p1);
		case U_BINARIZE:
			return (unsigned char)(s >= p1 ? 255 : 0);
		case U_CLIP:
			return (unsigned char)(s < p1 ? p1 : (s > p2 ? p2 : s));
		/* The ...Uint variants are only checked with parameters for which they reduce to identity. */
		case U_ADDUINT:
		case U_SUBUINT:
		case U_SHRUINT:
		case U_SHLUINT:
			return s;
		default:
			return 0;
	}
}

static int call_unary(int op, unsigned char *s, unsigned char *d, unsigned int len, unsigned char p1, unsigned char p2)
{
	switch (op) {
		case U_NEG:
			return SDL_imageFilterBitNegation(s, d, len);
		case U_ADDBYTE:
			return SDL_imageFilterAddByte(s, d, len, p1);
		case U_ADDBYTETOHALF:
			return SDL_imageFilterAddByteToHalf(s, d, len, p1);
		case U_SUBBYTE:
			return SDL_imageFilterSubByte(s, d, len, p1);
		case U_SHR:
			return SDL_imageFilterShiftRight(s, d, len, p1);
		case U_MULTBYBYTE:
			return SDL_imageFilterMultByByte(s, d, len, p1);
		case U_SHRMULT:
			return SDL_imageFilterShiftRightAndMultByByte(s, d, len, p1, p2);
		case U_SHLBYTE:
			return SDL_imageFilterShiftLeftByte(s, d, len, p1);
		case U_SHL:
			return SDL_imageFilterShiftLeft(s, d, len, p1);
		case U_BINARIZE:
			return SDL_imageFilterBinarizeUsingThreshold(s, d, len, p1);
		case U_CLIP:
			return SDL_imageFilterClipToRange(s, d, len, p1, p2);
		case U_ADDUINT:
			return SDL_imageFilterAddUint(s, d, len, p1);
		case U_SUBUINT:
			return SDL_imageFilterSubUint(s, d, len, p1);
		case U_SHRUINT:
			return SDL_imageFilterShiftRightUint(s, d, len, p1);
		case U_SHLUINT:
			return SDL_imageFilterShiftLeftUint(s, d, len, p1);
		default:
			return -1;
	}
}

static int check_unary(const char *name, int op, const unsigned char (*params)[2], int nparams)
{
	unsigned char s[MAXLEN + PAD], copy[MAXLEN + PAD], d[MAXLEN + 2 * PAD];
	unsigned int len, off, i;
	int p, errors = 0;

	for (p = 0; p < nparams; p++) {
		for (len = 0; len <= MAXLEN; len++) {
			unsigned char *dst;
			off = len % 4;
			dst = d + PAD + off;
			fill_random(s + off, (int)len);
			memcpy(copy, s, sizeof(s));
			memset(d, CANARY, sizeof(d));
			if (call_unary(op, s + off, dst, len, params[p][0], params[p][1]) != 0) {
				errors++;
				continue;
			}
			for (i = 0; i < len; i++) {
				if (dst[i] != ref_unary(op, copy[off + i], params[p][0], params[p][1])) {
					if (errors == 0) {
						GfxTest_Log("%s(%u,%u): first mismatch len=%u i=%u: f(%u)=%u expected %u", name, params[p][0], params[p][1],
							len, i, copy[off + i], dst[i], ref_unary(op, copy[off + i], params[p][0], params[p][1]));
					}
					errors++;
					break;
				}
			}
			if (dst[-1] != CANARY || dst[len] != CANARY) {
				errors++;
			}
			if (memcmp(copy, s, sizeof(s)) != 0) {
				if (errors == 0) {
					GfxTest_Log("%s(%u,%u): source modified len=%u", name, params[p][0], params[p][1], len);
				}
				errors++;
			}
		}
	}
	GfxTest_AssertCheck(errors == 0, "%s matches the documented formula and keeps the source (errors: %d)", name, errors);
	return errors;
}

/* Parameter sets. The enabled tests avoid the parameters that hit the special-case shortcuts
   (IMGF-006); those are covered by the disabled imageFilterSpecialCases test. */
static const unsigned char p_none[][2] = {{0, 0}};
static const unsigned char p_byte[][2] = {{0, 0}, {1, 0}, {7, 0}, {100, 0}, {255, 0}};
static const unsigned char p_byte_nonzero[][2] = {{1, 0}, {7, 0}, {100, 0}, {255, 0}};
static const unsigned char p_mult[][2] = {{0, 0}, {2, 0}, {7, 0}, {100, 0}, {255, 0}};
static const unsigned char p_shift[][2] = {{1, 0}, {3, 0}, {7, 0}};
static const unsigned char p_shrmult[][2] = {{0, 3}, {1, 1}, {1, 2}, {4, 17}, {7, 255}};
static const unsigned char p_clip[][2] = {{0, 255}, {10, 200}, {100, 100}, {0, 0}, {1, 25}};

#define UNARY_TEST(fn, op, params)                       \
	static int test_##fn(void *arg)                      \
	{                                                    \
		(void)arg;                                       \
		check_unary(#fn, op, params, ARRAYSIZE(params)); \
		return TEST_COMPLETED;                           \
	}                                                    \
	static const GfxTestCase test_##fn##_ref = {test_##fn, "imageFilter" #fn, "SDL_imageFilter" #fn, TEST_ENABLED};

UNARY_TEST(BitNegation, U_NEG, p_none)
UNARY_TEST(AddByte, U_ADDBYTE, p_byte_nonzero)
UNARY_TEST(AddByteToHalf, U_ADDBYTETOHALF, p_byte)
UNARY_TEST(SubByte, U_SUBBYTE, p_byte_nonzero)
UNARY_TEST(ShiftRight, U_SHR, p_shift)
UNARY_TEST(MultByByte, U_MULTBYBYTE, p_mult)
UNARY_TEST(ShiftRightAndMultByByte, U_SHRMULT, p_shrmult)
UNARY_TEST(ShiftLeftByte, U_SHLBYTE, p_shift)
UNARY_TEST(ShiftLeft, U_SHL, p_shift)
UNARY_TEST(BinarizeUsingThreshold, U_BINARIZE, p_byte)
UNARY_TEST(ClipToRange, U_CLIP, p_clip)

/* The documented formulas also hold for the parameters that reduce a filter to a copy
   (C=0, N=0, C=1): the shortcuts call memcpy(Src1, Dest, length) with swapped arguments, which
   overwrites the source and leaves the destination unwritten (IMGF-006). */
static int test_special_cases(void *arg)
{
	static const unsigned char p0[][2] = {{0, 0}};
	static const unsigned char p1[][2] = {{1, 0}};
	static const unsigned char p01[][2] = {{0, 1}};
	(void)arg;
	check_unary("AddByte(C=0)", U_ADDBYTE, p0, 1);
	check_unary("SubByte(C=0)", U_SUBBYTE, p0, 1);
	check_unary("ShiftRight(N=0)", U_SHR, p0, 1);
	check_unary("MultByByte(C=1)", U_MULTBYBYTE, p1, 1);
	check_unary("ShiftRightAndMultByByte(N=0,C=1)", U_SHRMULT, p01, 1);
	check_unary("ShiftLeftByte(N=0)", U_SHLBYTE, p0, 1);
	check_unary("ShiftLeft(N=0)", U_SHL, p0, 1);
	check_unary("AddUint(C=0)", U_ADDUINT, p0, 1);
	check_unary("SubUint(C=0)", U_SUBUINT, p0, 1);
	check_unary("ShiftRightUint(N=0)", U_SHRUINT, p0, 1);
	check_unary("ShiftLeftUint(N=0)", U_SHLUINT, p0, 1);
	return TEST_COMPLETED;
}

/* ClipToRange(Tmin=0, Tmax=25) must clamp to [0,25]; the "Tmin==0 && Tmax==255" shortcut tests
   Tmax==25 instead (IMGF-005) and then runs into the swapped memcpy of IMGF-006. */
static int test_clip_to_range_0_25(void *arg)
{
	static const unsigned char p[][2] = {{0, 25}};
	(void)arg;
	check_unary("ClipToRange(0,25)", U_CLIP, p, 1);
	return TEST_COMPLETED;
}

/* Parameter validation: NULL buffers return -1, length 0 returns 0 without writing. */
static int test_parameters(void *arg)
{
	unsigned char a[16], b[16], d[16];
	(void)arg;
	memset(a, 1, sizeof(a));
	memset(b, 2, sizeof(b));
	memset(d, CANARY, sizeof(d));
	GfxTest_AssertCheck(SDL_imageFilterAdd(NULL, b, d, 16) == -1, "Add(Src1=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterAdd(a, NULL, d, 16) == -1, "Add(Src2=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterAdd(a, b, NULL, 16) == -1, "Add(Dest=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterAddByte(NULL, d, 16, 1) == -1, "AddByte(Src1=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterBitNegation(a, NULL, 16) == -1, "BitNegation(Dest=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterNormalizeLinear(a, NULL, 16, 0, 255, 0, 255) == -1, "NormalizeLinear(Dest=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterAdd(a, b, d, 0) == 0, "Add(length=0) returns 0");
	GfxTest_AssertCheck(d[0] == CANARY, "length=0 did not write");
	GfxTest_AssertCheck(SDL_imageFilterShiftRight(a, d, 16, 9) == -1, "ShiftRight(N=9) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterShiftLeft(a, d, 16, 9) == -1, "ShiftLeft(N=9) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterShiftRightAndMultByByte(a, d, 16, 9, 2) == -1, "ShiftRightAndMultByByte(N=9) returns -1");
	return TEST_COMPLETED;
}

/* Characterization of functions without an unambiguous documented formula. */
#define NCRC 6
static int test_characterization(void *arg)
{
	unsigned char s[64], d[64];
	unsigned int i;
	Uint32 crc[NCRC];
	unsigned int expected[NCRC] = {0};
	char path[1024];
	FILE *f;
	(void)arg;
	for (i = 0; i < sizeof(s); i++) {
		s[i] = (unsigned char)(i * 37 + 11);
	}
	memset(d, 0, sizeof(d));
	SDL_imageFilterAddUint(s, d, 61, 0x01020304);
	crc[0] = GfxTest_Crc32(d, 64);
	memset(d, 0, sizeof(d));
	SDL_imageFilterSubUint(s, d, 61, 0x01020304);
	crc[1] = GfxTest_Crc32(d, 64);
	memset(d, 0, sizeof(d));
	SDL_imageFilterShiftRightUint(s, d, 61, 3);
	crc[2] = GfxTest_Crc32(d, 64);
	memset(d, 0, sizeof(d));
	SDL_imageFilterShiftLeftUint(s, d, 61, 3);
	crc[3] = GfxTest_Crc32(d, 64);
	memset(d, 0, sizeof(d));
	SDL_imageFilterNormalizeLinear(s, d, 61, 0, 255, 0, 255);
	crc[4] = GfxTest_Crc32(d, 64);
	memset(d, 0, sizeof(d));
	SDL_imageFilterNormalizeLinear(s, d, 61, 50, 150, 0, 255);
	crc[5] = GfxTest_Crc32(d, 64);

	GfxTest_Path(path, sizeof(path), gfxtest_options.golden_dir, "imagefilter_crc.txt");
	if (gfxtest_options.generate) {
		f = fopen(path, "wb");
		GfxTest_AssertCheck(f != NULL, "Write %s", path);
		if (f) {
			fprintf(f, "%08x %08x %08x %08x %08x %08x\n", (unsigned int)crc[0], (unsigned int)crc[1], (unsigned int)crc[2],
				(unsigned int)crc[3], (unsigned int)crc[4], (unsigned int)crc[5]);
			fclose(f);
		}
		return TEST_COMPLETED;
	}

	f = fopen(path, "rb");
	if (!GfxTest_AssertCheck(f != NULL, "Read %s", path)) {
		return TEST_ABORTED;
	}
	GfxTest_AssertCheck(fscanf(f, "%x %x %x %x %x %x", &expected[0], &expected[1], &expected[2], &expected[3], &expected[4],
							&expected[5]) == NCRC,
		"Parse %s", path);
	fclose(f);
	for (i = 0; i < NCRC; i++) {
		GfxTest_AssertCheck(crc[i] == expected[i], "Characterization checksum %u: 0x%08x (expected 0x%08x)", i,
			(unsigned int)crc[i], expected[i]);
	}
	return TEST_COMPLETED;
}

/* The default (MMX-detecting) path must produce the same result as the C path (finding IMGF-002). */
static int test_default_path_matches_c(void *arg)
{
	unsigned char s1[64], s2[64], dc[64], dd[64];
	(void)arg;
	fill_random(s1, 64);
	fill_random(s2, 64);
	SDL_imageFilterMMXoff();
	SDL_imageFilterAdd(s1, s2, dc, 64);
	SDL_imageFilterMMXon();
	SDL_imageFilterAdd(s1, s2, dd, 64);
	GfxTest_AssertCheck(memcmp(dc, dd, 64) == 0, "Default path matches the C path");
	return TEST_COMPLETED;
}

/* --- Convolution and Sobel filters (MMX only, no C routine) ---------------------------------- */

#define CROWS 12
#define CCOLS 16

static const struct {
	const char *name;
	int size;
} conv_filters[] = {{"3x3", 3}, {"5x5", 5}, {"7x7", 7}, {"9x9", 9}};

/* Dispatch by index (a table of dllimport function addresses is not a constant initializer). */
static int conv_divide(int f, unsigned char *src, unsigned char *dst, int rows, int cols, signed short *kernel, unsigned char divisor)
{
	switch (f) {
		case 0:
			return SDL_imageFilterConvolveKernel3x3Divide(src, dst, rows, cols, kernel, divisor);
		case 1:
			return SDL_imageFilterConvolveKernel5x5Divide(src, dst, rows, cols, kernel, divisor);
		case 2:
			return SDL_imageFilterConvolveKernel7x7Divide(src, dst, rows, cols, kernel, divisor);
		default:
			return SDL_imageFilterConvolveKernel9x9Divide(src, dst, rows, cols, kernel, divisor);
	}
}

static int conv_shift(int f, unsigned char *src, unsigned char *dst, int rows, int cols, signed short *kernel, unsigned char shift)
{
	switch (f) {
		case 0:
			return SDL_imageFilterConvolveKernel3x3ShiftRight(src, dst, rows, cols, kernel, shift);
		case 1:
			return SDL_imageFilterConvolveKernel5x5ShiftRight(src, dst, rows, cols, kernel, shift);
		case 2:
			return SDL_imageFilterConvolveKernel7x7ShiftRight(src, dst, rows, cols, kernel, shift);
		default:
			return SDL_imageFilterConvolveKernel9x9ShiftRight(src, dst, rows, cols, kernel, shift);
	}
}

/* Counts interior pixels (at least 'border' away from the edges) where dst != expected(src). */
static int conv_errors(const unsigned char *src, const unsigned char *dst, int border, int shift_left)
{
	int x, y, errors = 0;
	for (y = border; y < CROWS - border; y++) {
		for (x = border; x < CCOLS - border; x++) {
			int e = src[y * CCOLS + x] << shift_left;
			if (dst[y * CCOLS + x] != (e > 255 ? 255 : e)) {
				errors++;
			}
		}
	}
	return errors;
}

/* Documented behavior: an identity kernel (center 1, divisor 1 / shift 0) reproduces the interior
   of the source and a kernel with center 2 doubles it (saturated). The filters only have an
   i386 MMX implementation (IMGF-001): on x64 they return 0 without writing when MMX is detected
   and -1 otherwise (classic SDL 1.2 built with MSVC x64 reports no MMX). */
static int test_convolve(void *arg)
{
	unsigned char src[CROWS * CCOLS], dst[CROWS * CCOLS];
	signed short kernel[81];
	int i, f, r, errors;
	(void)arg;
	SDL_imageFilterMMXon();
	fill_random(src, CROWS * CCOLS);
	for (f = 0; f < ARRAYSIZE(conv_filters); f++) {
		int n = conv_filters[f].size;
		int half = n / 2;
		for (i = 0; i < 2; i++) {
			memset(kernel, 0, sizeof(kernel));
			kernel[half * n + half] = (signed short)(i + 1);
			memset(dst, CANARY, sizeof(dst));
			r = conv_divide(f, src, dst, CROWS, CCOLS, kernel, 1);
			errors = conv_errors(src, dst, half, i);
			GfxTest_AssertCheck(r == 0 && errors == 0, "ConvolveKernel%sDivide with center %d: result %d, %d wrong interior pixels",
				conv_filters[f].name, i + 1, r, errors);
			memset(dst, CANARY, sizeof(dst));
			r = conv_shift(f, src, dst, CROWS, CCOLS, kernel, 0);
			errors = conv_errors(src, dst, half, i);
			GfxTest_AssertCheck(r == 0 && errors == 0, "ConvolveKernel%sShiftRight with center %d: result %d, %d wrong interior pixels",
				conv_filters[f].name, i + 1, r, errors);
		}
	}
	return TEST_COMPLETED;
}

/* SobelX of a constant image is 0 in the interior; of a horizontal ramp it is constant and > 0. */
static int test_sobel(void *arg)
{
	unsigned char src[CROWS * CCOLS], dst[CROWS * CCOLS];
	int x, y, r, errors;
	(void)arg;
	SDL_imageFilterMMXon();
	memset(src, 77, sizeof(src));
	memset(dst, CANARY, sizeof(dst));
	r = SDL_imageFilterSobelX(src, dst, CROWS, CCOLS);
	errors = 0;
	for (y = 1; y < CROWS - 1; y++) {
		for (x = 1; x < CCOLS - 1; x++) {
			errors += dst[y * CCOLS + x] != 0;
		}
	}
	GfxTest_AssertCheck(r == 0 && errors == 0, "SobelX of a constant image is 0 (result %d, %d wrong interior pixels)", r, errors);

	for (y = 0; y < CROWS; y++) {
		for (x = 0; x < CCOLS; x++) {
			src[y * CCOLS + x] = (unsigned char)(x * 4);
		}
	}
	memset(dst, CANARY, sizeof(dst));
	r = SDL_imageFilterSobelXShiftRight(src, dst, CROWS, CCOLS, 0);
	errors = 0;
	for (y = 1; y < CROWS - 1; y++) {
		for (x = 1; x < CCOLS - 1; x++) {
			errors += dst[y * CCOLS + x] == 0 || dst[y * CCOLS + x] == CANARY || dst[y * CCOLS + x] != dst[CCOLS + 1];
		}
	}
	GfxTest_AssertCheck(r == 0 && errors == 0, "SobelXShiftRight of a ramp is a positive constant (result %d, %d wrong interior pixels)", r, errors);
	return TEST_COMPLETED;
}

/* Current contract of the convolution/Sobel filters: invalid parameters return -1 and the C path
   (no MMX) reports -1 because there is no C implementation. */
static int test_convolve_parameters(void *arg)
{
	unsigned char src[CROWS * CCOLS], dst[CROWS * CCOLS];
	signed short kernel[81];
	int f;
	(void)arg;
	memset(src, 1, sizeof(src));
	memset(kernel, 0, sizeof(kernel));
	for (f = 0; f < ARRAYSIZE(conv_filters); f++) {
		int n = conv_filters[f].size;
		GfxTest_AssertCheck(conv_divide(f, NULL, dst, CROWS, CCOLS, kernel, 1) == -1, "ConvolveKernel%sDivide(Src=NULL) returns -1", conv_filters[f].name);
		GfxTest_AssertCheck(conv_divide(f, src, NULL, CROWS, CCOLS, kernel, 1) == -1, "ConvolveKernel%sDivide(Dest=NULL) returns -1", conv_filters[f].name);
		GfxTest_AssertCheck(conv_divide(f, src, dst, CROWS, CCOLS, NULL, 1) == -1, "ConvolveKernel%sDivide(Kernel=NULL) returns -1", conv_filters[f].name);
		GfxTest_AssertCheck(conv_divide(f, src, dst, n - 1, CCOLS, kernel, 1) == -1, "ConvolveKernel%sDivide(rows=%d) returns -1", conv_filters[f].name, n - 1);
		GfxTest_AssertCheck(conv_divide(f, src, dst, CROWS, n - 1, kernel, 1) == -1, "ConvolveKernel%sDivide(columns=%d) returns -1", conv_filters[f].name, n - 1);
		GfxTest_AssertCheck(conv_divide(f, src, dst, CROWS, CCOLS, kernel, 0) == -1, "ConvolveKernel%sDivide(Divisor=0) returns -1", conv_filters[f].name);
		GfxTest_AssertCheck(conv_shift(f, NULL, dst, CROWS, CCOLS, kernel, 0) == -1, "ConvolveKernel%sShiftRight(Src=NULL) returns -1", conv_filters[f].name);
		GfxTest_AssertCheck(conv_shift(f, src, dst, CROWS, CCOLS, NULL, 0) == -1, "ConvolveKernel%sShiftRight(Kernel=NULL) returns -1", conv_filters[f].name);
		GfxTest_AssertCheck(conv_shift(f, src, dst, n - 1, CCOLS, kernel, 0) == -1, "ConvolveKernel%sShiftRight(rows=%d) returns -1", conv_filters[f].name, n - 1);
		GfxTest_AssertCheck(conv_divide(f, src, dst, CROWS, CCOLS, kernel, 1) == -1, "ConvolveKernel%sDivide without MMX returns -1 (no C routine)", conv_filters[f].name);
		GfxTest_AssertCheck(conv_shift(f, src, dst, CROWS, CCOLS, kernel, 0) == -1, "ConvolveKernel%sShiftRight without MMX returns -1 (no C routine)", conv_filters[f].name);
	}
	GfxTest_AssertCheck(SDL_imageFilterSobelX(NULL, dst, CROWS, CCOLS) == -1, "SobelX(Src=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelX(src, dst, 2, CCOLS) == -1, "SobelX(rows=2) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelX(src, dst, CROWS, 7) == -1, "SobelX(columns=7) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelXShiftRight(src, NULL, CROWS, CCOLS, 1) == -1, "SobelXShiftRight(Dest=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelX(src, dst, CROWS, CCOLS) == -1, "SobelX without MMX returns -1 (no C routine)");
	GfxTest_AssertCheck(SDL_imageFilterSobelXShiftRight(src, dst, CROWS, CCOLS, 1) == -1, "SobelXShiftRight without MMX returns -1 (no C routine)");
	return TEST_COMPLETED;
}

static const GfxTestCase test_special_cases_ref = {test_special_cases, "imageFilterSpecialCases", "Copy shortcuts C=0/N=0/C=1 write Dest (IMGF-006)", TEST_DISABLED};
static const GfxTestCase test_clip_0_25_ref = {test_clip_to_range_0_25, "imageFilterClipToRange0to25", "ClipToRange(0,25) (IMGF-005)", TEST_DISABLED};
static const GfxTestCase test_parameters_ref = {test_parameters, "imageFilterParameters", "Parameter validation", TEST_ENABLED};
static const GfxTestCase test_characterization_ref = {test_characterization, "imageFilterCharacterization", "Uint/Normalize characterization", TEST_ENABLED};
/* Disabled until IMGF-002 is fixed: without USE_MMX only the trailing length%8 bytes are processed
   when SDL_HasMMX() reports MMX (e.g. sdl12-compat, GCC builds of SDL 1.2). Classic SDL 1.2 built
   with MSVC x64 reports no MMX, where the test passes by accident. */
static const GfxTestCase test_default_path_ref = {test_default_path_matches_c, "imageFilterDefaultPath", "Default path == C path (IMGF-002)", TEST_DISABLED};
static const GfxTestCase test_convolve_ref = {test_convolve, "imageFilterConvolve", "Convolution filters compute the documented result (IMGF-001: no-op on x64)", TEST_DISABLED};
static const GfxTestCase test_sobel_ref = {test_sobel, "imageFilterSobel", "Sobel filters compute the documented result (IMGF-001: no-op on x64)", TEST_DISABLED};
static const GfxTestCase test_convolve_params_ref = {test_convolve_parameters, "imageFilterConvolveParameters", "Convolution/Sobel parameter validation", TEST_ENABLED};

static const GfxTestCase *imageFilterTests[] = {
	&test_Add_ref, &test_Mean_ref, &test_Sub_ref, &test_AbsDiff_ref, &test_Mult_ref, &test_MultNor_ref, &test_MultDivby2_ref,
	&test_MultDivby4_ref, &test_BitAnd_ref, &test_BitOr_ref, &test_Div_ref, &test_BitNegation_ref, &test_AddByte_ref,
	&test_AddByteToHalf_ref, &test_SubByte_ref, &test_ShiftRight_ref, &test_MultByByte_ref, &test_ShiftRightAndMultByByte_ref,
	&test_ShiftLeftByte_ref, &test_ShiftLeft_ref, &test_BinarizeUsingThreshold_ref, &test_ClipToRange_ref,
	&test_special_cases_ref, &test_clip_0_25_ref, &test_parameters_ref, &test_characterization_ref, &test_default_path_ref,
	&test_convolve_ref, &test_sobel_ref, &test_convolve_params_ref, NULL};

const GfxTestSuite imageFilterTestSuite = {"ImageFilter", setup, imageFilterTests, teardown};
