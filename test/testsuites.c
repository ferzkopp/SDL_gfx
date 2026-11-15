/*
 * Test driver for the SDL_gfx automated tests.
 *
 *   gfxtests [--filter <suite|test>] [--golden-dir <dir>] [--data-dir <dir>] [--font-dir <dir>]
 *            [--output-dir <dir>] [--generate] [--run-disabled] [--help]
 *
 * --generate writes the golden images / checksums from the current code instead of comparing.
 * --run-disabled also runs the disabled test cases (known bugs, see the finding IDs in their
 * descriptions).
 */
#include <stdio.h>
#include <string.h>

#include "gfxtest.h"

extern const GfxTestSuite primitivesTestSuite;
extern const GfxTestSuite rotozoomTestSuite;
extern const GfxTestSuite imageFilterTestSuite;
extern const GfxTestSuite framerateTestSuite;
extern const GfxTestSuite framerateTimingTestSuite;
extern const GfxTestSuite blitFuncTestSuite;

static const GfxTestSuite *testSuites[] = {
	&primitivesTestSuite,
	&rotozoomTestSuite,
	&imageFilterTestSuite,
	&framerateTestSuite,
	&framerateTimingTestSuite,
	&blitFuncTestSuite,
	NULL};

static void usage(const char *argv0)
{
	int s, t;
	printf("Usage: %s [--filter <suite|test>] [--golden-dir <dir>] [--data-dir <dir>] [--font-dir <dir>] "
		   "[--output-dir <dir>] [--generate] [--run-disabled] [--help]\n\nSuites and tests:\n",
		argv0);
	for (s = 0; testSuites[s]; s++) {
		printf("  %s\n", testSuites[s]->name);
		for (t = 0; testSuites[s]->testCases[t]; t++) {
			const GfxTestCase *tc = testSuites[s]->testCases[t];
			printf("    %s%s - %s\n", tc->name, tc->enabled ? "" : " (disabled)", tc->description);
		}
	}
	fflush(stdout);
}

int main(int argc, char *argv[])
{
	const char *filter = NULL;
	int i, result, run_disabled = 0;

	for (i = 1; i < argc; i++) {
		const char *a = argv[i];
		const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
		if (strcmp(a, "--generate") == 0) {
			gfxtest_options.generate = 1;
		} else if (strcmp(a, "--run-disabled") == 0) {
			run_disabled = 1;
		} else if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
			usage(argv[0]);
			return 0;
		} else if (v && strcmp(a, "--filter") == 0) {
			filter = v;
			i++;
		} else if (v && strcmp(a, "--golden-dir") == 0) {
			gfxtest_options.golden_dir = v;
			i++;
		} else if (v && strcmp(a, "--data-dir") == 0) {
			gfxtest_options.data_dir = v;
			i++;
		} else if (v && strcmp(a, "--font-dir") == 0) {
			gfxtest_options.font_dir = v;
			i++;
		} else if (v && strcmp(a, "--output-dir") == 0) {
			gfxtest_options.output_dir = v;
			i++;
		} else {
			usage(argv[0]);
			return 2;
		}
	}

	/* Headless: the tests only draw on software surfaces; the timer is needed by the framerate tests. */
	if (SDL_Init(SDL_INIT_TIMER) < 0) {
		printf("SDL_Init failed: %s\n", SDL_GetError());
		return 1;
	}

	result = GfxTest_RunSuites(testSuites, filter, run_disabled);

	SDL_Quit();
	return result;
}
