#include "effect.h"

#include <stdio.h>
#include <stdlib.h>

// Render the Control Center artwork with the actual effect, without a display.
int main(int argc, char **argv)
{
    SDL_Surface *frame = SDL_CreateSurface(416, 234, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *renderer = frame ? SDL_CreateSoftwareRenderer(frame) : NULL;
    SDL_Texture *texture = renderer ? effect_create(renderer) : NULL;
    if (!texture || !effect_draw(renderer, texture, argc > 1 ? atof(argv[1]) : 3.0)
        || !SDL_RenderPresent(renderer)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }
    int lit = 0, dark = 0;
    for (int y = 0; y < frame->h; ++y) {
        Uint8 *row = (Uint8 *)frame->pixels + y * frame->pitch;
        for (int x = 0; x < frame->w; ++x) {
            int value = row[4*x] + row[4*x+1] + row[4*x+2];
            lit += value > 120;
            dark += value < 360;
        }
    }
    bool ok = lit > 100 && dark > 100;
    if (argc > 2)
        ok = ok && SDL_SaveBMP(frame, argv[2]);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(frame);
    return ok ? 0 : 1;
}
