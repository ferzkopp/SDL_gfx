/*
 * Unit tests for SDL_imageFilter: every byte-wise filter is checked against the formula documented
 * in SDL_imageFilter.h, for all lengths 0..67 and unaligned buffer offsets, including a canary
 * check that no byte beyond 'length' is written.
 *
 * The ...Uint and NormalizeLinear functions are checked against their documented definitions in
 * SDL_imageFilter.c. The convolution/Sobel filters are checked against a straightforward reference
 * convolution (interior pixels only, borders untouched). All filters are also run in place
 * (Dest == Src). SDL_imageFilterMMXoff/on are kept for compatibility and have no effect.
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

/* Parameter sets. The parameters that reduce a filter to a copy (IMGF-006) are covered by
   imageFilterSpecialCases. */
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
   (C=0, N=0, C=1): Dest receives a copy of the source and the source is not modified (IMGF-006:
   the 2.0.27 shortcuts called memcpy(Src1, Dest, length) with swapped arguments). */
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

/* ClipToRange(Tmin=0, Tmax=25) must clamp to [0,25] (IMGF-005: the 2.0.27 "Tmin==0 && Tmax==255"
   shortcut tested Tmax==25 instead and then ran into the swapped memcpy of IMGF-006). */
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

/* Byte-wise constant from a 32-bit value: byte i uses byte (i % 4) of C, least significant first. */
static unsigned char uint_byte(unsigned int c, unsigned int i)
{
	return (unsigned char)((c >> (8 * (i & 3))) & 0xff);
}

/* Reference for the ...Uint shifts: native-endian 32-bit words, partial tail word zero padded. */
static void ref_shift_words(const unsigned char *s, unsigned char *d, unsigned int len, unsigned int n, int left)
{
	unsigned int i;
	for (i = 0; i < len; i += 4) {
		Uint32 w = 0;
		unsigned int bytes = (len - i < 4) ? (len - i) : 4;
		memcpy(&w, s + i, bytes);
		w = (n >= 32) ? 0 : (left ? (w << n) : (w >> n));
		memcpy(d + i, &w, bytes);
	}
}

/* AddUint/SubUint/ShiftRightUint/ShiftLeftUint process every byte including the length % 4 tail
   (IMGF-003: the 2.0.27 ...Uint shifts skipped the last full word and the tail bytes). */
static int test_uint_functions(void *arg)
{
	unsigned char s[MAXLEN + PAD], d[MAXLEN + 2 * PAD], r[MAXLEN + PAD];
	static const unsigned int consts[] = {0, 0x01020304u, 0xFF00FF80u, 0xFFFFFFFFu};
	static const unsigned char shifts[] = {0, 1, 7, 8, 13, 31, 32};
	unsigned int len, off, i, k;
	int errors = 0;
	(void)arg;
	for (len = 0; len <= MAXLEN; len++) {
		off = len % 4;
		fill_random(s + off, (int)len);
		for (k = 0; k < (unsigned int)ARRAYSIZE(consts); k++) {
			unsigned char *dst = d + PAD + off;
			memset(d, CANARY, sizeof(d));
			errors += SDL_imageFilterAddUint(s + off, dst, len, consts[k]) != 0;
			for (i = 0; i < len; i++) {
				errors += dst[i] != sat(s[off + i] + uint_byte(consts[k], i));
			}
			errors += dst[-1] != CANARY || dst[len] != CANARY;
			memset(d, CANARY, sizeof(d));
			errors += SDL_imageFilterSubUint(s + off, dst, len, consts[k]) != 0;
			for (i = 0; i < len; i++) {
				errors += dst[i] != sat(s[off + i] - uint_byte(consts[k], i));
			}
			errors += dst[-1] != CANARY || dst[len] != CANARY;
		}
		for (k = 0; k < (unsigned int)ARRAYSIZE(shifts); k++) {
			unsigned char *dst = d + PAD + off;
			int left;
			for (left = 0; left < 2; left++) {
				memset(d, CANARY, sizeof(d));
				if (left) {
					errors += SDL_imageFilterShiftLeftUint(s + off, dst, len, shifts[k]) != 0;
				} else {
					errors += SDL_imageFilterShiftRightUint(s + off, dst, len, shifts[k]) != 0;
				}
				ref_shift_words(s + off, r, len, shifts[k], left);
				errors += memcmp(dst, r, len) != 0;
				errors += dst[-1] != CANARY || dst[len] != CANARY;
			}
		}
	}
	GfxTest_AssertCheck(errors == 0, "AddUint/SubUint/ShiftRightUint/ShiftLeftUint match their definitions (errors: %d)", errors);
	GfxTest_AssertCheck(SDL_imageFilterShiftRightUint(s, d, 4, 33) == -1, "ShiftRightUint(N=33) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterShiftLeftUint(s, d, 4, 33) == -1, "ShiftLeftUint(N=33) returns -1");
	return TEST_COMPLETED;
}

/* NormalizeLinear uses the exact scale factor and rejects Cmax == Cmin (IMGF-004: 2.0.27 truncated
   the factor to an integer, did not saturate at 0 and returned 0 without writing for Cmax == Cmin). */
static int test_normalize_linear(void *arg)
{
	static const int params[][4] = {{0, 255, 0, 255}, {50, 150, 0, 255}, {0, 100, 255, 0}, {200, 100, 10, 20}, {-1000, 1000, 0, 255},
		{0, 1, 0, 2147483647}, {100, 200, -300, 100}};
	unsigned char s[256], d[256];
	unsigned int i, k;
	int errors = 0;
	(void)arg;
	for (i = 0; i < 256; i++) {
		s[i] = (unsigned char)i;
	}
	for (k = 0; k < (unsigned int)ARRAYSIZE(params); k++) {
		const int cmin = params[k][0], cmax = params[k][1], nmin = params[k][2], nmax = params[k][3];
		GfxTest_AssertCheck(SDL_imageFilterNormalizeLinear(s, d, 256, cmin, cmax, nmin, nmax) == 0, "NormalizeLinear(%d,%d,%d,%d) returns 0", cmin,
			cmax, nmin, nmax);
		for (i = 0; i < 256; i++) {
			Sint64 v = ((Sint64)nmax - nmin) * ((Sint64)i - cmin) / ((Sint64)cmax - cmin) + nmin;
			errors += d[i] != (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v));
		}
	}
	GfxTest_AssertCheck(errors == 0, "NormalizeLinear matches the exact formula (errors: %d)", errors);
	memset(d, CANARY, sizeof(d));
	GfxTest_AssertCheck(SDL_imageFilterNormalizeLinear(s, d, 256, 7, 7, 0, 255) == -1, "NormalizeLinear with Cmax == Cmin returns -1");
	GfxTest_AssertCheck(d[0] == CANARY && d[255] == CANARY, "NormalizeLinear with Cmax == Cmin does not write");
	/* 50..150 -> 0..255: 100 maps to 127 (the former integer factor 255/100 = 2 gave 100) */
	SDL_imageFilterNormalizeLinear(s, d, 256, 50, 150, 0, 255);
	GfxTest_AssertCheck(d[100] == 127, "NormalizeLinear(50,150,0,255) maps 100 to %u (expected 127)", d[100]);
	return TEST_COMPLETED;
}

#define NBINARY 11

/* Dispatch by index (a table of dllimport function addresses is not a constant initializer). */
static int call_binary(int f, unsigned char *s1, unsigned char *s2, unsigned char *d, unsigned int len)
{
	switch (f) {
		case 0:
			return SDL_imageFilterAdd(s1, s2, d, len);
		case 1:
			return SDL_imageFilterMean(s1, s2, d, len);
		case 2:
			return SDL_imageFilterSub(s1, s2, d, len);
		case 3:
			return SDL_imageFilterAbsDiff(s1, s2, d, len);
		case 4:
			return SDL_imageFilterMult(s1, s2, d, len);
		case 5:
			return SDL_imageFilterMultNor(s1, s2, d, len);
		case 6:
			return SDL_imageFilterMultDivby2(s1, s2, d, len);
		case 7:
			return SDL_imageFilterMultDivby4(s1, s2, d, len);
		case 8:
			return SDL_imageFilterBitAnd(s1, s2, d, len);
		case 9:
			return SDL_imageFilterBitOr(s1, s2, d, len);
		default:
			return SDL_imageFilterDiv(s1, s2, d, len);
	}
}

/* All byte filters work in place: Dest == Src1 (and Dest == Src2) gives the out-of-place result. */
static int test_in_place(void *arg)
{
	unsigned char s1[MAXLEN], s2[MAXLEN], ref[MAXLEN], buf[MAXLEN];
	int f, op, errors = 0;
	(void)arg;
	fill_random(s1, MAXLEN);
	fill_random(s2, MAXLEN);
	for (f = 0; f < NBINARY; f++) {
		call_binary(f, s1, s2, ref, MAXLEN);
		memcpy(buf, s1, MAXLEN);
		errors += call_binary(f, buf, s2, buf, MAXLEN) != 0 || memcmp(buf, ref, MAXLEN) != 0;
		memcpy(buf, s2, MAXLEN);
		errors += call_binary(f, s1, buf, buf, MAXLEN) != 0 || memcmp(buf, ref, MAXLEN) != 0;
	}
	for (op = U_NEG; op <= U_SHLUINT; op++) {
		unsigned char p1 = (unsigned char)((op == U_CLIP) ? 10 : 3), p2 = (unsigned char)((op == U_CLIP) ? 200 : 5);
		call_unary(op, s1, ref, MAXLEN, p1, p2);
		memcpy(buf, s1, MAXLEN);
		errors += call_unary(op, buf, buf, MAXLEN, p1, p2) != 0 || memcmp(buf, ref, MAXLEN) != 0;
	}
	SDL_imageFilterNormalizeLinear(s1, ref, MAXLEN, 20, 220, 0, 255);
	memcpy(buf, s1, MAXLEN);
	errors += SDL_imageFilterNormalizeLinear(buf, buf, MAXLEN, 20, 220, 0, 255) != 0 || memcmp(buf, ref, MAXLEN) != 0;
	GfxTest_AssertCheck(errors == 0, "Filters with Dest == Src match the out-of-place result (errors: %d)", errors);
	return TEST_COMPLETED;
}

/* The default (formerly MMX-detecting) path produces the same result as the C path (IMGF-002:
   without USE_MMX only the trailing length%8 bytes were processed when SDL_HasMMX() reported MMX). */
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

/* --- Convolution and Sobel filters ------------------------------------------------------------ */

#define CROWS 12
#define CCOLS 16
#define CSIZE (CROWS * CCOLS)

/* Kernels use the layout of the original MMX code: n rows of 'stride' coefficients (4 for 3x3, 8
   for 5x5 and 7x7, 12 for 9x9) of which the first n are used; the padding is ignored. */
static const struct {
	const char *name;
	int size;
	int stride;
} conv_filters[] = {{"3x3", 3, 4}, {"5x5", 5, 8}, {"7x7", 7, 8}, {"9x9", 9, 12}};

/* Image sizes: full test image, sizes that are no multiple of 8, and the minimum size (0 = n). */
static const int conv_sizes[][2] = {{CROWS, CCOLS}, {11, 13}, {0, 0}};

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

/* Reference convolution at (x, y): every pixel shifted right by 'shift', exact sum of the products,
   quotient truncated toward zero and saturated to 0..255. Matches the 16-bit MMX arithmetic as long
   as no partial sum leaves the range -32768..32767. */
static unsigned char ref_conv(const unsigned char *src, int cols, int x, int y, const signed short *kernel, int n, int stride, int divisor,
	int shift)
{
	int r, c, h = n / 2, sum = 0;
	for (r = 0; r < n; r++) {
		for (c = 0; c < n; c++) {
			sum += (src[(y - h + r) * cols + x - h + c] >> shift) * kernel[r * stride + c];
		}
	}
	return sat(sum / divisor);
}

/* Applies filter f (Divide if divisor > 0, ShiftRight otherwise) to a rows x cols image, out of
   place and in place. Checks the interior against ref_conv, that the n/2 border rows and columns
   are not written and that the source is not modified. Returns the number of errors. */
static int check_conv(int f, const unsigned char *src, int rows, int cols, signed short *kernel, int divisor, int shift)
{
	unsigned char in[CSIZE], dst[CSIZE + 1];
	int n = conv_filters[f].size, h = n / 2, x, y, r, errors = 0;
	memcpy(in, src, (size_t)(rows * cols));
	memset(dst, CANARY, sizeof(dst));
	if (divisor > 0) {
		r = conv_divide(f, in, dst, rows, cols, kernel, (unsigned char)divisor);
	} else {
		r = conv_shift(f, in, dst, rows, cols, kernel, (unsigned char)shift);
	}
	errors += r != 0;
	errors += memcmp(in, src, (size_t)(rows * cols)) != 0;
	errors += dst[rows * cols] != CANARY;
	for (y = 0; y < rows; y++) {
		for (x = 0; x < cols; x++) {
			int inside = y >= h && y < rows - h && x >= h && x < cols - h;
			if (inside) {
				errors += dst[y * cols + x] != ref_conv(src, cols, x, y, kernel, n, conv_filters[f].stride, divisor > 0 ? divisor : 1, divisor > 0 ? 0 : shift);
			} else {
				errors += dst[y * cols + x] != CANARY;
			}
		}
	}
	/* in place: interior as above, border keeps the source */
	if (divisor > 0) {
		r = conv_divide(f, in, in, rows, cols, kernel, (unsigned char)divisor);
	} else {
		r = conv_shift(f, in, in, rows, cols, kernel, (unsigned char)shift);
	}
	errors += r != 0;
	for (y = 0; y < rows; y++) {
		for (x = 0; x < cols; x++) {
			int inside = y >= h && y < rows - h && x >= h && x < cols - h;
			errors += in[y * cols + x] != (inside ? dst[y * cols + x] : src[y * cols + x]);
		}
	}
	return errors;
}

/* An identity kernel (center 1, divisor 1 / shift 0) reproduces the interior of the source and a
   kernel with center 2 doubles it (saturated); random kernels, divisors and shifts match the
   reference convolution (IMGF-001: 2.0.27 computed these filters only in 32-bit x86 MMX builds). */
static int test_convolve(void *arg)
{
	unsigned char src[CSIZE];
	signed short kernel[9 * 12];
	int i, k, f, s, errors;
	(void)arg;
	fill_random(src, CSIZE);
	for (f = 0; f < ARRAYSIZE(conv_filters); f++) {
		int n = conv_filters[f].size, half = n / 2, stride = conv_filters[f].stride;
		int kmax = 32767 / (n * n * 255);
		for (i = 0; i < 2; i++) {
			memset(kernel, 0, sizeof(kernel));
			kernel[half * stride + half] = (signed short)(i + 1);
			errors = check_conv(f, src, CROWS, CCOLS, kernel, 1, 0);
			GfxTest_AssertCheck(errors == 0, "ConvolveKernel%sDivide with center %d (errors: %d)", conv_filters[f].name, i + 1, errors);
			errors = check_conv(f, src, CROWS, CCOLS, kernel, 0, 0);
			GfxTest_AssertCheck(errors == 0, "ConvolveKernel%sShiftRight with center %d (errors: %d)", conv_filters[f].name, i + 1, errors);
		}
		errors = 0;
		for (k = 0; k < 10; k++) {
			/* coefficients small enough to stay within 16 bits; the padding gets random values too */
			for (i = 0; i < ARRAYSIZE(kernel); i++) {
				kernel[i] = (signed short)GfxTest_RandomIntRange(-kmax / 2, kmax);
			}
			for (s = 0; s < ARRAYSIZE(conv_sizes); s++) {
				int rows = conv_sizes[s][0] ? conv_sizes[s][0] : n;
				int cols = conv_sizes[s][1] ? conv_sizes[s][1] : n;
				errors += check_conv(f, src, rows, cols, kernel, GfxTest_RandomIntRange(1, 16), 0);
				errors += check_conv(f, src, rows, cols, kernel, 0, GfxTest_RandomIntRange(0, 7));
			}
		}
		GfxTest_AssertCheck(errors == 0, "ConvolveKernel%s Divide/ShiftRight match the reference for random kernels (errors: %d)",
			conv_filters[f].name, errors);
	}
	return TEST_COMPLETED;
}

/* The convolution sums use the 16-bit arithmetic of the original MMX code: products wrap modulo
   65536 and partial sums saturate at -32768/32767 before the division/saturation to 0..255. */
static int test_convolve_16bit(void *arg)
{
	unsigned char src[9], dst[9];
	signed short kernel[3 * 4];
	int i;
	(void)arg;
	memset(src, 255, sizeof(src));
	memset(kernel, 0, sizeof(kernel));
	for (i = 0; i < 3; i++) {
		kernel[i * 4 + 0] = kernel[i * 4 + 1] = kernel[i * 4 + 2] = 127;
	}
	dst[4] = 0;
	SDL_imageFilterConvolveKernel3x3Divide(src, dst, 3, 3, kernel, 255);
	GfxTest_AssertCheck(dst[4] == 128, "Saturated 16-bit sum: 32767 / 255 = %u (expected 128)", dst[4]);
	memset(kernel, 0, sizeof(kernel));
	kernel[1 * 4 + 1] = 200;
	dst[4] = 1;
	SDL_imageFilterConvolveKernel3x3ShiftRight(src, dst, 3, 3, kernel, 0);
	GfxTest_AssertCheck(dst[4] == 0, "Wrapped 16-bit product: 255 * 200 = -14536 -> %u (expected 0)", dst[4]);
	return TEST_COMPLETED;
}

/* Reference SobelX at (x, y): |V(x+1) - V(x-1)| saturated to 255 with
   V(c) = S(c,y-1) + 2*S(c,y) + S(c,y+1), every pixel shifted right by 'shift' first. */
static unsigned char ref_sobel(const unsigned char *src, int cols, int x, int y, int shift)
{
	int v[2], i;
	for (i = 0; i < 2; i++) {
		int c = x - 1 + 2 * i;
		v[i] = (src[(y - 1) * cols + c] >> shift) + 2 * (src[y * cols + c] >> shift) + (src[(y + 1) * cols + c] >> shift);
	}
	return sat(v[1] > v[0] ? v[1] - v[0] : v[0] - v[1]);
}

/* Applies SobelX (shift < 0) or SobelXShiftRight out of place and in place; checks like check_conv. */
static int check_sobel(const unsigned char *src, int rows, int cols, int shift)
{
	unsigned char in[CSIZE], dst[CSIZE + 1];
	int x, y, pass, errors = 0;
	memcpy(in, src, (size_t)(rows * cols));
	memset(dst, CANARY, sizeof(dst));
	for (pass = 0; pass < 2; pass++) {
		unsigned char *out = pass ? in : dst;
		int r = (shift < 0) ? SDL_imageFilterSobelX(in, out, rows, cols) : SDL_imageFilterSobelXShiftRight(in, out, rows, cols, (unsigned char)shift);
		errors += r != 0;
		for (y = 0; y < rows; y++) {
			for (x = 0; x < cols; x++) {
				int inside = y >= 1 && y < rows - 1 && x >= 1 && x < cols - 1;
				unsigned char expected = inside ? ref_sobel(src, cols, x, y, shift < 0 ? 0 : shift) : (pass ? src[y * cols + x] : CANARY);
				errors += out[y * cols + x] != expected;
			}
		}
		if (!pass) {
			errors += memcmp(in, src, (size_t)(rows * cols)) != 0;
			errors += dst[rows * cols] != CANARY;
		}
	}
	return errors;
}

/* SobelX of a constant image is 0 in the interior; of a horizontal ramp it is constant and > 0.
   Random images match the reference for all shifts and for widths that are no multiple of 8
   (IMGF-001: 2.0.27 computed these filters only in 32-bit x86 MMX builds). */
static int test_sobel(void *arg)
{
	unsigned char src[CSIZE], dst[CSIZE];
	static const int sizes[][2] = {{CROWS, CCOLS}, {11, 13}, {3, 8}, {5, 10}};
	int x, y, r, s, shift, errors;
	(void)arg;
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

	fill_random(src, CSIZE);
	errors = 0;
	for (s = 0; s < ARRAYSIZE(sizes); s++) {
		for (shift = -1; shift <= 7; shift++) {
			errors += check_sobel(src, sizes[s][0], sizes[s][1], shift);
		}
	}
	GfxTest_AssertCheck(errors == 0, "SobelX/SobelXShiftRight match the reference, borders untouched, in place (errors: %d)", errors);
	return TEST_COMPLETED;
}

/* Parameter validation of the convolution/Sobel filters: invalid parameters return -1, valid ones
   return 0 (also with SDL_imageFilterMMXoff, which has no effect). */
static int test_convolve_parameters(void *arg)
{
	unsigned char src[CSIZE], dst[CSIZE];
	signed short kernel[9 * 12];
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
		GfxTest_AssertCheck(conv_shift(f, src, dst, CROWS, n - 1, kernel, 0) == -1, "ConvolveKernel%sShiftRight(columns=%d) returns -1", conv_filters[f].name, n - 1);
		GfxTest_AssertCheck(conv_shift(f, src, dst, CROWS, CCOLS, kernel, 8) == -1, "ConvolveKernel%sShiftRight(NRightShift=8) returns -1", conv_filters[f].name);
		GfxTest_AssertCheck(conv_divide(f, src, dst, CROWS, CCOLS, kernel, 1) == 0, "ConvolveKernel%sDivide with MMX off returns 0", conv_filters[f].name);
		GfxTest_AssertCheck(conv_shift(f, src, dst, CROWS, CCOLS, kernel, 7) == 0, "ConvolveKernel%sShiftRight with MMX off returns 0", conv_filters[f].name);
	}
	GfxTest_AssertCheck(SDL_imageFilterSobelX(NULL, dst, CROWS, CCOLS) == -1, "SobelX(Src=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelX(src, dst, 2, CCOLS) == -1, "SobelX(rows=2) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelX(src, dst, CROWS, 7) == -1, "SobelX(columns=7) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelXShiftRight(src, NULL, CROWS, CCOLS, 1) == -1, "SobelXShiftRight(Dest=NULL) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelXShiftRight(src, dst, CROWS, CCOLS, 8) == -1, "SobelXShiftRight(NRightShift=8) returns -1");
	GfxTest_AssertCheck(SDL_imageFilterSobelX(src, dst, CROWS, CCOLS) == 0, "SobelX with MMX off returns 0");
	GfxTest_AssertCheck(SDL_imageFilterSobelXShiftRight(src, dst, CROWS, CCOLS, 1) == 0, "SobelXShiftRight with MMX off returns 0");
	return TEST_COMPLETED;
}

static const GfxTestCase test_special_cases_ref = {test_special_cases, "imageFilterSpecialCases", "Copy shortcuts C=0/N=0/C=1 write Dest (IMGF-006)", TEST_ENABLED};
static const GfxTestCase test_clip_0_25_ref = {test_clip_to_range_0_25, "imageFilterClipToRange0to25", "ClipToRange(0,25) (IMGF-005)", TEST_ENABLED};
static const GfxTestCase test_parameters_ref = {test_parameters, "imageFilterParameters", "Parameter validation", TEST_ENABLED};
static const GfxTestCase test_uint_ref = {test_uint_functions, "imageFilterUint", "...Uint functions process the whole buffer (IMGF-003)", TEST_ENABLED};
static const GfxTestCase test_normalize_ref = {test_normalize_linear, "imageFilterNormalizeLinear", "NormalizeLinear exact factor, Cmax == Cmin (IMGF-004)", TEST_ENABLED};
static const GfxTestCase test_in_place_ref = {test_in_place, "imageFilterInPlace", "Byte filters with Dest == Src", TEST_ENABLED};
static const GfxTestCase test_default_path_ref = {test_default_path_matches_c, "imageFilterDefaultPath", "Default path == C path (IMGF-002)", TEST_ENABLED};
static const GfxTestCase test_convolve_ref = {test_convolve, "imageFilterConvolve", "Convolution filters compute the documented result (IMGF-001)", TEST_ENABLED};
static const GfxTestCase test_convolve_16bit_ref = {test_convolve_16bit, "imageFilterConvolve16Bit", "Convolution uses the 16-bit MMX arithmetic", TEST_ENABLED};
static const GfxTestCase test_sobel_ref = {test_sobel, "imageFilterSobel", "Sobel filters compute the documented result (IMGF-001)", TEST_ENABLED};
static const GfxTestCase test_convolve_params_ref = {test_convolve_parameters, "imageFilterConvolveParameters", "Convolution/Sobel parameter validation", TEST_ENABLED};

static const GfxTestCase *imageFilterTests[] = {
	&test_Add_ref, &test_Mean_ref, &test_Sub_ref, &test_AbsDiff_ref, &test_Mult_ref, &test_MultNor_ref, &test_MultDivby2_ref,
	&test_MultDivby4_ref, &test_BitAnd_ref, &test_BitOr_ref, &test_Div_ref, &test_BitNegation_ref, &test_AddByte_ref,
	&test_AddByteToHalf_ref, &test_SubByte_ref, &test_ShiftRight_ref, &test_MultByByte_ref, &test_ShiftRightAndMultByByte_ref,
	&test_ShiftLeftByte_ref, &test_ShiftLeft_ref, &test_BinarizeUsingThreshold_ref, &test_ClipToRange_ref,
	&test_special_cases_ref, &test_clip_0_25_ref, &test_parameters_ref, &test_uint_ref, &test_normalize_ref, &test_in_place_ref,
	&test_default_path_ref, &test_convolve_ref, &test_convolve_16bit_ref, &test_sobel_ref, &test_convolve_params_ref, NULL};

const GfxTestSuite imageFilterTestSuite = {"ImageFilter", setup, imageFilterTests, teardown};
