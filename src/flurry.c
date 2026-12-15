#include "effect.h"

#include <math.h>

enum { WIDTH = 512, STREAMS = 4, LAYERS = 3, STEPS = 240 };
const char effect_title[] = "Plasma";

static float bell(float x)
{
    return expf(-x * x);
}

// One cross-section, stretched along each strip. The broad glow and the
// fine threads cost the same number of triangles at any output resolution.
SDL_Texture *effect_create(SDL_Renderer *renderer)
{
    Uint8 pixels[WIDTH][4];
    for (int i = 0; i < WIDTH; ++i) {
        float x = (2.0f * i + 1) / WIDTH - 1;
        float light = 0.14f * bell(2.4f * x) + 0.27f * bell(6 * x);
        for (int j = -6; j <= 6; ++j) {
            float center = 0.084f * j + 0.02f * sinf(17 * j);
            light += 0.5f * bell(3 * center) * bell((x - center) * 65);
        }
        pixels[i][0] = pixels[i][1] = pixels[i][2] = 255;
        pixels[i][3] = (Uint8)(255 * light);
    }
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                            SDL_TEXTUREACCESS_STATIC, WIDTH, 1);
    if (texture && (!SDL_UpdateTexture(texture, NULL, pixels, sizeof pixels) ||
                    !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_ADD) ||
                    !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR))) {
        SDL_DestroyTexture(texture);
        return NULL;
    }
    return texture;
}

static float channel(float angle)
{
    float c = 0.5f + 0.5f * cosf(angle);
    return 0.045f + 0.955f * c * c;
}

bool effect_draw(SDL_Renderer *renderer, SDL_Texture *texture, double time)
{
    int w, h;
    if (!SDL_GetRenderOutputSize(renderer, &w, &h) ||
        !SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) || !SDL_RenderClear(renderer))
        return false;

    SDL_Vertex vertices[LAYERS][(STEPS + 1) * 2];
    int indices[STEPS * 6];
    for (int i = 0; i < STEPS; ++i) {
        int v = i * 2;
        int quad[] = {v, v + 1, v + 2, v + 2, v + 1, v + 3};
        SDL_memcpy(indices + i * 6, quad, sizeof quad);
    }

    for (int s = 0; s < STREAMS; ++s) {
        double phase = s * 1.570796327;
        for (int i = 0; i <= STEPS; ++i) {
            // Sample past positions analytically, so trails are independent
            // of frame rate and already fully formed on the first frame.
            float age = (float)i / STEPS;
            double t = time - age * 7.2;
            double a = 0.73 * t + phase;
            double b = 1.12 * t + phase * 3;
            float x = w * (0.5 + 0.295 * sin(a) + 0.117 * cos(b * 1.43));
            float y = h * (0.5 + 0.260 * sin(b) + 0.134 * cos(a * 2.37));
            double twist = 2.3 * t + phase + 1.8 * sin(a + time * 0.37);
            float radius = h * (0.009f + 0.22f * sqrtf(age)) * (1 + 0.24 * cos(b));
            float dx = radius * cos(twist);
            float dy = radius * sin(twist);
            float hue = fmod(0.29 * t + phase + 0.64 * sin(b), 2 * SDL_PI_D);
            float fade = (1 - age) * (1 - age) * fminf(1, age * 105);
            float offset = 0.45 * sin(phase + 0.9 * time + age * 11.5);
            for (int layer = 0; layer < LAYERS; ++layer) {
                SDL_FColor color = {channel(hue), channel(hue - 2.094f),
                                    channel(hue + 2.094f), fade};
                vertices[layer][2 * i] = (SDL_Vertex){{x - dx, y - dy}, color, {0, 0}};
                vertices[layer][2 * i + 1] = (SDL_Vertex){{x + dx, y + dy}, color, {1, 0}};
                // Peel off thinner, twisting veils from the main plume.
                hue += 0.35f;
                x -= offset * dy;
                y += offset * dx;
                float u = 0.52f * dx - 0.46f * dy;
                dy = 0.46f * dx + 0.52f * dy;
                dx = u;
            }
        }
        for (int layer = 0; layer < LAYERS; ++layer)
            if (!SDL_RenderGeometry(renderer, texture, vertices[layer], SDL_arraysize(vertices[layer]),
                                    indices, SDL_arraysize(indices)))
                return false;
    }
    return true;
}
