#pragma once

#include <SDL3/SDL.h>

// Each saver links one effect. The shared window loop owns the texture.
extern const char effect_title[];
SDL_Texture *effect_create(SDL_Renderer *renderer);
bool effect_draw(SDL_Renderer *renderer, SDL_Texture *texture, double time);
