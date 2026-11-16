/* 

SDL_gfxBlitFunc.h: custom blitters

Copyright (C) 2001-2023  Andreas Schiffler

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
\file SDL_gfxBlitFunc.h
\brief RGBA-to-RGBA blitter that keeps the alpha channel, and helper macros for custom blitters.
*/

#ifndef _SDL_gfxBlitFunc_h
#define _SDL_gfxBlitFunc_h

/* Set up for C function definitions, even when using C++ */
#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <stdlib.h>

#include <SDL.h>
#include <SDL_video.h>



	/* ---- Function Prototypes */

/* Windows (MSVC, MinGW, Cygwin): export when building the DLL, import with LIBSDL_GFX_DLL_IMPORT (BLD-001) */
#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(DLL_EXPORT) && !defined(LIBSDL_GFX_DLL_IMPORT)
#define SDL_GFXBLITFUNC_SCOPE __declspec(dllexport)
#elif defined(LIBSDL_GFX_DLL_IMPORT)
#define SDL_GFXBLITFUNC_SCOPE __declspec(dllimport)
#endif
#endif
#ifndef SDL_GFXBLITFUNC_SCOPE
#define SDL_GFXBLITFUNC_SCOPE extern
#endif

/* Declaration of exported data (BLIT-003: the table was not exported from the DLL) */
#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(DLL_EXPORT) && !defined(LIBSDL_GFX_DLL_IMPORT)
#define SDL_GFXBLITFUNC_DATA extern __declspec(dllexport)
#elif defined(LIBSDL_GFX_DLL_IMPORT)
#define SDL_GFXBLITFUNC_DATA extern __declspec(dllimport)
#endif
#endif
#ifndef SDL_GFXBLITFUNC_DATA
#define SDL_GFXBLITFUNC_DATA extern /*!< Declaration of data exported from the library (dllimport/dllexport on Windows). */
#endif

	/*!
	\brief Alpha adjustment table used by the blitter (adjusted source alpha for each alpha value).
	*/
	SDL_GFXBLITFUNC_DATA const unsigned int GFX_ALPHA_ADJUST_ARRAY[256];


	SDL_GFXBLITFUNC_SCOPE int SDL_gfxBlitRGBA(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect);

	SDL_GFXBLITFUNC_SCOPE int SDL_gfxSetAlpha(SDL_Surface *src, Uint8 a);

	SDL_GFXBLITFUNC_SCOPE int SDL_gfxMultiplyAlpha(SDL_Surface *src, Uint8 a);

	/* -------- Macros */

	/* Define SDL macros locally as a substitute for an #include "SDL_blit.h", */
	/* which doesn't work since the include file doesn't get installed.       */

	/*!
	\brief The structure passed to the low level blit functions.
	*/
	typedef struct {
		Uint8 *s_pixels; /*!< First source pixel. */
		int s_width; /*!< Width of the blitted area in pixels. */
		int s_height; /*!< Height of the blitted area in pixels. */
		int s_skip; /*!< Bytes from the end of a source row to the start of the next. */
		Uint8 *d_pixels; /*!< First destination pixel. */
		int d_width; /*!< Width of the destination area in pixels. */
		int d_height; /*!< Height of the destination area in pixels. */
		int d_skip; /*!< Bytes from the end of a destination row to the start of the next. */
		void *aux_data; /*!< Additional data for the blit function. */
		SDL_PixelFormat *src; /*!< Source pixel format. */
		Uint8 *table; /*!< Color lookup table (unused). */
		SDL_PixelFormat *dst; /*!< Destination pixel format. */
	} SDL_gfxBlitInfo;

	/*!
	\brief Unwrap RGBA values from a pixel using mask, shift and loss for surface.
	*/
#define GFX_RGBA_FROM_PIXEL(pixel, fmt, r, g, b, a)                        \
	{                                                                      \
		(r) = (((pixel) & (fmt)->Rmask) >> (fmt)->Rshift) << (fmt)->Rloss; \
		(g) = (((pixel) & (fmt)->Gmask) >> (fmt)->Gshift) << (fmt)->Gloss; \
		(b) = (((pixel) & (fmt)->Bmask) >> (fmt)->Bshift) << (fmt)->Bloss; \
		(a) = (((pixel) & (fmt)->Amask) >> (fmt)->Ashift) << (fmt)->Aloss; \
	}

	/*!
	\brief Disassemble buffer pointer into a pixel and separate RGBA values.
	*/
#define GFX_DISASSEMBLE_RGBA(buf, bpp, fmt, pixel, r, g, b, a) \
	do {                                                       \
		(pixel) = *((Uint32 *)(buf));                          \
		GFX_RGBA_FROM_PIXEL(pixel, fmt, r, g, b, a);           \
		(pixel) &= ~(fmt)->Amask;                              \
	} while (0)

	/*!
	\brief Wrap a pixel from RGBA values using mask, shift and loss for surface.
	*/
#define GFX_PIXEL_FROM_RGBA(pixel, fmt, r, g, b, a)          \
	{                                                        \
		(pixel) = (((r) >> (fmt)->Rloss) << (fmt)->Rshift) | \
			(((g) >> (fmt)->Gloss) << (fmt)->Gshift) |       \
			(((b) >> (fmt)->Bloss) << (fmt)->Bshift) |       \
			(((a) << (fmt)->Aloss) << (fmt)->Ashift);        \
	}

	/*!
	\brief Assemble pixel into buffer pointer from separate RGBA values.
	*/
#define GFX_ASSEMBLE_RGBA(buf, bpp, fmt, r, g, b, a)      \
	{                                                     \
		Uint32 gfx_pixel_;                                \
                                                          \
		GFX_PIXEL_FROM_RGBA(gfx_pixel_, fmt, r, g, b, a); \
		*((Uint32 *)(buf)) = gfx_pixel_;                  \
	}

	/*!
	\brief Blend the RGB values of two pixels based on a source alpha value.

	Signed arithmetic: a source channel darker than the destination must not wrap around (BLIT-001).
	*/
#define GFX_ALPHA_BLEND(sR, sG, sB, A, dR, dG, dB)                               \
	do {                                                                         \
		(dR) = (Uint32)((((int)(sR) - (int)(dR)) * (int)(A)) / 255 + (int)(dR)); \
		(dG) = (Uint32)((((int)(sG) - (int)(dG)) * (int)(A)) / 255 + (int)(dG)); \
		(dB) = (Uint32)((((int)(sB) - (int)(dB)) * (int)(A)) / 255 + (int)(dB)); \
	} while (0)

	/*!
	\brief Marks an intended fall through to the next case label (avoids -Wimplicit-fallthrough warnings).
	*/
#if defined(__has_attribute)
#if __has_attribute(fallthrough)
#define GFX_FALLTHROUGH __attribute__((fallthrough))
#endif
#endif
#ifndef GFX_FALLTHROUGH
#define GFX_FALLTHROUGH ((void)0)
#endif

	/*!
	\brief 4-times unrolled DUFFs loop.

	This is a very useful loop for optimizing blitters. pixel_copy_increment is a statement.
	*/
	/* NOLINTBEGIN(bugprone-macro-parentheses) */
#define GFX_DUFFS_LOOP4(pixel_copy_increment, width) \
	{                                                \
		int n = ((width) + 3) / 4;                   \
		switch ((width) & 3) {                       \
			case 0:                                  \
				do {                                 \
					pixel_copy_increment;            \
					GFX_FALLTHROUGH;                 \
					case 3:                          \
						pixel_copy_increment;        \
						GFX_FALLTHROUGH;             \
					case 2:                          \
						pixel_copy_increment;        \
						GFX_FALLTHROUGH;             \
					case 1:                          \
						pixel_copy_increment;        \
				} while (--n > 0);                   \
			default:                                 \
				break;                               \
		}                                            \
	}
	/* NOLINTEND(bugprone-macro-parentheses) */

	/* Ends C function definitions when using C++ */
#ifdef __cplusplus
}
#endif

#endif /* _SDL_gfxBlitFunc_h */
