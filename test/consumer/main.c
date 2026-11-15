/* Minimal consumer of an installed SDL_gfx: verifies headers, linking and a basic draw call. */
#include <stdio.h>

#include "SDL.h"
#include "SDL_framerate.h"
#include "SDL_gfxBlitFunc.h"
#include "SDL_gfxPrimitives.h"
#include "SDL_imageFilter.h"
#include "SDL_rotozoom.h"

int main(int argc, char *argv[])
{
    SDL_Surface *surface;
    Uint32 pixel;
    int result = 1;

    (void)argc;
    (void)argv;

    surface = SDL_CreateRGBSurface(SDL_SWSURFACE, 8, 8, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
    if (surface == NULL) {
        fprintf(stderr, "SDL_CreateRGBSurface: %s\n", SDL_GetError());
        return 1;
    }

    if (pixelRGBA(surface, 3, 4, 255, 0, 0, 255) == 0) {
        pixel = ((Uint32 *)surface->pixels)[4 * (surface->pitch / 4) + 3];
        if (pixel == 0x00FF0000u) {
            result = 0;
        } else {
            fprintf(stderr, "unexpected pixel value 0x%08x\n", (unsigned int)pixel);
        }
    }

    SDL_FreeSurface(surface);
    printf("SDL_gfx %d.%d.%d consumer: %s\n", SDL_GFXPRIMITIVES_MAJOR, SDL_GFXPRIMITIVES_MINOR,
           SDL_GFXPRIMITIVES_MICRO, result == 0 ? "OK" : "FAILED");
    return result;
}
