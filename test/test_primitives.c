/*
 * Golden-image and API tests for SDL_gfxPrimitives.
 *
 * Every golden test draws a 64x64 scene that exercises one primitive family including edge cases
 * (reversed coordinates, degenerate sizes, clipping at the canvas border, alpha blending) on a
 * 32-bit XRGB surface and compares it with test/golden/sdl1/<name>.bmp. SDL_gfx has separate
 * pixel code paths per surface depth, so a subset of the scenes is also rendered on 8, 16 and
 * 24 bpp surfaces (golden images <name>_<bpp>bpp.bmp). The goldens capture the behavior of the code
 * at the time they were generated; intentional changes must reference a finding.
 */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "gfxtest.h"

#include "SDL_thread.h"

#include "SDL_gfxPrimitives.h"

#define RED    255, 0, 0
#define GREEN  0, 255, 0
#define BLUE   0, 0, 255
#define WHITE  255, 255, 255
#define YELLOW 255, 255, 0

typedef void (*SceneFp)(SDL_Surface *);

/* Resets the global font state so that scenes do not influence each other. */
static void reset_font(void)
{
	gfxPrimitivesSetFontRotation(0);
	gfxPrimitivesSetFont(NULL, 0, 0);
}

/* Runs a scene on a fresh canvas and compares it with the golden image. */
static int run_golden(const char *name, SceneFp scene, int bpp)
{
	SDL_Surface *canvas = GfxTest_CreateCanvas(GFXTEST_CANVAS_W, GFXTEST_CANVAS_H, bpp);
	if (canvas == NULL) {
		return TEST_ABORTED;
	}
	scene(canvas);
	reset_font();
	GfxTest_CompareGolden(canvas, name);
	SDL_FreeSurface(canvas);
	return TEST_COMPLETED;
}

#define GOLDEN_TEST(name)                           \
	static int golden_##name(void *arg)             \
	{                                               \
		(void)arg;                                  \
		return run_golden(#name, scene_##name, 32); \
	}                                               \
	static const GfxTestCase golden_##name##_ref = {golden_##name, "golden_" #name, "Golden image: " #name, TEST_ENABLED};

/* --- Scenes ------------------------------------------------------------------------------- */

static void scene_pixel(SDL_Surface *s)
{
	int i;
	for (i = 0; i < 16; i++) {
		pixelRGBA(s, (Sint16)(4 + i * 3), 4, RED, 255);
		pixelRGBA(s, (Sint16)(4 + i * 3), 8, GREEN, (Uint8)(i * 16 + 15));
		pixelColor(s, (Sint16)(4 + i * 3), 12, 0x0000FFFF);
	}
	/* off-canvas pixels must be ignored */
	pixelRGBA(s, -1, -1, WHITE, 255);
	pixelRGBA(s, 64, 64, WHITE, 255);
	pixelRGBA(s, -32768, 32767, WHITE, 255);
	/* blending on a non-black background */
	boxRGBA(s, 8, 20, 55, 40, 40, 40, 160, 255);
	for (i = 0; i < 16; i++) {
		pixelRGBA(s, (Sint16)(10 + i * 3), 30, YELLOW, (Uint8)(i * 16 + 15));
	}
	/* blending a darker color over a brighter background */
	boxRGBA(s, 8, 44, 55, 60, 220, 200, 180, 255);
	for (i = 0; i < 16; i++) {
		pixelRGBA(s, (Sint16)(10 + i * 3), 52, 20, 40, 60, (Uint8)(i * 16 + 15));
	}
}

static void scene_hline_vline(SDL_Surface *s)
{
	hlineRGBA(s, 2, 61, 2, RED, 255);
	hlineRGBA(s, 61, 2, 5, GREEN, 255); /* reversed */
	hlineRGBA(s, 10, 10, 8, WHITE, 255); /* single pixel */
	hlineRGBA(s, -20, 100, 11, BLUE, 255); /* clipped both sides */
	hlineRGBA(s, -20, -5, 14, WHITE, 255); /* fully outside */
	hlineRGBA(s, 0, 63, 70, WHITE, 255); /* below canvas */
	hlineColor(s, 5, 40, 17, 0xFFFF00FF);
	vlineRGBA(s, 20, 20, 61, RED, 255);
	vlineRGBA(s, 23, 61, 20, GREEN, 255); /* reversed */
	vlineRGBA(s, 26, -10, 100, BLUE, 255); /* clipped */
	vlineColor(s, 29, 25, 45, 0x00FFFFFF);
	/* overlapping semi-transparent lines */
	hlineRGBA(s, 30, 60, 40, WHITE, 128);
	vlineRGBA(s, 45, 30, 60, WHITE, 128);
}

static void scene_rectangle(SDL_Surface *s)
{
	rectangleRGBA(s, 2, 2, 30, 20, RED, 255);
	rectangleRGBA(s, 60, 20, 34, 2, GREEN, 255); /* reversed */
	rectangleRGBA(s, 5, 25, 5, 40, WHITE, 255); /* degenerate: vertical line */
	rectangleRGBA(s, 10, 30, 25, 30, WHITE, 255); /* degenerate: horizontal line */
	rectangleRGBA(s, 12, 34, 12, 34, YELLOW, 255); /* degenerate: point */
	rectangleRGBA(s, -10, 45, 20, 80, BLUE, 255); /* clipped */
	rectangleColor(s, 30, 30, 60, 60, 0xFF00FFFF);
	rectangleRGBA(s, 35, 35, 55, 55, WHITE, 100);
}

static void scene_rounded_rectangle(SDL_Surface *s)
{
	roundedRectangleRGBA(s, 2, 2, 30, 20, 5, RED, 255);
	roundedRectangleRGBA(s, 60, 20, 34, 2, 3, GREEN, 255); /* reversed */
	roundedRectangleRGBA(s, 2, 24, 30, 40, 0, WHITE, 255); /* rad 0 = rectangle */
	roundedRectangleRGBA(s, 34, 24, 60, 40, 50, YELLOW, 255); /* rad larger than size */
	roundedRectangleRGBA(s, -10, 44, 20, 80, 6, BLUE, 255); /* clipped */
	roundedRectangleColor(s, 30, 44, 60, 60, 4, 0xFF00FFFF);
	roundedRectangleRGBA(s, 40, 48, 40, 55, 2, WHITE, 255); /* zero width */
}

static void scene_box(SDL_Surface *s)
{
	boxRGBA(s, 2, 2, 30, 20, RED, 255);
	boxRGBA(s, 60, 20, 34, 2, GREEN, 255); /* reversed */
	boxRGBA(s, 5, 25, 5, 40, WHITE, 255); /* degenerate */
	boxRGBA(s, -10, 45, 20, 80, BLUE, 255); /* clipped */
	boxColor(s, 30, 30, 60, 60, 0xFF00FFFF);
	boxRGBA(s, 20, 35, 50, 50, WHITE, 128); /* blended over red/magenta */
	boxRGBA(s, 8, 22, 26, 42, 0, 0, 64, 160); /* dark color blended over white/black */
}

static void scene_rounded_box(SDL_Surface *s)
{
	roundedBoxRGBA(s, 2, 2, 30, 20, 5, RED, 255);
	roundedBoxRGBA(s, 60, 20, 34, 2, 3, GREEN, 255); /* reversed */
	roundedBoxRGBA(s, 2, 24, 30, 40, 0, WHITE, 255); /* rad 0 = box */
	roundedBoxRGBA(s, 34, 24, 60, 40, 50, YELLOW, 255); /* rad larger than size */
	roundedBoxRGBA(s, -10, 44, 20, 80, 6, BLUE, 255); /* clipped */
	roundedBoxColor(s, 30, 44, 60, 60, 4, 0xFF00FFFF);
	roundedBoxRGBA(s, 36, 48, 54, 58, 3, WHITE, 128);
}

static void star(SDL_Surface *s, int aa)
{
	static const Sint16 ends[][2] = {{62, 32}, {62, 50}, {62, 62}, {50, 62}, {32, 62}, {14, 62}, {1, 62}, {1, 50},
		{1, 32}, {1, 14}, {1, 1}, {14, 1}, {32, 1}, {50, 1}, {62, 1}, {62, 14}};
	int i;
	for (i = 0; i < 16; i++) {
		Uint8 c = (Uint8)(80 + i * 10);
		if (aa) {
			aalineRGBA(s, 32, 32, ends[i][0], ends[i][1], c, 255, (Uint8)(255 - c), 255);
		} else {
			lineRGBA(s, 32, 32, ends[i][0], ends[i][1], c, 255, (Uint8)(255 - c), 255);
		}
	}
}

static void scene_line(SDL_Surface *s)
{
	star(s, 0);
	lineRGBA(s, -50, 10, 100, 20, RED, 255); /* clipped */
	lineRGBA(s, 10, 10, 10, 10, WHITE, 255); /* single point */
	lineColor(s, 5, 55, 25, 45, 0xFFFF00FF);
	lineRGBA(s, 40, 58, 60, 40, WHITE, 128);
}

static void scene_aaline(SDL_Surface *s)
{
	star(s, 1);
	aalineRGBA(s, -50, 10, 100, 20, RED, 255); /* clipped */
	aalineRGBA(s, 10, 10, 10, 10, WHITE, 255); /* single point */
	aalineColor(s, 5, 55, 25, 45, 0xFFFF00FF);
	aalineRGBA(s, 40, 58, 60, 40, WHITE, 128);
}

static void scene_thick_line(SDL_Surface *s)
{
	thickLineRGBA(s, 4, 4, 60, 4, 1, RED, 255);
	thickLineRGBA(s, 4, 10, 60, 10, 2, GREEN, 255);
	thickLineRGBA(s, 4, 18, 60, 18, 5, BLUE, 255);
	thickLineRGBA(s, 6, 26, 6, 60, 4, WHITE, 255); /* vertical */
	thickLineRGBA(s, 12, 28, 58, 60, 7, YELLOW, 255); /* diagonal */
	thickLineRGBA(s, 58, 28, 30, 44, 3, 255, 0, 255, 160); /* blended */
	thickLineRGBA(s, 20, 50, 20, 50, 6, WHITE, 255); /* zero length */
	thickLineColor(s, -20, 62, 80, 40, 3, 0x00FFFFFF); /* clipped */
}

static void scene_circle(SDL_Surface *s)
{
	circleRGBA(s, 32, 32, 28, RED, 255);
	circleRGBA(s, 32, 32, 20, GREEN, 255);
	circleRGBA(s, 10, 10, 0, WHITE, 255); /* rad 0 = pixel */
	circleRGBA(s, 16, 10, 1, WHITE, 255);
	circleRGBA(s, 24, 10, 2, WHITE, 255);
	circleRGBA(s, 0, 63, 12, BLUE, 255); /* clipped */
	circleColor(s, 40, 40, 8, 0xFFFF00FF);
	circleRGBA(s, 32, 32, 12, WHITE, 128);
}

static void scene_aacircle(SDL_Surface *s)
{
	aacircleRGBA(s, 32, 32, 28, RED, 255);
	aacircleRGBA(s, 32, 32, 20, GREEN, 255);
	aacircleRGBA(s, 10, 10, 0, WHITE, 255);
	aacircleRGBA(s, 16, 10, 1, WHITE, 255);
	aacircleRGBA(s, 24, 10, 2, WHITE, 255);
	aacircleRGBA(s, 0, 63, 12, BLUE, 255); /* clipped */
	aacircleColor(s, 40, 40, 8, 0xFFFF00FF);
	aacircleRGBA(s, 32, 32, 12, WHITE, 128);
}

static void scene_filled_circle(SDL_Surface *s)
{
	filledCircleRGBA(s, 20, 20, 16, RED, 255);
	filledCircleRGBA(s, 44, 20, 1, WHITE, 255);
	filledCircleRGBA(s, 50, 20, 0, WHITE, 255);
	filledCircleRGBA(s, 0, 63, 14, BLUE, 255); /* clipped */
	filledCircleColor(s, 44, 44, 14, 0x00FF00FF);
	filledCircleRGBA(s, 34, 34, 12, WHITE, 128); /* blended overlap */
}

static void scene_arc(SDL_Surface *s)
{
	arcRGBA(s, 16, 16, 12, 0, 90, RED, 255);
	arcRGBA(s, 48, 16, 12, 90, 0, GREEN, 255); /* wrap-around */
	arcRGBA(s, 16, 48, 12, -45, 45, BLUE, 255); /* negative start */
	arcRGBA(s, 48, 48, 12, 400, 500, YELLOW, 255); /* angles > 360 */
	arcRGBA(s, 48, 48, 6, 0, 360, WHITE, 255); /* full circle */
	arcRGBA(s, 16, 48, 4, 30, 30, WHITE, 255); /* empty range */
	arcColor(s, 32, 32, 30, 200, 340, 0xFF00FFFF);
}

static void scene_ellipse(SDL_Surface *s)
{
	ellipseRGBA(s, 32, 16, 28, 12, RED, 255);
	ellipseRGBA(s, 16, 44, 10, 18, GREEN, 255);
	ellipseRGBA(s, 40, 40, 0, 10, WHITE, 255); /* rx 0 */
	ellipseRGBA(s, 50, 40, 10, 0, WHITE, 255); /* ry 0 */
	ellipseRGBA(s, 63, 63, 20, 8, BLUE, 255); /* clipped */
	ellipseColor(s, 48, 50, 8, 4, 0xFFFF00FF);
}

static void scene_aaellipse(SDL_Surface *s)
{
	aaellipseRGBA(s, 32, 16, 28, 12, RED, 255);
	aaellipseRGBA(s, 16, 44, 10, 18, GREEN, 255);
	aaellipseRGBA(s, 40, 40, 0, 10, WHITE, 255);
	aaellipseRGBA(s, 50, 40, 10, 0, WHITE, 255);
	aaellipseRGBA(s, 63, 63, 20, 8, BLUE, 255);
	aaellipseColor(s, 48, 50, 8, 4, 0xFFFF00FF);
}

static void scene_filled_ellipse(SDL_Surface *s)
{
	filledEllipseRGBA(s, 32, 16, 28, 12, RED, 255);
	filledEllipseRGBA(s, 16, 44, 10, 18, GREEN, 255);
	filledEllipseRGBA(s, 63, 63, 20, 8, BLUE, 255);
	filledEllipseColor(s, 44, 46, 12, 6, 0xFFFF00FF);
	filledEllipseRGBA(s, 32, 32, 14, 20, WHITE, 100);
}

static void scene_pie(SDL_Surface *s)
{
	pieRGBA(s, 16, 16, 13, 0, 90, RED, 255);
	pieRGBA(s, 48, 16, 13, 90, 0, GREEN, 255);
	pieRGBA(s, 16, 48, 13, -45, 45, BLUE, 255);
	pieRGBA(s, 48, 48, 13, 400, 500, YELLOW, 255);
	pieColor(s, 32, 32, 6, 0, 359, 0xFFFFFFFF);
}

static void scene_filled_pie(SDL_Surface *s)
{
	filledPieRGBA(s, 16, 16, 13, 0, 90, RED, 255);
	filledPieRGBA(s, 48, 16, 13, 90, 0, GREEN, 255);
	filledPieRGBA(s, 16, 48, 13, -45, 45, BLUE, 255);
	filledPieRGBA(s, 48, 48, 13, 400, 500, YELLOW, 255);
	filledPieColor(s, 32, 32, 10, 30, 300, 0xFFFFFF80);
}

static void scene_trigon(SDL_Surface *s)
{
	trigonRGBA(s, 2, 2, 30, 2, 16, 28, RED, 255);
	aatrigonRGBA(s, 34, 2, 62, 2, 48, 28, GREEN, 255);
	filledTrigonRGBA(s, 2, 34, 30, 34, 16, 62, BLUE, 255);
	filledTrigonRGBA(s, 34, 62, 62, 62, 48, 34, YELLOW, 255); /* flipped winding */
	filledTrigonRGBA(s, 40, 40, 50, 50, 60, 60, WHITE, 255); /* collinear */
	trigonColor(s, -10, 30, 70, 30, 32, 70, 0xFF00FFFF); /* clipped */
	aatrigonColor(s, 10, 10, 20, 10, 15, 20, 0x00FFFFFF);
	filledTrigonColor(s, 20, 40, 44, 40, 32, 60, 0xFFFFFF80);
}

static const Sint16 concave_x[] = {4, 28, 16, 28, 4};
static const Sint16 concave_y[] = {4, 4, 16, 28, 28};
static const Sint16 star_x[] = {48, 52, 62, 54, 58, 48, 38, 42, 34, 44};
static const Sint16 star_y[] = {2, 12, 12, 18, 28, 22, 28, 18, 12, 12};
static const Sint16 bowtie_x[] = {4, 28, 4, 28};
static const Sint16 bowtie_y[] = {36, 60, 60, 36};
static const Sint16 clip_x[] = {40, 80, 50};
static const Sint16 clip_y[] = {40, 50, 80};

static void scene_polygon(SDL_Surface *s)
{
	polygonRGBA(s, concave_x, concave_y, 5, RED, 255);
	polygonRGBA(s, star_x, star_y, 10, GREEN, 255);
	polygonRGBA(s, bowtie_x, bowtie_y, 4, BLUE, 255);
	polygonColor(s, clip_x, clip_y, 3, 0xFFFF00FF);
}

static void scene_aapolygon(SDL_Surface *s)
{
	aapolygonRGBA(s, concave_x, concave_y, 5, RED, 255);
	aapolygonRGBA(s, star_x, star_y, 10, GREEN, 255);
	aapolygonRGBA(s, bowtie_x, bowtie_y, 4, BLUE, 255);
	aapolygonColor(s, clip_x, clip_y, 3, 0xFFFF00FF);
}

static void scene_filled_polygon(SDL_Surface *s)
{
	filledPolygonRGBA(s, concave_x, concave_y, 5, RED, 255);
	filledPolygonRGBA(s, star_x, star_y, 10, GREEN, 255);
	filledPolygonRGBA(s, bowtie_x, bowtie_y, 4, BLUE, 255);
	filledPolygonColor(s, clip_x, clip_y, 3, 0xFFFF00FF);
	filledPolygonRGBA(s, star_x, star_y, 10, WHITE, 100); /* blended over itself */
}

static void scene_textured_polygon(SDL_Surface *s)
{
	SDL_Surface *texture = GfxTest_LoadData("texture.bmp");
	if (texture == NULL) {
		return;
	}
	texturedPolygon(s, concave_x, concave_y, 5, texture, 0, 0);
	texturedPolygon(s, star_x, star_y, 10, texture, 10, 20);
	texturedPolygon(s, bowtie_x, bowtie_y, 4, texture, -5, -7);
	texturedPolygon(s, clip_x, clip_y, 3, texture, 0, 0);
	SDL_FreeSurface(texture);
}

static void scene_bezier(SDL_Surface *s)
{
	static const Sint16 bx[] = {2, 20, 44, 62};
	static const Sint16 by[] = {30, 2, 62, 30};
	static const Sint16 cx[] = {2, 32, 62};
	static const Sint16 cy[] = {62, 20, 62};
	bezierRGBA(s, bx, by, 4, 2, RED, 255);
	bezierRGBA(s, bx, by, 4, 20, GREEN, 255);
	bezierColor(s, cx, cy, 3, 10, 0x0000FFFF);
}

static void scene_text(SDL_Surface *s)
{
	stringRGBA(s, 0, 0, "SDL_gfx", WHITE, 255);
	stringRGBA(s, 0, 10, "!@#$%^&*", RED, 255);
	stringColor(s, 0, 20, "0123456789", 0x00FF00FF);
	characterRGBA(s, 0, 30, 'A', YELLOW, 255);
	characterRGBA(s, 10, 30, "\xE4"[0], YELLOW, 255); /* character > 127 */
	stringRGBA(s, -4, 40, "clip", BLUE, 255); /* clipped at the left border */
	stringRGBA(s, 40, 40, "clip", BLUE, 255); /* clipped at the right border */
	stringRGBA(s, 0, 52, "blend", WHITE, 128);
	gfxPrimitivesSetFontRotation(1);
	stringRGBA(s, 54, 10, "rot", 255, 0, 255, 255);
	gfxPrimitivesSetFontRotation(0);
}

/* Custom fonts loaded from the .fnt files in Fonts/ (1 and 2 bytes per glyph row) in all four rotations. */
static void scene_text_font(SDL_Surface *s)
{
	size_t size5x7 = 0, size9x15 = 0;
	void *font5x7 = GfxTest_ReadFile(gfxtest_options.font_dir, "5x7.fnt", &size5x7);
	void *font9x15 = GfxTest_ReadFile(gfxtest_options.font_dir, "9x15B.fnt", &size9x15);

	if (font5x7 && size5x7 == 256 * 7) {
		gfxPrimitivesSetFont(font5x7, 5, 7);
		stringRGBA(s, 1, 1, "5x7 Font", WHITE, 255);
		stringColor(s, 1, 9, "abc:XYZ", 0xFF8000FF);
		gfxPrimitivesSetFontRotation(1);
		stringRGBA(s, 62, 1, "r1", RED, 255);
		gfxPrimitivesSetFontRotation(2);
		stringRGBA(s, 50, 20, "r2", GREEN, 255);
		gfxPrimitivesSetFontRotation(3);
		stringRGBA(s, 2, 40, "r3", BLUE, 255);
		gfxPrimitivesSetFontRotation(0);
	}
	if (font9x15 && size9x15 == 256 * 2 * 15) {
		gfxPrimitivesSetFont(font9x15, 9, 15);
		stringRGBA(s, 12, 26, "Ag9", YELLOW, 255);
		stringRGBA(s, 12, 44, "W%", 0, 255, 255, 140);
		gfxPrimitivesSetFontRotation(1);
		stringRGBA(s, 46, 30, "Q", 255, 0, 255, 255);
	}
	reset_font();
	free(font5x7);
	free(font9x15);
}

static void scene_blend_overlap(SDL_Surface *s)
{
	/* Semi-transparent outlines and fills overlapping themselves: captures whether pixels are
	   blended more than once (e.g. at octant seams or polygon edges). */
	circleRGBA(s, 16, 16, 12, WHITE, 128);
	aacircleRGBA(s, 48, 16, 12, WHITE, 128);
	filledCircleRGBA(s, 16, 48, 12, WHITE, 128);
	ellipseRGBA(s, 48, 48, 12, 6, WHITE, 128);
	filledEllipseRGBA(s, 48, 48, 6, 12, WHITE, 128);
	rectangleRGBA(s, 30, 30, 34, 34, WHITE, 128);
	thickLineRGBA(s, 2, 62, 62, 2, 5, 255, 0, 0, 128);
}

GOLDEN_TEST(pixel)
GOLDEN_TEST(hline_vline)
GOLDEN_TEST(rectangle)
GOLDEN_TEST(rounded_rectangle)
GOLDEN_TEST(box)
GOLDEN_TEST(rounded_box)
GOLDEN_TEST(line)
GOLDEN_TEST(aaline)
GOLDEN_TEST(thick_line)
GOLDEN_TEST(circle)
GOLDEN_TEST(aacircle)
GOLDEN_TEST(filled_circle)
GOLDEN_TEST(arc)
GOLDEN_TEST(ellipse)
GOLDEN_TEST(aaellipse)
GOLDEN_TEST(filled_ellipse)
GOLDEN_TEST(pie)
GOLDEN_TEST(filled_pie)
GOLDEN_TEST(trigon)
GOLDEN_TEST(polygon)
GOLDEN_TEST(aapolygon)
GOLDEN_TEST(filled_polygon)
GOLDEN_TEST(textured_polygon)
GOLDEN_TEST(bezier)
GOLDEN_TEST(text)
GOLDEN_TEST(text_font)
GOLDEN_TEST(blend_overlap)

/* --- Other surface depths ------------------------------------------------------------------- */

typedef struct NamedScene {
	const char *name;
	SceneFp scene;
} NamedScene;

/* Scenes covering the per-depth code paths: pixel blending, h/v line and box fills, Bresenham
   lines, weighted (AA) pixels, arc octants, polygon fills, textured spans and glyph blits. */
static const NamedScene bpp_scenes[] = {
	{"pixel", scene_pixel},
	{"hline_vline", scene_hline_vline},
	{"box", scene_box},
	{"line", scene_line},
	{"aacircle", scene_aacircle},
	{"arc", scene_arc},
	{"filled_polygon", scene_filled_polygon},
	{"textured_polygon", scene_textured_polygon},
	{"text", scene_text},
	{"blend_overlap", scene_blend_overlap},
};

static int run_golden_bpp(int bpp)
{
	size_t i;
	char name[64];
	for (i = 0; i < sizeof(bpp_scenes) / sizeof(bpp_scenes[0]); i++) {
		snprintf(name, sizeof(name), "%s_%dbpp", bpp_scenes[i].name, bpp);
		if (run_golden(name, bpp_scenes[i].scene, bpp) != TEST_COMPLETED) {
			return TEST_ABORTED;
		}
	}
	return TEST_COMPLETED;
}

static int golden_8bpp(void *arg)
{
	(void)arg;
	return run_golden_bpp(8);
}

static int golden_16bpp(void *arg)
{
	(void)arg;
	return run_golden_bpp(16);
}

static int golden_24bpp(void *arg)
{
	(void)arg;
	return run_golden_bpp(24);
}

static const GfxTestCase golden_8bpp_ref = {golden_8bpp, "golden_8bpp", "Golden images on an 8 bpp (3-3-2 palette) surface", TEST_ENABLED};
static const GfxTestCase golden_16bpp_ref = {golden_16bpp, "golden_16bpp", "Golden images on a 16 bpp (RGB565) surface", TEST_ENABLED};
static const GfxTestCase golden_24bpp_ref = {golden_24bpp, "golden_24bpp", "Golden images on a 24 bpp surface", TEST_ENABLED};

/* --- API tests ------------------------------------------------------------------------------ */

/* Each ...Color function must draw exactly like its ...RGBA counterpart with the documented
   0xRRGGBBAA color layout. */
static int api_color_equals_rgba(void *arg)
{
	SDL_Surface *a, *b;
	const Uint32 color = 0x3C78B4C8;
	const Uint8 cr = (Uint8)(color >> 24), cg = (Uint8)(color >> 16), cb = (Uint8)(color >> 8), ca = (Uint8)color;
	int i, ok = 1;
	(void)arg;

	a = GfxTest_CreateCanvas(64, 64, 32);
	b = GfxTest_CreateCanvas(64, 64, 32);
	if (a == NULL || b == NULL) {
		SDL_FreeSurface(a);
		SDL_FreeSurface(b);
		return TEST_ABORTED;
	}
	for (i = 0; i < 25; i++) {
		GfxTest_ClearCanvas(a, 20, 20, 20);
		GfxTest_ClearCanvas(b, 20, 20, 20);
		switch (i) {
			case 0:
				pixelColor(a, 5, 5, color);
				pixelRGBA(b, 5, 5, cr, cg, cb, ca);
				break;
			case 1:
				hlineColor(a, 2, 50, 5, color);
				hlineRGBA(b, 2, 50, 5, cr, cg, cb, ca);
				break;
			case 2:
				vlineColor(a, 5, 2, 50, color);
				vlineRGBA(b, 5, 2, 50, cr, cg, cb, ca);
				break;
			case 3:
				rectangleColor(a, 2, 2, 50, 40, color);
				rectangleRGBA(b, 2, 2, 50, 40, cr, cg, cb, ca);
				break;
			case 4:
				roundedRectangleColor(a, 2, 2, 50, 40, 6, color);
				roundedRectangleRGBA(b, 2, 2, 50, 40, 6, cr, cg, cb, ca);
				break;
			case 5:
				boxColor(a, 2, 2, 50, 40, color);
				boxRGBA(b, 2, 2, 50, 40, cr, cg, cb, ca);
				break;
			case 6:
				roundedBoxColor(a, 2, 2, 50, 40, 6, color);
				roundedBoxRGBA(b, 2, 2, 50, 40, 6, cr, cg, cb, ca);
				break;
			case 7:
				lineColor(a, 2, 3, 60, 50, color);
				lineRGBA(b, 2, 3, 60, 50, cr, cg, cb, ca);
				break;
			case 8:
				aalineColor(a, 2, 3, 60, 50, color);
				aalineRGBA(b, 2, 3, 60, 50, cr, cg, cb, ca);
				break;
			case 9:
				thickLineColor(a, 2, 3, 60, 50, 4, color);
				thickLineRGBA(b, 2, 3, 60, 50, 4, cr, cg, cb, ca);
				break;
			case 10:
				circleColor(a, 32, 32, 20, color);
				circleRGBA(b, 32, 32, 20, cr, cg, cb, ca);
				break;
			case 11:
				arcColor(a, 32, 32, 20, 10, 200, color);
				arcRGBA(b, 32, 32, 20, 10, 200, cr, cg, cb, ca);
				break;
			case 12:
				aacircleColor(a, 32, 32, 20, color);
				aacircleRGBA(b, 32, 32, 20, cr, cg, cb, ca);
				break;
			case 13:
				filledCircleColor(a, 32, 32, 20, color);
				filledCircleRGBA(b, 32, 32, 20, cr, cg, cb, ca);
				break;
			case 14:
				ellipseColor(a, 32, 32, 20, 10, color);
				ellipseRGBA(b, 32, 32, 20, 10, cr, cg, cb, ca);
				break;
			case 15:
				aaellipseColor(a, 32, 32, 20, 10, color);
				aaellipseRGBA(b, 32, 32, 20, 10, cr, cg, cb, ca);
				break;
			case 16:
				filledEllipseColor(a, 32, 32, 20, 10, color);
				filledEllipseRGBA(b, 32, 32, 20, 10, cr, cg, cb, ca);
				break;
			case 17:
				pieColor(a, 32, 32, 20, 10, 200, color);
				pieRGBA(b, 32, 32, 20, 10, 200, cr, cg, cb, ca);
				break;
			case 18:
				filledPieColor(a, 32, 32, 20, 10, 200, color);
				filledPieRGBA(b, 32, 32, 20, 10, 200, cr, cg, cb, ca);
				break;
			case 19:
				trigonColor(a, 2, 2, 60, 10, 30, 60, color);
				trigonRGBA(b, 2, 2, 60, 10, 30, 60, cr, cg, cb, ca);
				break;
			case 20:
				aatrigonColor(a, 2, 2, 60, 10, 30, 60, color);
				aatrigonRGBA(b, 2, 2, 60, 10, 30, 60, cr, cg, cb, ca);
				break;
			case 21:
				filledTrigonColor(a, 2, 2, 60, 10, 30, 60, color);
				filledTrigonRGBA(b, 2, 2, 60, 10, 30, 60, cr, cg, cb, ca);
				break;
			case 22:
				polygonColor(a, star_x, star_y, 10, color);
				polygonRGBA(b, star_x, star_y, 10, cr, cg, cb, ca);
				aapolygonColor(a, concave_x, concave_y, 5, color);
				aapolygonRGBA(b, concave_x, concave_y, 5, cr, cg, cb, ca);
				break;
			case 23:
				filledPolygonColor(a, star_x, star_y, 10, color);
				filledPolygonRGBA(b, star_x, star_y, 10, cr, cg, cb, ca);
				bezierColor(a, concave_x, concave_y, 5, 8, color);
				bezierRGBA(b, concave_x, concave_y, 5, 8, cr, cg, cb, ca);
				break;
			case 24:
				stringColor(a, 2, 2, "Color", color);
				characterColor(a, 2, 20, 'X', color);
				stringRGBA(b, 2, 2, "Color", cr, cg, cb, ca);
				characterRGBA(b, 2, 20, 'X', cr, cg, cb, ca);
				break;
			default:
				break;
		}
		if (GfxTest_CompareSurfaces(a, b) != 0) {
			GfxTest_AssertCheck(0, "Color and RGBA variants differ for case %d", i);
			ok = 0;
		}
	}
	GfxTest_AssertCheck(ok, "All ...Color functions match their ...RGBA counterparts (0xRRGGBBAA)");
	SDL_FreeSurface(a);
	SDL_FreeSurface(b);
	return TEST_COMPLETED;
}

/* Documented error returns: -1 for invalid parameters. */
static int api_invalid_parameters(void *arg)
{
	SDL_Surface *c, *texture;
	static const Sint16 vx[] = {1, 10, 5};
	static const Sint16 vy[] = {1, 1, 10};
	(void)arg;

	c = GfxTest_CreateCanvas(32, 32, 32);
	if (c == NULL) {
		return TEST_ABORTED;
	}

	GfxTest_AssertCheck(polygonRGBA(c, vx, vy, 2, WHITE, 255) == -1, "polygonRGBA n=2 returns -1");
	GfxTest_AssertCheck(polygonRGBA(c, NULL, vy, 3, WHITE, 255) == -1, "polygonRGBA vx=NULL returns -1");
	GfxTest_AssertCheck(polygonRGBA(c, vx, NULL, 3, WHITE, 255) == -1, "polygonRGBA vy=NULL returns -1");
	GfxTest_AssertCheck(aapolygonRGBA(c, vx, vy, 2, WHITE, 255) == -1, "aapolygonRGBA n=2 returns -1");
	GfxTest_AssertCheck(aapolygonRGBA(c, NULL, vy, 3, WHITE, 255) == -1, "aapolygonRGBA vx=NULL returns -1");
	GfxTest_AssertCheck(aapolygonRGBA(c, vx, NULL, 3, WHITE, 255) == -1, "aapolygonRGBA vy=NULL returns -1");
	GfxTest_AssertCheck(filledPolygonRGBA(c, vx, vy, 2, WHITE, 255) == -1, "filledPolygonRGBA n=2 returns -1");
	GfxTest_AssertCheck(filledPolygonRGBA(c, NULL, vy, 3, WHITE, 255) == -1, "filledPolygonRGBA vx=NULL returns -1");
	GfxTest_AssertCheck(filledPolygonRGBA(c, vx, NULL, 3, WHITE, 255) == -1, "filledPolygonRGBA vy=NULL returns -1");
	GfxTest_AssertCheck(bezierRGBA(c, vx, vy, 2, 10, WHITE, 255) == -1, "bezierRGBA n=2 returns -1");
	GfxTest_AssertCheck(bezierRGBA(c, vx, vy, 3, 1, WHITE, 255) == -1, "bezierRGBA s=1 returns -1");
	GfxTest_AssertCheck(circleRGBA(c, 10, 10, -1, WHITE, 255) == -1, "circleRGBA rad<0 returns -1");
	GfxTest_AssertCheck(aacircleRGBA(c, 10, 10, -1, WHITE, 255) == -1, "aacircleRGBA rad<0 returns -1");
	GfxTest_AssertCheck(filledCircleRGBA(c, 10, 10, -1, WHITE, 255) == -1, "filledCircleRGBA rad<0 returns -1");
	GfxTest_AssertCheck(ellipseRGBA(c, 10, 10, -1, 5, WHITE, 255) == -1, "ellipseRGBA rx<0 returns -1");
	GfxTest_AssertCheck(aaellipseRGBA(c, 10, 10, 5, -1, WHITE, 255) == -1, "aaellipseRGBA ry<0 returns -1");
	GfxTest_AssertCheck(filledEllipseRGBA(c, 10, 10, -1, -1, WHITE, 255) == -1, "filledEllipseRGBA rx,ry<0 returns -1");
	GfxTest_AssertCheck(arcRGBA(c, 10, 10, -1, 0, 90, WHITE, 255) == -1, "arcRGBA rad<0 returns -1");
	GfxTest_AssertCheck(pieRGBA(c, 10, 10, -1, 0, 90, WHITE, 255) == -1, "pieRGBA rad<0 returns -1");
	GfxTest_AssertCheck(filledPieRGBA(c, 10, 10, -1, 0, 90, WHITE, 255) == -1, "filledPieRGBA rad<0 returns -1");
	GfxTest_AssertCheck(roundedBoxRGBA(c, 1, 1, 20, 20, -1, WHITE, 255) == -1, "roundedBoxRGBA rad<0 returns -1");
	GfxTest_AssertCheck(roundedRectangleRGBA(c, 1, 1, 20, 20, -1, WHITE, 255) == -1, "roundedRectangleRGBA rad<0 returns -1");
	GfxTest_AssertCheck(thickLineRGBA(c, 1, 1, 20, 20, 0, WHITE, 255) == -1, "thickLineRGBA width=0 returns -1");
	texture = SDL_CreateRGBSurface(SDL_SWSURFACE, 4, 4, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
	GfxTest_AssertCheck(texturedPolygon(c, vx, vy, 2, texture, 0, 0) == -1, "texturedPolygon n=2 returns -1");
	SDL_FreeSurface(texture);

	/* Nothing must have been drawn by the failing calls. */
	GfxTest_AssertCheck(GfxTest_CountPixelsNot(c, 0x000000) == 0, "Invalid calls did not draw");

	SDL_FreeSurface(c);
	return TEST_COMPLETED;
}

/* Drawing on a NULL surface must fail cleanly. Only these functions check for NULL. */
static int api_null_surface(void *arg)
{
	(void)arg;
	GfxTest_AssertCheck(rectangleRGBA(NULL, 1, 1, 5, 5, WHITE, 255) == -1, "rectangleRGBA(NULL) returns -1");
	GfxTest_AssertCheck(roundedRectangleRGBA(NULL, 1, 1, 9, 9, 2, WHITE, 255) == -1, "roundedRectangleRGBA(NULL) returns -1");
	GfxTest_AssertCheck(roundedBoxRGBA(NULL, 1, 1, 9, 9, 2, WHITE, 255) == -1, "roundedBoxRGBA(NULL) returns -1");
	GfxTest_AssertCheck(thickLineRGBA(NULL, 1, 1, 5, 9, 3, WHITE, 255) == -1, "thickLineRGBA(NULL) returns -1");
	return TEST_COMPLETED;
}

/* PRIM-008: all other primitives dereferenced a NULL surface instead of returning -1. */
static int api_null_surface_crash(void *arg)
{
	static const Sint16 vx[] = {1, 10, 5};
	static const Sint16 vy[] = {1, 1, 10};
	SDL_Surface *texture = GfxTest_CreateCanvas(4, 4, 32);
	(void)arg;
	GfxTest_AssertCheck(pixelRGBA(NULL, 1, 1, WHITE, 255) == -1, "pixelRGBA(NULL) returns -1");
	GfxTest_AssertCheck(hlineRGBA(NULL, 1, 5, 1, WHITE, 255) == -1, "hlineRGBA(NULL) returns -1");
	GfxTest_AssertCheck(vlineRGBA(NULL, 1, 1, 5, WHITE, 255) == -1, "vlineRGBA(NULL) returns -1");
	GfxTest_AssertCheck(boxRGBA(NULL, 1, 1, 5, 5, WHITE, 255) == -1, "boxRGBA(NULL) returns -1");
	GfxTest_AssertCheck(lineRGBA(NULL, 1, 1, 5, 5, WHITE, 255) == -1, "lineRGBA(NULL) returns -1");
	GfxTest_AssertCheck(aalineRGBA(NULL, 1, 1, 5, 9, WHITE, 255) == -1, "aalineRGBA(NULL) returns -1");
	GfxTest_AssertCheck(circleRGBA(NULL, 10, 10, 5, WHITE, 255) == -1, "circleRGBA(NULL) returns -1");
	GfxTest_AssertCheck(arcRGBA(NULL, 10, 10, 5, 0, 90, WHITE, 255) == -1, "arcRGBA(NULL) returns -1");
	GfxTest_AssertCheck(aacircleRGBA(NULL, 10, 10, 5, WHITE, 255) == -1, "aacircleRGBA(NULL) returns -1");
	GfxTest_AssertCheck(filledCircleRGBA(NULL, 10, 10, 5, WHITE, 255) == -1, "filledCircleRGBA(NULL) returns -1");
	GfxTest_AssertCheck(ellipseRGBA(NULL, 10, 10, 5, 3, WHITE, 255) == -1, "ellipseRGBA(NULL) returns -1");
	GfxTest_AssertCheck(aaellipseRGBA(NULL, 10, 10, 5, 3, WHITE, 255) == -1, "aaellipseRGBA(NULL) returns -1");
	GfxTest_AssertCheck(filledEllipseRGBA(NULL, 10, 10, 5, 3, WHITE, 255) == -1, "filledEllipseRGBA(NULL) returns -1");
	GfxTest_AssertCheck(pieRGBA(NULL, 10, 10, 5, 0, 90, WHITE, 255) == -1, "pieRGBA(NULL) returns -1");
	GfxTest_AssertCheck(filledPieRGBA(NULL, 10, 10, 5, 0, 90, WHITE, 255) == -1, "filledPieRGBA(NULL) returns -1");
	GfxTest_AssertCheck(trigonRGBA(NULL, 1, 1, 10, 1, 5, 10, WHITE, 255) == -1, "trigonRGBA(NULL) returns -1");
	GfxTest_AssertCheck(aatrigonRGBA(NULL, 1, 1, 10, 1, 5, 10, WHITE, 255) == -1, "aatrigonRGBA(NULL) returns -1");
	GfxTest_AssertCheck(filledTrigonRGBA(NULL, 1, 1, 10, 1, 5, 10, WHITE, 255) == -1, "filledTrigonRGBA(NULL) returns -1");
	GfxTest_AssertCheck(polygonRGBA(NULL, vx, vy, 3, WHITE, 255) == -1, "polygonRGBA(NULL) returns -1");
	GfxTest_AssertCheck(aapolygonRGBA(NULL, vx, vy, 3, WHITE, 255) == -1, "aapolygonRGBA(NULL) returns -1");
	GfxTest_AssertCheck(filledPolygonRGBA(NULL, vx, vy, 3, WHITE, 255) == -1, "filledPolygonRGBA(NULL) returns -1");
	GfxTest_AssertCheck(texturedPolygon(NULL, vx, vy, 3, texture, 0, 0) == -1, "texturedPolygon(NULL) returns -1");
	GfxTest_AssertCheck(bezierRGBA(NULL, vx, vy, 3, 4, WHITE, 255) == -1, "bezierRGBA(NULL) returns -1");
	GfxTest_AssertCheck(characterRGBA(NULL, 1, 1, 'A', WHITE, 255) == -1, "characterRGBA(NULL) returns -1");
	GfxTest_AssertCheck(stringRGBA(NULL, 1, 1, "A", WHITE, 255) == -1, "stringRGBA(NULL) returns -1");
	SDL_FreeSurface(texture);
	return TEST_COMPLETED;
}

/* PRIM-009: NULL vertex arrays, texture or string were dereferenced. */
static int api_null_arrays(void *arg)
{
	static const Sint16 vx[] = {1, 10, 5};
	static const Sint16 vy[] = {1, 1, 10};
	SDL_Surface *c = GfxTest_CreateCanvas(32, 32, 32);
	(void)arg;
	if (c == NULL) {
		return TEST_ABORTED;
	}
	GfxTest_AssertCheck(bezierRGBA(c, NULL, vy, 3, 4, WHITE, 255) == -1, "bezierRGBA vx=NULL returns -1");
	GfxTest_AssertCheck(bezierRGBA(c, vx, NULL, 3, 4, WHITE, 255) == -1, "bezierRGBA vy=NULL returns -1");
	GfxTest_AssertCheck(texturedPolygon(c, vx, vy, 3, NULL, 0, 0) == -1, "texturedPolygon texture=NULL returns -1");
	GfxTest_AssertCheck(texturedPolygon(c, NULL, vy, 3, c, 0, 0) == -1, "texturedPolygon vx=NULL returns -1");
	GfxTest_AssertCheck(stringRGBA(c, 1, 1, NULL, WHITE, 255) == -1, "stringRGBA s=NULL returns -1");
	SDL_FreeSurface(c);
	return TEST_COMPLETED;
}

/* Bounding box of the pixels that differ from black; returns the number of such pixels. */
static int drawn_bbox(SDL_Surface *s, int *x1, int *y1, int *x2, int *y2)
{
	int x, y, n = 0;
	*x1 = *y1 = 1 << 30;
	*x2 = *y2 = -1;
	for (y = 0; y < s->h; y++) {
		for (x = 0; x < s->w; x++) {
			if (GfxTest_GetRGB(s, x, y) != 0) {
				n++;
				*x1 = x < *x1 ? x : *x1;
				*y1 = y < *y1 ? y : *y1;
				*x2 = x > *x2 ? x : *x2;
				*y2 = y > *y2 ? y : *y2;
			}
		}
	}
	return n;
}

/* PRIM-010: a zero-length thick line ("thick point") of width w must be a
   w x w square centered on the point; thickLineColor draws boxColor(x-w/2, y-w/2, x+w, y+w). */
static int api_thick_point(void *arg)
{
	SDL_Surface *s = GfxTest_CreateCanvas(64, 64, 32);
	int x1, y1, x2, y2;
	(void)arg;
	if (s == NULL) {
		return TEST_ABORTED;
	}
	thickLineRGBA(s, 20, 20, 20, 20, 6, WHITE, 255);
	drawn_bbox(s, &x1, &y1, &x2, &y2);
	GfxTest_AssertCheck(x2 - x1 + 1 == 6 && y2 - y1 + 1 == 6, "Thick point of width 6 is 6x6 (drawn: %dx%d at %d,%d)", x2 - x1 + 1,
		y2 - y1 + 1, x1, y1);
	GfxTest_AssertCheck(x1 <= 20 && x2 >= 20 && y1 <= 20 && y2 >= 20 && (x1 + x2) / 2 >= 19 && (x1 + x2) / 2 <= 20,
		"Thick point is centered on (20,20) (drawn: %d..%d, %d..%d)", x1, x2, y1, y2);
	SDL_FreeSurface(s);
	return TEST_COMPLETED;
}

/* Largest deviation (in pixels) of the drawn edge of an ellipse with center (cx, cy) and radii (rx, ry) from the exact
   curve. horizontal: the right edge (brightest pixel of each row), else the bottom edge (brightest pixel of each column). */
static int ellipse_edge_error(SDL_Surface *s, int cx, int cy, int rx, int ry, int horizontal)
{
	int i, j, worst = 0;
	for (i = 0; i < 64; i++) {
		int best = -1;
		Uint32 bestv = 0;
		double d, expected;
		for (j = 0; j < 64; j++) {
			Uint32 v = GfxTest_GetRGB(s, horizontal ? j : i, horizontal ? i : j) & 0xFF;
			if (v >= bestv && v > 0) {
				bestv = v;
				best = j;
			}
		}
		d = horizontal ? (double)(i - cy) / ry : (double)(i - cx) / rx;
		expected = horizontal ? cx + rx * sqrt(1.0 - d * d) : cy + ry * sqrt(1.0 - d * d);
		worst = SDL_max(worst, best < 0 ? 64 : (int)fabs(best - expected));
	}
	return worst;
}

/* Ellipses with large radii keep their shape (PRIM-019: the 32-bit error terms of the anti-aliased ellipse overflowed). */
static int api_ellipse_large(void *arg)
{
	SDL_Surface *s = GfxTest_CreateCanvas(64, 64, 32);
	int k, err;
	(void)arg;
	if (s == NULL) {
		return TEST_ABORTED;
	}
	for (k = 0; k < 6; k++) {
		const int horizontal = k & 1;
		/* The visible edge passes through the canvas center: right end (horizontal) or bottom end of the ellipse */
		const int rx = 3000, ry = 1800, cx = horizontal ? 32 - rx : 32, cy = horizontal ? 32 : 32 - ry;
		GfxTest_ClearCanvas(s, 0, 0, 0);
		if (k < 2) {
			ellipseRGBA(s, (Sint16)cx, (Sint16)cy, (Sint16)rx, (Sint16)ry, WHITE, 255);
		} else if (k < 4) {
			aaellipseRGBA(s, (Sint16)cx, (Sint16)cy, (Sint16)rx, (Sint16)ry, WHITE, 255);
		} else {
			filledEllipseRGBA(s, (Sint16)cx, (Sint16)cy, (Sint16)rx, (Sint16)ry, WHITE, 255);
		}
		err = ellipse_edge_error(s, cx, cy, rx, ry, horizontal);
		GfxTest_AssertCheck(err <= 1, "%s, %s edge: largest deviation %d pixels", k < 2 ? "ellipse" : (k < 4 ? "aaellipse" : "filledEllipse"),
			horizontal ? "right" : "bottom", err);
	}
	SDL_FreeSurface(s);
	return TEST_COMPLETED;
}

/* PRIM-005: arcColor with end - start = 360 must draw the full circle;
   the angles were reduced modulo 360 to start == end and nothing was drawn. */
static int api_arc_full_circle(void *arg)
{
	SDL_Surface *a = GfxTest_CreateCanvas(64, 64, 32), *c = GfxTest_CreateCanvas(64, 64, 32);
	int na, nc, x1, y1, x2, y2;
	(void)arg;
	if (a == NULL || c == NULL) {
		SDL_FreeSurface(a);
		SDL_FreeSurface(c);
		return TEST_ABORTED;
	}
	arcRGBA(a, 32, 32, 20, 0, 360, WHITE, 255);
	circleRGBA(c, 32, 32, 20, WHITE, 255);
	na = drawn_bbox(a, &x1, &y1, &x2, &y2);
	nc = GfxTest_CountPixelsNot(c, 0);
	GfxTest_AssertCheck(na >= nc * 9 / 10 && x1 == 12 && x2 == 52 && y1 == 12 && y2 == 52,
		"arcRGBA(0..360) draws a full circle (%d pixels, circle: %d)", na, nc);
	SDL_FreeSurface(a);
	SDL_FreeSurface(c);
	return TEST_COMPLETED;
}

/* PRIM-011: a semi-transparent thick line must blend each pixel once
   (like pixelRGBA with the same alpha); thickLineColor runs _murphyWideline twice over the same
   pixels, so every pixel is blended twice. */
static int api_thick_line_blend_once(void *arg)
{
	SDL_Surface *s = GfxTest_CreateCanvas(64, 64, 32), *ref = GfxTest_CreateCanvas(1, 1, 32);
	Uint32 expected;
	int x, y, wrong = 0, drawn = 0;
	(void)arg;
	if (s == NULL || ref == NULL) {
		SDL_FreeSurface(s);
		SDL_FreeSurface(ref);
		return TEST_ABORTED;
	}
	pixelRGBA(ref, 0, 0, 255, 0, 255, 160);
	expected = GfxTest_GetRGB(ref, 0, 0);
	thickLineRGBA(s, 4, 10, 60, 50, 5, 255, 0, 255, 160);
	for (y = 0; y < 64; y++) {
		for (x = 0; x < 64; x++) {
			Uint32 p = GfxTest_GetRGB(s, x, y);
			if (p != 0) {
				drawn++;
				wrong += p != expected;
			}
		}
	}
	GfxTest_AssertCheck(drawn > 0 && wrong == 0, "Thick line pixels are blended once (0x%06x expected, %d of %d pixels differ)",
		(unsigned int)expected, wrong, drawn);
	SDL_FreeSurface(s);
	SDL_FreeSurface(ref);
	return TEST_COMPLETED;
}

/* --- Polygon fill ---------------------------------------------------------------------------- */

static SDL_Surface *create_solid_texture(void)
{
	SDL_Surface *s = SDL_CreateRGBSurface(SDL_SWSURFACE, 8, 8, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
	if (s != NULL) {
		SDL_FillRect(s, NULL, 0x00FFFFFF);
	}
	return s;
}

/* Polygons spanning the Sint16 range must not overflow the edge intersection math (PRIM-007);
   texturedPolygon returns 0 on success (PRIM-013), also when nothing is visible. */
static int api_polygon_large_coords(void *arg)
{
	static const Sint16 vx[] = {-32768, 32767, 0};
	static const Sint16 vy[] = {-32768, -32768, 32767};
	static const Sint16 ox[] = {100, 120, 110};
	static const Sint16 oy[] = {100, 100, 120};
	SDL_Surface *s = GfxTest_CreateCanvas(64, 64, 32), *texture = create_solid_texture();
	(void)arg;
	if (s == NULL || texture == NULL) {
		SDL_FreeSurface(s);
		SDL_FreeSurface(texture);
		return TEST_ABORTED;
	}
	GfxTest_AssertCheck(filledPolygonRGBA(s, vx, vy, 3, WHITE, 255) == 0, "filledPolygonRGBA returns 0");
	GfxTest_AssertCheck(GfxTest_CountPixelsNot(s, 0) == 64 * 64, "filled polygon covers the canvas (%d pixels)", GfxTest_CountPixelsNot(s, 0));
	GfxTest_ClearCanvas(s, 0, 0, 0);
	GfxTest_AssertCheck(texturedPolygon(s, vx, vy, 3, texture, 0, 0) == 0, "texturedPolygon returns 0 (PRIM-013)");
	GfxTest_AssertCheck(GfxTest_CountPixelsNot(s, 0) == 64 * 64, "textured polygon covers the canvas (%d pixels)", GfxTest_CountPixelsNot(s, 0));
	GfxTest_AssertCheck(texturedPolygon(s, ox, oy, 3, texture, 0, 0) == 0, "texturedPolygon outside the surface returns 0 (PRIM-013)");
	GfxTest_ClearCanvas(s, 0, 0, 0);
	/* PERF-001: only the rows inside the clip rectangle are scanned (took seconds before) */
	GfxTest_AssertCheck(filledPieRGBA(s, 32, 32, 25557, 10, 80, WHITE, 255) == 0, "filledPieRGBA with radius 25557 returns 0");
	GfxTest_AssertCheck(GfxTest_GetRGB(s, 40, 40) != 0, "huge pie covers the inside of its sector");
	SDL_FreeSurface(s);
	SDL_FreeSurface(texture);
	return TEST_COMPLETED;
}

static void make_star(Sint16 *vx, Sint16 *vy, int n, int cx, int cy, int r1, int r2)
{
	int i;
	for (i = 0; i < n; i++) {
		const double a = 2.0 * M_PI * i / n;
		const int r = (i & 1) ? r2 : r1;
		vx[i] = (Sint16)(cx + (int)floor(r * cos(a) + 0.5));
		vy[i] = (Sint16)(cy + (int)floor(r * sin(a) + 0.5));
	}
}

/* The caller-provided intersection buffer of the MT functions grows as needed (PRIM-006). */
static int api_polygon_mt_cache(void *arg)
{
	SDL_Surface *s = GfxTest_CreateCanvas(64, 64, 32), *texture = create_solid_texture();
	Sint16 vx[50], vy[50];
	int *ints = NULL;
	int allocated = 0;
	(void)arg;
	if (s == NULL || texture == NULL) {
		SDL_FreeSurface(s);
		SDL_FreeSurface(texture);
		return TEST_ABORTED;
	}
	make_star(vx, vy, 50, 32, 32, 30, 12);
	GfxTest_AssertCheck(filledPolygonRGBAMT(s, vx, vy, 3, WHITE, 255, &ints, &allocated) == 0, "MT fill n=3");
	GfxTest_AssertCheck(ints != NULL && allocated >= 3, "buffer allocated (%d)", allocated);
	GfxTest_AssertCheck(filledPolygonRGBAMT(s, vx, vy, 50, WHITE, 255, &ints, &allocated) == 0, "MT fill n=50");
	GfxTest_AssertCheck(allocated >= 50, "buffer grown (%d)", allocated);
	GfxTest_AssertCheck(texturedPolygonMT(s, vx, vy, 10, texture, 0, 0, &ints, &allocated) == 0, "MT textured n=10");
	GfxTest_AssertCheck(allocated >= 50, "buffer kept (%d)", allocated);
	free(ints);
	SDL_FreeSurface(s);
	SDL_FreeSurface(texture);
	return TEST_COMPLETED;
}

#define POLY_THREADS    4
#define POLY_ITERATIONS 300

static Uint32 polygon_workload(void)
{
	SDL_Surface *s = GfxTest_CreateCanvas(64, 64, 32);
	Sint16 vx[200], vy[200];
	Uint32 sum = 0;
	int i, n;
	if (s == NULL) {
		return 0;
	}
	for (i = 0; i < POLY_ITERATIONS; i++) {
		n = 4 + (i * 37) % 196;
		make_star(vx, vy, n, 32, 32, 30, 10 + i % 15);
		GfxTest_ClearCanvas(s, 0, 0, 0);
		filledPolygonRGBA(s, vx, vy, n, WHITE, 255);
		sum = sum * 31u + (Uint32)GfxTest_CountPixelsNot(s, 0);
	}
	SDL_FreeSurface(s);
	return sum;
}

static int SDLCALL polygon_thread(void *data)
{
	*(Uint32 *)data = polygon_workload();
	return 0;
}

/* filledPolygon without MT buffers must be thread-safe (PRIM-002). */
static int api_polygon_threads(void *arg)
{
	SDL_Thread *threads[POLY_THREADS];
	Uint32 sums[POLY_THREADS];
	Uint32 expected;
	int i;
	(void)arg;
	expected = polygon_workload();
	for (i = 0; i < POLY_THREADS; i++) {
		sums[i] = 0;
		threads[i] = SDL_CreateThread(polygon_thread, &sums[i]);
	}
	for (i = 0; i < POLY_THREADS; i++) {
		SDL_WaitThread(threads[i], NULL);
		GfxTest_AssertCheck(sums[i] == expected, "thread %d result %08x equals single-threaded %08x", i, (unsigned int)sums[i],
			(unsigned int)expected);
	}
	return TEST_COMPLETED;
}
/* Every pixel of a semi-transparent primitive is blended exactly once (no darker seams, corners or joins). */
static int blend_once(const int *cases, int ncases)
{
	SDL_Surface *s = GfxTest_CreateCanvas(64, 64, 32), *ref = GfxTest_CreateCanvas(1, 1, 32);
	Uint32 expected;
	int i, x, y, drawn, wrong;
	static const Sint16 px[] = {5, 58, 50, 30, 8};
	static const Sint16 py[] = {4, 10, 60, 30, 50};
	static const char *names[] = {"pixel", "hline", "vline", "rectangle", "roundedRectangle", "box", "roundedBox", "line", "circle", "arc",
		"ellipse", "filledCircle", "filledEllipse", "pie", "filledPie", "trigon", "filledTrigon", "polygon", "filledPolygon", "bezier",
		"thickLine"};
	int n;
	if (s == NULL || ref == NULL) {
		SDL_FreeSurface(s);
		SDL_FreeSurface(ref);
		return TEST_ABORTED;
	}
	pixelRGBA(ref, 0, 0, 255, 255, 255, 128);
	expected = GfxTest_GetRGB(ref, 0, 0);
	for (n = 0; n < ncases; n++) {
		i = cases[n];
		GfxTest_ClearCanvas(s, 0, 0, 0);
		switch (i) {
			case 0:
				pixelRGBA(s, 5, 5, WHITE, 128);
				break;
			case 1:
				hlineRGBA(s, 5, 50, 10, WHITE, 128);
				break;
			case 2:
				vlineRGBA(s, 10, 5, 50, WHITE, 128);
				break;
			case 3:
				rectangleRGBA(s, 5, 5, 50, 40, WHITE, 128);
				break;
			case 4:
				roundedRectangleRGBA(s, 5, 5, 50, 40, 8, WHITE, 128);
				break;
			case 5:
				boxRGBA(s, 5, 5, 50, 40, WHITE, 128);
				break;
			case 6:
				roundedBoxRGBA(s, 5, 5, 50, 40, 8, WHITE, 128);
				break;
			case 7:
				lineRGBA(s, 3, 7, 60, 50, WHITE, 128);
				break;
			case 8:
				circleRGBA(s, 32, 32, 20, WHITE, 128);
				break;
			case 9:
				arcRGBA(s, 32, 32, 20, 10, 300, WHITE, 128);
				break;
			case 10:
				ellipseRGBA(s, 32, 32, 28, 12, WHITE, 128);
				break;
			case 11:
				filledCircleRGBA(s, 32, 32, 20, WHITE, 128);
				break;
			case 12:
				filledEllipseRGBA(s, 32, 32, 28, 12, WHITE, 128);
				break;
			case 13:
				pieRGBA(s, 32, 32, 20, 30, 250, WHITE, 128);
				break;
			case 14:
				filledPieRGBA(s, 32, 32, 20, 30, 250, WHITE, 128);
				break;
			case 15:
				trigonRGBA(s, 5, 5, 60, 20, 20, 60, WHITE, 128);
				break;
			case 16:
				filledTrigonRGBA(s, 5, 5, 60, 20, 20, 60, WHITE, 128);
				break;
			case 17:
				polygonRGBA(s, px, py, 5, WHITE, 128);
				break;
			case 18:
				filledPolygonRGBA(s, px, py, 5, WHITE, 128);
				break;
			case 19:
				bezierRGBA(s, px, py, 5, 20, WHITE, 128);
				break;
			default:
				thickLineRGBA(s, 5, 10, 58, 50, 5, WHITE, 128);
				break;
		}
		drawn = wrong = 0;
		for (y = 0; y < 64; y++) {
			for (x = 0; x < 64; x++) {
				const Uint32 p = GfxTest_GetRGB(s, x, y);
				if (p != 0) {
					drawn++;
					if (p != expected && wrong++ < 4) {
						GfxTest_Log("%s: pixel (%d,%d) is 0x%06x", names[i], x, y, (unsigned int)p);
					}
				}
			}
		}
		GfxTest_AssertCheck(drawn > 0 && wrong == 0, "%s: every pixel blended once (%d of %d pixels differ)", names[i], wrong, drawn);
	}
	SDL_FreeSurface(s);
	SDL_FreeSurface(ref);
	return TEST_COMPLETED;
}

static int api_blend_once(void *arg)
{
	static const int cases[] = {0, 1, 2, 3, 5, 6, 7, 8, 9, 11, 12, 14, 16, 18, 20};
	(void)arg;
	return blend_once(cases, (int)(sizeof(cases) / sizeof(cases[0])));
}

/* Disabled (PRIM-016, wontfix: SDL_gfx is historic code): the outlines of roundedRectangle, ellipse, pie, trigon, polygon and
   bezier blend the pixels shared by their segments (vertices, joints) or produced twice by the ellipse
   approximation a second time. Fixed in SDL2_gfx. */
static int api_blend_once_outlines(void *arg)
{
	static const int cases[] = {4, 10, 13, 15, 17, 19};
	(void)arg;
	return blend_once(cases, (int)(sizeof(cases) / sizeof(cases[0])));
} /* Oversized custom fonts are rejected like a NULL font (size math stays in range). */
static int api_font_too_large(void *arg)
{
	static unsigned char dummy[16];
	SDL_Surface *a = GfxTest_CreateCanvas(16, 16, 32), *b = GfxTest_CreateCanvas(16, 16, 32);
	(void)arg;
	if (a == NULL || b == NULL) {
		SDL_FreeSurface(a);
		SDL_FreeSurface(b);
		return TEST_ABORTED;
	}
	gfxPrimitivesSetFont(dummy, 8, 0x01000000);
	characterRGBA(a, 4, 4, 'A', WHITE, 255);
	gfxPrimitivesSetFont(NULL, 0, 0);
	characterRGBA(b, 4, 4, 'A', WHITE, 255);
	GfxTest_AssertCheck(GfxTest_CompareSurfaces(a, b) == 0, "8 x 16M font falls back to the built-in font");
	SDL_FreeSurface(a);
	SDL_FreeSurface(b);
	return TEST_COMPLETED;
}
/* --- Clipping ------------------------------------------------------------------------------- */

#define CLIP_X     16
#define CLIP_Y     16
#define CLIP_W     32
#define CLIP_H     32
#define CLIP_CASES 26

static const char *clip_case_names[CLIP_CASES] = {
	"pixel", "hline", "vline", "rectangle", "roundedRectangle", "box", "roundedBox", "line", "aaline", "thickLine",
	"circle", "aacircle", "filledCircle", "arc", "ellipse", "aaellipse", "filledEllipse", "pie", "filledPie", "trigons",
	"polygon", "aapolygon", "filledPolygon", "texturedPolygon", "bezier", "text"};

/* Draws one primitive family with shapes that extend over the whole canvas and beyond. */
static void draw_clip_case(SDL_Surface *s, int i, Uint8 a, SDL_Surface *texture)
{
	static const Sint16 px[] = {-10, 70, 50, 30, 2};
	static const Sint16 py[] = {-5, 10, 70, 40, 60};
	int k;
	switch (i) {
		case 0:
			for (k = 0; k < 64 * 64; k++) pixelRGBA(s, (Sint16)(k % 64), (Sint16)(k / 64), WHITE, a);
			break;
		case 1:
			for (k = -2; k < 66; k++) hlineRGBA(s, -5, 70, (Sint16)k, WHITE, a);
			break;
		case 2:
			for (k = -2; k < 66; k++) vlineRGBA(s, (Sint16)k, -5, 70, WHITE, a);
			break;
		case 3:
			for (k = 0; k < 32; k += 3) rectangleRGBA(s, (Sint16)k, (Sint16)k, (Sint16)(63 - k), (Sint16)(63 - k), WHITE, a);
			break;
		case 4:
			for (k = 0; k < 32; k += 3) roundedRectangleRGBA(s, (Sint16)k, (Sint16)k, (Sint16)(63 - k), (Sint16)(63 - k), 6, WHITE, a);
			break;
		case 5:
			boxRGBA(s, -5, -5, 70, 70, WHITE, a);
			break;
		case 6:
			roundedBoxRGBA(s, 0, 0, 63, 63, 12, WHITE, a);
			break;
		case 7:
			for (k = 0; k < 64; k += 4) {
				lineRGBA(s, 32, 32, (Sint16)k, -3, WHITE, a);
				lineRGBA(s, 32, 32, -3, (Sint16)k, WHITE, a);
				lineRGBA(s, -10, (Sint16)k, 80, (Sint16)(63 - k), WHITE, a);
			}
			break;
		case 8:
			for (k = 0; k < 64; k += 4) {
				aalineRGBA(s, 32, 32, (Sint16)k, -3, WHITE, a);
				aalineRGBA(s, 32, 32, -3, (Sint16)k, WHITE, a);
				aalineRGBA(s, -10, (Sint16)k, 80, (Sint16)(63 - k), WHITE, a);
			}
			break;
		case 9:
			thickLineRGBA(s, -5, -5, 70, 70, 9, WHITE, a);
			thickLineRGBA(s, 0, 32, 63, 32, 7, WHITE, a);
			thickLineRGBA(s, 32, 0, 32, 63, 7, WHITE, a);
			thickLineRGBA(s, 20, 20, 20, 20, 30, WHITE, a); /* thick point */
			break;
		case 10:
			for (k = 4; k < 48; k += 4) circleRGBA(s, 32, 32, (Sint16)k, WHITE, a);
			break;
		case 11:
			for (k = 4; k < 48; k += 4) aacircleRGBA(s, 32, 32, (Sint16)k, WHITE, a);
			break;
		case 12:
			filledCircleRGBA(s, 32, 32, 40, WHITE, a);
			break;
		case 13:
			for (k = 4; k < 48; k += 4) arcRGBA(s, 32, 32, (Sint16)k, 10, 300, WHITE, a);
			break;
		case 14:
			for (k = 4; k < 48; k += 4) ellipseRGBA(s, 32, 32, (Sint16)k, (Sint16)(k / 2 + 3), WHITE, a);
			break;
		case 15:
			for (k = 4; k < 48; k += 4) aaellipseRGBA(s, 32, 32, (Sint16)k, (Sint16)(k / 2 + 3), WHITE, a);
			break;
		case 16:
			filledEllipseRGBA(s, 32, 32, 45, 30, WHITE, a);
			break;
		case 17:
			pieRGBA(s, 32, 32, 45, 20, 250, WHITE, a);
			break;
		case 18:
			filledPieRGBA(s, 32, 32, 45, 20, 250, WHITE, a);
			break;
		case 19:
			trigonRGBA(s, -10, -10, 80, 5, 20, 80, WHITE, a);
			aatrigonRGBA(s, 70, -10, 60, 75, -5, 30, WHITE, a);
			filledTrigonRGBA(s, -10, 60, 75, 70, 30, -8, WHITE, a);
			break;
		case 20:
			polygonRGBA(s, px, py, 5, WHITE, a);
			break;
		case 21:
			aapolygonRGBA(s, px, py, 5, WHITE, a);
			break;
		case 22:
			filledPolygonRGBA(s, px, py, 5, WHITE, a);
			break;
		case 23:
			if (texture) {
				texturedPolygon(s, px, py, 5, texture, 3, 5);
			}
			break;
		case 24: {
			static const Sint16 bx[] = {-10, 20, 50, 80};
			static const Sint16 by[] = {70, -40, 100, 0};
			bezierRGBA(s, bx, by, 4, 30, WHITE, a);
		} break;
		case 25:
			for (k = 0; k < 64; k += 9) stringRGBA(s, -6, (Sint16)k, "ABCDEFGHIJ", WHITE, a);
			break;
		default:
			break;
	}
}

/* Counts the pixels outside the clip rectangle that differ from the background. */
static int count_outside_clip(SDL_Surface *s)
{
	int x, y, n = 0;
	for (y = 0; y < s->h; y++) {
		for (x = 0; x < s->w; x++) {
			int inside = x >= CLIP_X && x < CLIP_X + CLIP_W && y >= CLIP_Y && y < CLIP_Y + CLIP_H;
			if (!inside && GfxTest_GetRGB(s, x, y) != 0) {
				n++;
			}
		}
	}
	return n;
}

static int run_clip_cases(const int *cases, int ncases)
{
	static const int depths[] = {8, 16, 24, 32};
	static const Uint8 alphas[] = {255, 128};
	SDL_Surface *texture = GfxTest_LoadData("texture.bmp");
	int d, c, k;

	for (d = 0; d < 4; d++) {
		SDL_Surface *s = GfxTest_CreateCanvas(64, 64, depths[d]);
		if (s == NULL) {
			SDL_FreeSurface(texture);
			return TEST_ABORTED;
		}
		for (c = 0; c < ncases; c++) {
			for (k = 0; k < 2; k++) {
				SDL_Rect clip = {CLIP_X, CLIP_Y, CLIP_W, CLIP_H};
				int outside, inside;
				GfxTest_ClearCanvas(s, 0, 0, 0);
				SDL_SetClipRect(s, &clip);
				draw_clip_case(s, cases[c], alphas[k], texture);
				SDL_SetClipRect(s, NULL);
				outside = count_outside_clip(s);
				inside = GfxTest_CountPixelsNot(s, 0) - outside;
				GfxTest_AssertCheck(outside == 0 && inside > 0,
					"%s (%d bpp, alpha %d) draws only inside the clip rectangle (%d pixels inside, %d outside)",
					clip_case_names[cases[c]], depths[d], alphas[k], inside, outside);
			}
		}
		SDL_FreeSurface(s);
	}
	reset_font();
	SDL_FreeSurface(texture);
	return TEST_COMPLETED;
}

static int api_clipping(void *arg)
{
	int cases[CLIP_CASES], i;
	(void)arg;
	for (i = 0; i < CLIP_CASES; i++) {
		cases[i] = i;
	}
	return run_clip_cases(cases, CLIP_CASES);
}

static const GfxTestCase api_color_ref = {api_color_equals_rgba, "api_color_equals_rgba", "...Color (0xRRGGBBAA) == ...RGBA", TEST_ENABLED};
static const GfxTestCase api_invalid_ref = {api_invalid_parameters, "api_invalid_parameters", "Invalid parameters return -1", TEST_ENABLED};
static const GfxTestCase api_null_ref = {api_null_surface, "api_null_surface", "NULL surface returns -1", TEST_ENABLED};
static const GfxTestCase api_null_crash_ref = {api_null_surface_crash, "api_null_surface_crash", "NULL surface returns -1 for all primitives (PRIM-008)", TEST_ENABLED};
static const GfxTestCase api_null_arrays_ref = {api_null_arrays, "api_null_arrays", "NULL vertex arrays/texture/string return -1 (PRIM-009)", TEST_ENABLED};
static const GfxTestCase api_ellipse_large_ref = {api_ellipse_large, "api_ellipse_large", "Ellipses with large radii (PRIM-019)", TEST_ENABLED};
static const GfxTestCase api_thick_point_ref = {api_thick_point, "api_thick_point", "Zero-length thick line is a centered w x w square (PRIM-010)", TEST_ENABLED};
static const GfxTestCase api_arc_full_ref = {api_arc_full_circle, "api_arc_full_circle", "arc 0..360 draws a full circle (PRIM-005)", TEST_ENABLED};
static const GfxTestCase api_thick_blend_ref = {api_thick_line_blend_once, "api_thick_line_blend_once", "Semi-transparent thick line blends each pixel once (PRIM-011)", TEST_ENABLED};
static const GfxTestCase api_clip_ref = {api_clipping, "api_clipping", "Primitives honor SDL_SetClipRect", TEST_ENABLED};

static const GfxTestCase api_poly_large_ref = {api_polygon_large_coords, "api_polygon_large_coords", "Polygon fill with large coordinates (PRIM-007, PRIM-013, PERF-001)", TEST_ENABLED};
static const GfxTestCase api_poly_mt_ref = {api_polygon_mt_cache, "api_polygon_mt_cache", "MT polygon buffer (PRIM-006)", TEST_ENABLED};
static const GfxTestCase api_poly_threads_ref = {api_polygon_threads, "api_polygon_threads", "Polygon fill from several threads (PRIM-002)", TEST_ENABLED};

static const GfxTestCase api_blend_once_ref = {api_blend_once, "api_blend_once", "Semi-transparent primitives blend each pixel once (PRIM-016)", TEST_ENABLED};
static const GfxTestCase api_blend_outlines_ref = {api_blend_once_outlines, "api_blend_once_outlines", "Outline primitives blend shared pixels once (PRIM-016)", TEST_DISABLED};

static const GfxTestCase api_font_large_ref = {api_font_too_large, "api_font_too_large", "Oversized custom font", TEST_ENABLED};

static const GfxTestCase *primitivesTests[] = {
	&golden_pixel_ref, &golden_hline_vline_ref, &golden_rectangle_ref, &golden_rounded_rectangle_ref, &golden_box_ref,
	&golden_rounded_box_ref, &golden_line_ref, &golden_aaline_ref, &golden_thick_line_ref, &golden_circle_ref,
	&golden_aacircle_ref, &golden_filled_circle_ref, &golden_arc_ref, &golden_ellipse_ref, &golden_aaellipse_ref,
	&golden_filled_ellipse_ref, &golden_pie_ref, &golden_filled_pie_ref, &golden_trigon_ref, &golden_polygon_ref,
	&golden_aapolygon_ref, &golden_filled_polygon_ref, &golden_textured_polygon_ref, &golden_bezier_ref, &golden_text_ref,
	&golden_text_font_ref, &golden_blend_overlap_ref, &golden_8bpp_ref, &golden_16bpp_ref, &golden_24bpp_ref,
	&api_color_ref, &api_invalid_ref, &api_null_ref, &api_null_crash_ref, &api_null_arrays_ref, &api_clip_ref,
	&api_thick_point_ref, &api_ellipse_large_ref, &api_arc_full_ref, &api_thick_blend_ref, &api_poly_large_ref, &api_poly_mt_ref, &api_poly_threads_ref, &api_blend_once_ref, &api_blend_outlines_ref, &api_font_large_ref, NULL};

const GfxTestSuite primitivesTestSuite = {"Primitives", NULL, primitivesTests, NULL};
