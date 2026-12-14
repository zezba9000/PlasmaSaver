#pragma once

#include <SDL3/SDL.h>

SDL_Texture *flurry_texture(SDL_Renderer *renderer);
bool flurry_draw(SDL_Renderer *renderer, SDL_Texture *texture, double time);
