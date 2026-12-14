#include "flurry.h"

#include <stdio.h>
#include <stdlib.h>

// Exercise the portable rendering path without a display or GPU.
int main(int argc, char **argv)
{
    SDL_Surface *frame = SDL_CreateSurface(1280, 720, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *renderer = frame ? SDL_CreateSoftwareRenderer(frame) : NULL;
    SDL_Texture *texture = renderer ? flurry_texture(renderer) : NULL;
    if (!texture || !flurry_draw(renderer, texture, argc > 1 ? atof(argv[1]) : 3.0)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }
    int lit = 0;
    for (int y = 0; y < frame->h; ++y) {
        Uint8 *row = (Uint8 *)frame->pixels + y * frame->pitch;
        for (int x = 0; x < frame->w; ++x)
            lit += row[4*x] + row[4*x+1] + row[4*x+2] > 30;
    }
    bool ok = lit > 1000 && lit < frame->w * frame->h / 2;
    if (argc > 2)
        ok = ok && SDL_SaveBMP(frame, argv[2]);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(frame);
    return ok ? 0 : 1;
}
