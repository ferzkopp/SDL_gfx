/*

SDL_imageFilter.c: byte-image "filter" routines

Copyright (C) 2001-2026  Andreas Schiffler
Copyright (C) 2013  Sylvain Beucler

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

   1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.

   2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.

   3. This notice may not be removed or altered from any source
   distribution.

Andreas Schiffler -- aschiffler at ferzkopp dot net

*/

/*!
\file SDL_imageFilter.c
\brief Implementation of the image filters (portable C).
*/

/*

Portable C implementation of all filters. The former inline MMX assembly (based on published
routines by Vladimir Kravtchenko) was removed: modern compilers auto-vectorize these loops, the
MMX dispatch was broken on x64 builds (only the last length % 8 bytes were processed) and the
convolution/Sobel filters only existed as 32-bit x86 assembly.

All functions accept Dest == Src (or Dest == Src2) for in-place operation.

The convolution and Sobel filters keep the arithmetic of the original MMX code, so they produce
the same results as 32-bit x86 builds of SDL_gfx 2.0.27 (see SDL_imageFilterConvolveKernel3x3Divide).

*/

#include <string.h>

#include "SDL.h"

#include "SDL_imageFilter.h"

/* ------ Helpers ----- */

/*!
\brief Saturates an unsigned value to 255.

Written as unsigned min so that compilers vectorize the filter loops.

\param v The value to saturate.

\return The value clamped to 0..255.
*/
static unsigned char saturate255(unsigned int v)
{
	return (unsigned char)((v < 255u) ? v : 255u);
}

/*!
\brief Subtracts with saturation at 0.

\param a The minuend.
\param b The subtrahend.

\return a - b, or 0 if b > a.
*/
static unsigned char subtract0(unsigned int a, unsigned int b)
{
	return (unsigned char)((a > b) ? (a - b) : 0u);
}

/*!
\brief Saturates a signed 64-bit value to 0..255.

\param v The value to saturate.

\return The value clamped to 0..255.
*/
static unsigned char saturate(Sint64 v)
{
	return (unsigned char)((v < 0) ? 0 : ((v > 255) ? 255 : v));
}

/* ------ MMX control (deprecated, kept for API and ABI compatibility) ----- */

/*!
\brief MMX detection routine (deprecated).

The filters no longer contain MMX code; they are implemented in portable C.

\return Always 0.
*/
int SDL_imageFilterMMXdetect(void)
{
	return (0);
}

/*!
\brief Disable MMX code (deprecated; no effect).
*/
void SDL_imageFilterMMXoff(void)
{
}

/*!
\brief Enable MMX code (deprecated; no effect).
*/
void SDL_imageFilterMMXon(void)
{
}

/* ------ Two-source filters ----- */

/*!
\brief Filter using Add: D = saturation255(S1 + S2)

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterAdd(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)Src1[i] + Src2[i]);
	}
	return (0);
}

/*!
\brief Filter using Mean: D = S1/2 + S2/2

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterMean(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)((Src1[i] >> 1) + (Src2[i] >> 1));
	}
	return (0);
}

/*!
\brief Filter using Sub: D = saturation0(S1 - S2)

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterSub(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = subtract0(Src1[i], Src2[i]);
	}
	return (0);
}

/*!
\brief Filter using AbsDiff: D = | S1 - S2 |

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterAbsDiff(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		/* No abs(): MSVC 19.51 /O2 drops it when vectorizing this loop (TOOL-001). */
		Dest[i] = (unsigned char)((Src1[i] > Src2[i]) ? (Src1[i] - Src2[i]) : (Src2[i] - Src1[i]));
	}
	return (0);
}

/*!
\brief Filter using Mult: D = saturation255(S1 * S2)

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterMult(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)Src1[i] * Src2[i]);
	}
	return (0);
}

/*!
\brief Filter using MultNor: D = S1 * S2 (modulo 256, no saturation)

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterMultNor(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)(Src1[i] * Src2[i]);
	}
	return (0);
}

/*!
\brief Filter using MultDivby2: D = saturation255(S1/2 * S2)

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterMultDivby2(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)(Src1[i] >> 1) * Src2[i]);
	}
	return (0);
}

/*!
\brief Filter using MultDivby4: D = saturation255(S1/2 * S2/2)

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterMultDivby4(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)(Src1[i] >> 1) * (unsigned int)(Src2[i] >> 1));
	}
	return (0);
}

/*!
\brief Filter using BitAnd: D = S1 & S2

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterBitAnd(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)(Src1[i] & Src2[i]);
	}
	return (0);
}

/*!
\brief Filter using BitOr: D = S1 | S2

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterBitOr(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)(Src1[i] | Src2[i]);
	}
	return (0);
}

/*!
\brief Filter using Div: D = S1 / S2 (integer division; 255 where S2 is 0)

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterDiv(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Src2 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)((Src2[i] == 0) ? 255 : (Src1[i] / Src2[i]));
	}
	return (0);
}

/* ------ Single-source filters ----- */

/*!
\brief Filter using BitNegation: D = !S (bitwise complement)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterBitNegation(unsigned char *Src1, unsigned char *Dest, unsigned int length)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)~Src1[i];
	}
	return (0);
}

/*!
\brief Filter using AddByte: D = saturation255(S + C)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param C Constant value to add (C).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterAddByte(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char C)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)Src1[i] + C);
	}
	return (0);
}

/*!
\brief Filter using AddUint: D = saturation255(S[i] + Cs[i % 4])

The constant is applied byte-wise: byte i of the image is added to byte (i % 4) of C, where byte 0 is
the least significant byte of C.

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param C Constant to add (C).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterAddUint(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned int C)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)Src1[i] + ((C >> (8 * (i & 3))) & 0xffu));
	}
	return (0);
}

/*!
\brief Filter using AddByteToHalf: D = saturation255(S/2 + C)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param C Constant to add (C).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterAddByteToHalf(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char C)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)(Src1[i] >> 1) + C);
	}
	return (0);
}

/*!
\brief Filter using SubByte: D = saturation0(S - C)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.
\param C Constant to subtract (C).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterSubByte(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char C)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = subtract0(Src1[i], C);
	}
	return (0);
}

/*!
\brief Filter using SubUint: D = saturation0(S[i] - Cs[i % 4])

The constant is applied byte-wise: byte (i % 4) of C, where byte 0 is the least significant byte of
C, is subtracted from byte i of the image.

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param C Constant to subtract (C).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterSubUint(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned int C)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = subtract0(Src1[i], (C >> (8 * (i & 3))) & 0xffu);
	}
	return (0);
}

/*!
\brief Filter using ShiftRight: D = saturation0(S >> N)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param N Number of bit-positions to shift (N). Valid range is 0 to 8.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterShiftRight(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char N)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL) || (N > 8)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)(Src1[i] >> N);
	}
	return (0);
}

/*!
\brief Shifts 32-bit words in native byte order.

A trailing partial word (length % 4 bytes) is treated as a word padded with zero bytes. Buffers need
no particular alignment; src and dst may be identical.

\param src Pointer to the start of the source byte array.
\param dst Pointer to the start of the destination byte array.
\param length The number of bytes in the source array.
\param n Number of bit-positions to shift (0 to 32).
\param left Non-zero to shift left, 0 to shift right.
*/
static void shift_words(const unsigned char *src, unsigned char *dst, unsigned int length, unsigned char n, int left)
{
	unsigned int i;
	for (i = 0; i < length; i += 4) {
		Uint32 w = 0;
		unsigned int bytes = (length - i < 4) ? (length - i) : 4;
		SDL_memcpy(&w, src + i, bytes);
		if (n >= 32) {
			w = 0;
		} else {
			w = left ? (w << n) : (w >> n);
		}
		SDL_memcpy(dst + i, &w, bytes);
	}
}

/*!
\brief Filter using ShiftRightUint: D = (uint)S >> N

The image is processed as 32-bit words in native byte order; a trailing partial word is padded with
zero bytes.

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param N Number of bit-positions to shift (N). Valid range is 0 to 32.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterShiftRightUint(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char N)
{
	if ((Src1 == NULL) || (Dest == NULL) || (N > 32)) {
		return (-1);
	}
	shift_words(Src1, Dest, length, N, 0);
	return (0);
}

/*!
\brief Filter using MultByByte: D = saturation255(S * C)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.
\param C Constant to multiply with (C).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterMultByByte(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char C)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)Src1[i] * C);
	}
	return (0);
}

/*!
\brief Filter using ShiftRightAndMultByByte: D = saturation255((S >> N) * C)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param N Number of bit-positions to shift (N). Valid range is 0 to 8.
\param C Constant to multiply with (C).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterShiftRightAndMultByByte(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char N,
	unsigned char C)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL) || (N > 8)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)(Src1[i] >> N) * C);
	}
	return (0);
}

/*!
\brief Filter using ShiftLeftByte: D = (S << N) (modulo 256, no saturation)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source arrays.
\param N Number of bit-positions to shift (N). Valid range is 0 to 8.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterShiftLeftByte(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char N)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL) || (N > 8)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)(Src1[i] << N);
	}
	return (0);
}

/*!
\brief Filter using ShiftLeftUint: D = ((uint)S << N)

The image is processed as 32-bit words in native byte order; a trailing partial word is padded with
zero bytes.

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param N Number of bit-positions to shift (N). Valid range is 0 to 32.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterShiftLeftUint(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char N)
{
	if ((Src1 == NULL) || (Dest == NULL) || (N > 32)) {
		return (-1);
	}
	shift_words(Src1, Dest, length, N, 1);
	return (0);
}

/*!
\brief Filter using ShiftLeft: D = saturation255(S << N)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param N Number of bit-positions to shift (N). Valid range is 0 to 8.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterShiftLeft(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char N)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL) || (N > 8)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate255((unsigned int)Src1[i] << N);
	}
	return (0);
}

/*!
\brief Filter using BinarizeUsingThreshold: D = (S >= T) ? 255:0

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param T The threshold boundary (inclusive).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterBinarizeUsingThreshold(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char T)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = (unsigned char)((Src1[i] >= T) ? 255 : 0);
	}
	return (0);
}

/*!
\brief Filter using ClipToRange: D = (S < Tmin) ? Tmin : ((S > Tmax) ? Tmax : S)

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param Tmin Lower (inclusive) boundary of the clipping range.
\param Tmax Upper (inclusive) boundary of the clipping range.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterClipToRange(unsigned char *Src1, unsigned char *Dest, unsigned int length, unsigned char Tmin,
	unsigned char Tmax)
{
	unsigned int i;
	if ((Src1 == NULL) || (Dest == NULL)) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		unsigned char s = Src1[i];
		Dest[i] = (s < Tmin) ? Tmin : ((s > Tmax) ? Tmax : s);
	}
	return (0);
}

/*!
\brief Filter using NormalizeLinear: D = saturation255((Nmax - Nmin)/(Cmax - Cmin)*(S - Cmin) + Nmin)

The scale factor is applied exactly (64-bit integer arithmetic, result truncated toward zero) and the
result is saturated to 0..255.

\param Src Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param length The number of bytes in the source array.
\param Cmin Normalization constant (Cmin).
\param Cmax Normalization constant (Cmax); must differ from Cmin.
\param Nmin Normalization constant (Nmin).
\param Nmax Normalization constant (Nmax).

\return Returns 0 for success or -1 for error (including Cmax == Cmin).
*/
int SDL_imageFilterNormalizeLinear(unsigned char *Src, unsigned char *Dest, unsigned int length, int Cmin, int Cmax,
	int Nmin, int Nmax)
{
	unsigned int i;
	Sint64 dC, dN;
	if ((Src == NULL) || (Dest == NULL)) {
		return (-1);
	}
	dC = (Sint64)Cmax - (Sint64)Cmin;
	dN = (Sint64)Nmax - (Sint64)Nmin;
	if (dC == 0) {
		return (-1);
	}
	for (i = 0; i < length; i++) {
		Dest[i] = saturate(dN * ((Sint64)Src[i] - (Sint64)Cmin) / dC + (Sint64)Nmin);
	}
	return (0);
}

/* ------ Convolution and Sobel filters ----- */

/*!
\brief Number of coefficients per kernel row (3x3: 4, 5x5 and 7x7: 8, 9x9: 12).

The original MMX code loaded the kernel rows in groups of four 16-bit coefficients.
*/
#define KERNEL_STRIDE(n) (((n) + 3) & ~3)

/*!
\brief Multiplies a pixel with a kernel coefficient, keeping the low 16 bits (MMX pmullw).

\param pixel The pixel value (0..255).
\param k The kernel coefficient.

\return The product wrapped to the range -32768..32767.
*/
static int mul16(int pixel, int k)
{
	unsigned int p = ((unsigned int)pixel * (unsigned int)k) & 0xffffu;
	return (p >= 0x8000u) ? ((int)p - 0x10000) : (int)p;
}

/*!
\brief Adds two values with signed 16-bit saturation (MMX paddsw).

\param a The first summand.
\param b The second summand.

\return a + b clamped to -32768..32767.
*/
static int add16s(int a, int b)
{
	int s = a + b;
	return (s < -32768) ? -32768 : ((s > 32767) ? 32767 : s);
}

/*!
\brief Computes the convolution sum of one n x n window with the arithmetic of the MMX code.

The sum is accumulated in four 16-bit lanes; lane j holds the columns j, j + 4 and j + 8 of every
kernel row. All additions saturate at 16 bits, products wrap (see mul16).

\param src Pointer to the top-left pixel of the window.
\param columns Number of columns (row pitch) of the image.
\param Kernel The kernel (n rows of KERNEL_STRIDE(n) coefficients).
\param n The kernel size (3, 5, 7 or 9).
\param shift Number of bits every pixel is shifted right before the multiplication.

\return The convolution sum (-32768..32767).
*/
static int convolve_sum(const unsigned char *src, int columns, const signed short *Kernel, int n, unsigned char shift)
{
	int lane[4] = {0, 0, 0, 0};
	int r, j;
	for (r = 0; r < n; r++) {
		const unsigned char *s = src + (size_t)r * (size_t)columns;
		const signed short *k = Kernel + r * KERNEL_STRIDE(n);
		for (j = 0; j < 4; j++) {
			int q = (j < n) ? mul16(s[j] >> shift, k[j]) : 0;
			if (j + 4 < n) {
				q = add16s(q, mul16(s[j + 4] >> shift, k[j + 4]));
			}
			lane[j] = add16s(lane[j], q);
			if (j + 8 < n) {
				lane[j] = add16s(lane[j], mul16(s[j + 8] >> shift, k[j + 8]));
			}
		}
	}
	return add16s(add16s(lane[0], lane[2]), add16s(lane[1], lane[3]));
}

/*!
\brief Checks whether two image buffers of the same size overlap.

\param a Pointer to the start of the first buffer.
\param b Pointer to the start of the second buffer.
\param size The size of both buffers in bytes.

\return Non-zero if the buffers overlap.
*/
static int buffers_overlap(const unsigned char *a, const unsigned char *b, size_t size)
{
	size_t pa = (size_t)a, pb = (size_t)b;
	return (pa < pb + size) && (pb < pa + size);
}

/*!
\brief Returns the source to read from: Src, or a copy of it if Dest overlaps Src (in-place operation).

\param Src Pointer to the source image.
\param Dest Pointer to the destination image.
\param size The size of both images in bytes.
\param copy Receives the allocated copy (to be freed with SDL_free) or NULL.

\return The source to read from, or NULL if the copy could not be allocated.
*/
static const unsigned char *filter_source(const unsigned char *Src, const unsigned char *Dest, size_t size, unsigned char **copy)
{
	*copy = NULL;
	if (!buffers_overlap(Src, Dest, size)) {
		return Src;
	}
	*copy = (unsigned char *)SDL_malloc(size);
	if (*copy != NULL) {
		SDL_memcpy(*copy, Src, size);
	}
	return *copy;
}

/*!
\brief Convolves the interior of an image with an n x n kernel.

Dij = saturation0and255(convolve_sum / Divisor) for n/2 <= i < rows - n/2 and n/2 <= j < columns - n/2;
the border of Dest is not written.

\param Src The source image.
\param Dest The destination image (may be Src).
\param rows Number of rows of the images (>= n).
\param columns Number of columns of the images (>= n).
\param Kernel The kernel (n rows of KERNEL_STRIDE(n) coefficients).
\param n The kernel size (3, 5, 7 or 9).
\param Divisor The divisor of the convolution sum (> 0; quotient truncated toward zero).
\param NRightShift Number of bits every pixel is shifted right before the multiplication.

\return Returns 0 for success or -1 if the in-place copy could not be allocated.
*/
static int convolve(const unsigned char *Src, unsigned char *Dest, int rows, int columns, const signed short *Kernel, int n,
	unsigned char Divisor, unsigned char NRightShift)
{
	unsigned char *copy;
	const unsigned char *src = filter_source(Src, Dest, (size_t)rows * (size_t)columns, &copy);
	int h = n / 2, x, y;
	if (src == NULL) {
		return (-1);
	}
	for (y = h; y < rows - h; y++) {
		const unsigned char *window = src + (size_t)(y - h) * (size_t)columns;
		unsigned char *out = Dest + (size_t)y * (size_t)columns;
		for (x = h; x < columns - h; x++) {
			int v = convolve_sum(window + (x - h), columns, Kernel, n, NRightShift) / Divisor;
			out[x] = (unsigned char)((v < 0) ? 0 : ((v > 255) ? 255 : v));
		}
	}
	if (copy != NULL) {
		SDL_free(copy);
	}
	return (0);
}

/*!
\brief Filter using ConvolveKernel3x3Divide: Dij = saturation0and255( ... )

Computes Dij = saturation0and255((sum over k,l of Kernel[k][l] * S(i-1+k, j-1+l)) / Divisor) for the
interior pixels 1 <= i < rows - 1, 1 <= j < columns - 1; the one pixel wide border of Dest is not
written.

The kernel has the layout of the original MMX code: 3 rows of 4 coefficients
|K0 K1 K2 x| |K3 K4 K5 x| |K6 K7 K8 x| (12 values; the padding x is ignored).

The arithmetic matches the original MMX code: each product is wrapped to 16 bits, the sums saturate
at -32768/32767 (lanes of columns 0-3, 4-7 and 8 are added per row, then combined), the quotient is
truncated toward zero and saturated to 0..255. Results are exact while the kernel sum of
|K| * 255 stays below 32768.

\param Src The source 2D byte array to convolve.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >2.
\param columns Number of columns in source/destination array. Must be >2.
\param Kernel The 2D convolution kernel of size 3x3 (3 rows of 4 coefficients).
\param Divisor The divisor of the convolution sum. Must be >0.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterConvolveKernel3x3Divide(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	signed short *Kernel, unsigned char Divisor)
{
	if ((Src == NULL) || (Dest == NULL) || (Kernel == NULL)) {
		return (-1);
	}
	if ((columns < 3) || (rows < 3) || (Divisor == 0)) {
		return (-1);
	}
	return convolve(Src, Dest, rows, columns, Kernel, 3, Divisor, 0);
}

/*!
\brief Filter using ConvolveKernel5x5Divide: Dij = saturation0and255( ... )

Like SDL_imageFilterConvolveKernel3x3Divide with a 5x5 kernel: the interior pixels
2 <= i < rows - 2, 2 <= j < columns - 2 are written, the two pixel wide border is not. The kernel
has 5 rows of 8 coefficients (40 values; the last 3 of each row are padding and ignored).

\param Src The source 2D byte array to convolve.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >4.
\param columns Number of columns in source/destination array. Must be >4.
\param Kernel The 2D convolution kernel of size 5x5 (5 rows of 8 coefficients).
\param Divisor The divisor of the convolution sum. Must be >0.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterConvolveKernel5x5Divide(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	signed short *Kernel, unsigned char Divisor)
{
	if ((Src == NULL) || (Dest == NULL) || (Kernel == NULL)) {
		return (-1);
	}
	if ((columns < 5) || (rows < 5) || (Divisor == 0)) {
		return (-1);
	}
	return convolve(Src, Dest, rows, columns, Kernel, 5, Divisor, 0);
}

/*!
\brief Filter using ConvolveKernel7x7Divide: Dij = saturation0and255( ... )

Like SDL_imageFilterConvolveKernel3x3Divide with a 7x7 kernel: the interior pixels
3 <= i < rows - 3, 3 <= j < columns - 3 are written, the three pixel wide border is not. The kernel
has 7 rows of 8 coefficients (56 values; the last one of each row is padding and ignored).

\param Src The source 2D byte array to convolve.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >6.
\param columns Number of columns in source/destination array. Must be >6.
\param Kernel The 2D convolution kernel of size 7x7 (7 rows of 8 coefficients).
\param Divisor The divisor of the convolution sum. Must be >0.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterConvolveKernel7x7Divide(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	signed short *Kernel, unsigned char Divisor)
{
	if ((Src == NULL) || (Dest == NULL) || (Kernel == NULL)) {
		return (-1);
	}
	if ((columns < 7) || (rows < 7) || (Divisor == 0)) {
		return (-1);
	}
	return convolve(Src, Dest, rows, columns, Kernel, 7, Divisor, 0);
}

/*!
\brief Filter using ConvolveKernel9x9Divide: Dij = saturation0and255( ... )

Like SDL_imageFilterConvolveKernel3x3Divide with a 9x9 kernel: the interior pixels
4 <= i < rows - 4, 4 <= j < columns - 4 are written, the four pixel wide border is not. The kernel
has 9 rows of 12 coefficients (108 values; the last 3 of each row are padding and ignored).

\param Src The source 2D byte array to convolve.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >8.
\param columns Number of columns in source/destination array. Must be >8.
\param Kernel The 2D convolution kernel of size 9x9 (9 rows of 12 coefficients).
\param Divisor The divisor of the convolution sum. Must be >0.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterConvolveKernel9x9Divide(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	signed short *Kernel, unsigned char Divisor)
{
	if ((Src == NULL) || (Dest == NULL) || (Kernel == NULL)) {
		return (-1);
	}
	if ((columns < 9) || (rows < 9) || (Divisor == 0)) {
		return (-1);
	}
	return convolve(Src, Dest, rows, columns, Kernel, 9, Divisor, 0);
}

/*!
\brief Filter using ConvolveKernel3x3ShiftRight: Dij = saturation0and255( ... )

Computes Dij = saturation0and255(sum over k,l of Kernel[k][l] * (S(i-1+k, j-1+l) >> NRightShift)):
every pixel is shifted right before the multiplication (as in the original MMX code; the sum itself
is not shifted). Borders, kernel layout and 16-bit arithmetic as in
SDL_imageFilterConvolveKernel3x3Divide.

\param Src The source 2D byte array to convolve.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >2.
\param columns Number of columns in source/destination array. Must be >2.
\param Kernel The 2D convolution kernel of size 3x3 (3 rows of 4 coefficients).
\param NRightShift The number of right bit shifts to apply to every pixel. Must be <8.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterConvolveKernel3x3ShiftRight(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	signed short *Kernel, unsigned char NRightShift)
{
	if ((Src == NULL) || (Dest == NULL) || (Kernel == NULL)) {
		return (-1);
	}
	if ((columns < 3) || (rows < 3) || (NRightShift > 7)) {
		return (-1);
	}
	return convolve(Src, Dest, rows, columns, Kernel, 3, 1, NRightShift);
}

/*!
\brief Filter using ConvolveKernel5x5ShiftRight: Dij = saturation0and255( ... )

Like SDL_imageFilterConvolveKernel3x3ShiftRight with a 5x5 kernel (5 rows of 8 coefficients); the two
pixel wide border is not written.

\param Src The source 2D byte array to convolve.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >4.
\param columns Number of columns in source/destination array. Must be >4.
\param Kernel The 2D convolution kernel of size 5x5 (5 rows of 8 coefficients).
\param NRightShift The number of right bit shifts to apply to every pixel. Must be <8.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterConvolveKernel5x5ShiftRight(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	signed short *Kernel, unsigned char NRightShift)
{
	if ((Src == NULL) || (Dest == NULL) || (Kernel == NULL)) {
		return (-1);
	}
	if ((columns < 5) || (rows < 5) || (NRightShift > 7)) {
		return (-1);
	}
	return convolve(Src, Dest, rows, columns, Kernel, 5, 1, NRightShift);
}

/*!
\brief Filter using ConvolveKernel7x7ShiftRight: Dij = saturation0and255( ... )

Like SDL_imageFilterConvolveKernel3x3ShiftRight with a 7x7 kernel (7 rows of 8 coefficients); the
three pixel wide border is not written.

\param Src The source 2D byte array to convolve.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >6.
\param columns Number of columns in source/destination array. Must be >6.
\param Kernel The 2D convolution kernel of size 7x7 (7 rows of 8 coefficients).
\param NRightShift The number of right bit shifts to apply to every pixel. Must be <8.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterConvolveKernel7x7ShiftRight(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	signed short *Kernel, unsigned char NRightShift)
{
	if ((Src == NULL) || (Dest == NULL) || (Kernel == NULL)) {
		return (-1);
	}
	if ((columns < 7) || (rows < 7) || (NRightShift > 7)) {
		return (-1);
	}
	return convolve(Src, Dest, rows, columns, Kernel, 7, 1, NRightShift);
}

/*!
\brief Filter using ConvolveKernel9x9ShiftRight: Dij = saturation0and255( ... )

Like SDL_imageFilterConvolveKernel3x3ShiftRight with a 9x9 kernel (9 rows of 12 coefficients); the
four pixel wide border is not written.

\param Src The source 2D byte array to convolve.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >8.
\param columns Number of columns in source/destination array. Must be >8.
\param Kernel The 2D convolution kernel of size 9x9 (9 rows of 12 coefficients).
\param NRightShift The number of right bit shifts to apply to every pixel. Must be <8.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterConvolveKernel9x9ShiftRight(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	signed short *Kernel, unsigned char NRightShift)
{
	if ((Src == NULL) || (Dest == NULL) || (Kernel == NULL)) {
		return (-1);
	}
	if ((columns < 9) || (rows < 9) || (NRightShift > 7)) {
		return (-1);
	}
	return convolve(Src, Dest, rows, columns, Kernel, 9, 1, NRightShift);
}

/*!
\brief Horizontal Sobel filter of the interior of an image.

Dij = saturation255(|V(i, j+1) - V(i, j-1)|) with V(i, c) = S(i-1, c) + 2 * S(i, c) + S(i+1, c) for
1 <= i < rows - 1 and 1 <= j < columns - 1; every pixel is shifted right by NRightShift first. The
border of Dest is not written.

\param Src The source image.
\param Dest The destination image (may be Src).
\param rows Number of rows of the images (>= 3).
\param columns Number of columns of the images (>= 3).
\param NRightShift Number of bits every pixel is shifted right.

\return Returns 0 for success or -1 if the in-place copy could not be allocated.
*/
static int sobel_x(const unsigned char *Src, unsigned char *Dest, int rows, int columns, unsigned char NRightShift)
{
	unsigned char *copy;
	const unsigned char *src = filter_source(Src, Dest, (size_t)rows * (size_t)columns, &copy);
	int x, y;
	if (src == NULL) {
		return (-1);
	}
	for (y = 1; y < rows - 1; y++) {
		const unsigned char *above = src + (size_t)(y - 1) * (size_t)columns;
		const unsigned char *row = above + columns;
		const unsigned char *below = row + columns;
		unsigned char *out = Dest + (size_t)y * (size_t)columns;
		for (x = 1; x < columns - 1; x++) {
			int left = (above[x - 1] >> NRightShift) + 2 * (row[x - 1] >> NRightShift) + (below[x - 1] >> NRightShift);
			int right = (above[x + 1] >> NRightShift) + 2 * (row[x + 1] >> NRightShift) + (below[x + 1] >> NRightShift);
			int d = (right > left) ? (right - left) : (left - right);
			out[x] = (unsigned char)((d > 255) ? 255 : d);
		}
	}
	if (copy != NULL) {
		SDL_free(copy);
	}
	return (0);
}

/*!
\brief Filter using SobelX: Dij = saturation255( ... )

Computes the magnitude of the horizontal Sobel gradient
Dij = saturation255(|V(i, j+1) - V(i, j-1)|) with V(i, c) = S(i-1, c) + 2 * S(i, c) + S(i+1, c) for the
interior pixels 1 <= i < rows - 1, 1 <= j < columns - 1; the one pixel wide border of Dest is not
written.

\param Src The source 2D byte array to sobel-filter.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >2.
\param columns Number of columns in source/destination array. Must be >7.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterSobelX(unsigned char *Src, unsigned char *Dest, int rows, int columns)
{
	if ((Src == NULL) || (Dest == NULL)) {
		return (-1);
	}
	if ((columns < 8) || (rows < 3)) {
		return (-1);
	}
	return sobel_x(Src, Dest, rows, columns, 0);
}

/*!
\brief Filter using SobelXShiftRight: Dij = saturation255( ... )

Like SDL_imageFilterSobelX, but every pixel is shifted right by NRightShift before the filter is
applied (as in the original MMX code; the result itself is not shifted).

\param Src The source 2D byte array to sobel-filter.
\param Dest The destination 2D byte array to store the result in. May be Src (in place).
\param rows Number of rows in source/destination array. Must be >2.
\param columns Number of columns in source/destination array. Must be >7.
\param NRightShift The number of right bit shifts to apply to every pixel. Must be <8.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterSobelXShiftRight(unsigned char *Src, unsigned char *Dest, int rows, int columns,
	unsigned char NRightShift)
{
	if ((Src == NULL) || (Dest == NULL)) {
		return (-1);
	}
	if ((columns < 8) || (rows < 3) || (NRightShift > 7)) {
		return (-1);
	}
	return sobel_x(Src, Dest, rows, columns, NRightShift);
}

/* ------ Internal 2.0.27 symbols (kept for ABI compatibility) ----- */

/* Not declared in SDL_imageFilter.h, but exported by 2.0.27 shared libraries built without symbol
   visibility control (e.g. on Linux). */
int SDL_imageFilterMultNorASM(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int SrcLength);
int SDL_imageFilterSubByteMMX(unsigned char *Src1, unsigned char *Dest, unsigned int SrcLength, unsigned char C);

/*!
\brief Internal 2.0.27 symbol (deprecated): same as SDL_imageFilterMultNor.

\param Src1 Pointer to the start of the first source byte array (S1).
\param Src2 Pointer to the start of the second source byte array (S2).
\param Dest Pointer to the start of the destination byte array (D).
\param SrcLength The number of bytes in the source arrays.

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterMultNorASM(unsigned char *Src1, unsigned char *Src2, unsigned char *Dest, unsigned int SrcLength)
{
	return SDL_imageFilterMultNor(Src1, Src2, Dest, SrcLength);
}

/*!
\brief Internal 2.0.27 symbol (deprecated): same as SDL_imageFilterSubByte.

\param Src1 Pointer to the start of the source byte array (S).
\param Dest Pointer to the start of the destination byte array (D).
\param SrcLength The number of bytes in the source array.
\param C Constant to subtract (C).

\return Returns 0 for success or -1 for error.
*/
int SDL_imageFilterSubByteMMX(unsigned char *Src1, unsigned char *Dest, unsigned int SrcLength, unsigned char C)
{
	return SDL_imageFilterSubByte(Src1, Dest, SrcLength, C);
}

/* ------ Stack alignment (deprecated, kept for API and ABI compatibility) ----- */

/*!
\brief Align stack to 32 byte boundary (deprecated; no effect).
*/
void SDL_imageFilterAlignStack(void)
{
}

/*!
\brief Restore previously aligned stack (deprecated; no effect).
*/
void SDL_imageFilterRestoreStack(void)
{
}
