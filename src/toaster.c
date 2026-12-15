#include "effect.h"

#include <math.h>

const char effect_title[] = "Toaster";

// The two rows of hot elements, lever, and feet stay fixed while the bread
// and the pair of wings move independently.
static const char *const body[] = {
    "........##########################",
    "......##WWWWWWWWWWWWWWWWWWWWWWWWWW##",
    ".....#WVVVVVVVVVVVVVVVVVVVVVVVVVVVVW#",
    "....#WVVD########################DVVW#",
    "...#WVVDBrrrrrrrrrrrrrrrrrrrrrrrrBDVV#",
    "...#WVVVWWWWWWWWWWWWWWWWWWWWWWWWWWVVV#",
    "..#WVVD#########################DVVVA#",
    "..#WVDByryryryryryryryryryryryrBDVVVA#",
    "..#WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWVA#",
    ".#WVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVA#",
    ".#VAADDAAVWWVWWVVVVVVVVVVVVVVVVVAAALD#",
    ".#VAL##LAVWWVVVVVVVVVVVVVVVVVVVVAAALD#",
    ".#VAL##LAVWVVVVVVVVVVVVVVVVVVVVVAAALD#",
    ".#VAL##LAVVAAAAAAAAAAAAAAAAAAAAAALLLD#",
    ".#VAL##LAVAAAAA##AAAAAAA##AAAAAALLLLD#",
    ".#VAL##LAVAAAAAW#AAAAAAAW#AAAAAALLLLD#",
    "######BLAVAAAAA##AAAAAAA##AAAAAALLLLD#",
    "#pprrr#LAVAAAppAAAAAAAAAAAppAAALLLLLD#",
    "#rrrrr#LAVAAAAAAAA#AAA#AAAAAAALLLLLLD#",
    ".#####DLAVAAAAAAAAA###AAAAAAALLLLLLLD#",
    ".#ALLDDLAVAAAAAALLLLLLLLLLLLLLLLLLLDB#",
    ".#ALLLLLAALLLLLLLLLLLLLLLLLLLLLLLLDDB#",
    ".#DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDBB#",
    ".#BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB#",
    "..##################################",
    "....#DDDB#...................#DDDB#",
    "....#####....................#####",
};

static const char *const wing[] = {
    "......................####",
    "...................###WWW#",
    "...............####WWWWWV#",
    "..........#####WWWWWWWWV#",
    "......####WWWWWWWWWWWVV#",
    "....##WWWWWWWWWWWWWVVV#",
    "...#WWWWWWWWWWWWVVVLL###",
    "..#WWWWWWWWWWWVVLLWWWWV#",
    ".#WWWWWWWWWWWWWWWWWWVV#",
    ".#WWWWWWWWWWWWWWWWVVL#",
    "#WWWWWWWWWWWWWWVVLL##",
    "#WWWWWWWWWWWVVLLWWWV#",
    "#VWWWWWWWWWWWWWWWVV#",
    ".#VWWWWWWWWWWWWVVL#",
    "..#VVWWWWWWWVVVLL#",
    "...#LVVVVVVVLL###",
    "....##########",
};

static const char *const bread[] = {
    ".....#########",
    "...##ooooooooo##",
    "..#oyyyyyyyyyyyo#",
    ".#oyycccccccccyyo#",
    "#oyccCCCCCCCCcccyo#",
    "#oycCCccccccccccyo#",
    "#oycCcccctccccccyo#",
    "#oyccccccccccctcyo#",
    ".#oycctccccccccyo#",
    "..#ycccccccccccys#",
    "..#ycccccccccccys#",
    "..#ycctccccctccys#",
    "..#ycccccccccccys#",
    "..#yccccctcccccys#",
    "..#yccctccccctcys#",
    "..#oycccccccccyos#",
    "..#oyyyyyyyyyyyos#",
    "...#ooooooooooos#",
    "....############",
};

static const char *const butter[] = {
    "..yyyy.",
    ".yWWWWy",
    "yWYYYYy",
    "yYYYYYo",
    ".yYYYoo",
    "..ooo..",
};

static const char *const sparkle[] = {
    "...V...", "...W...", "..VWV..", "VWWWWWV", "..VWV..", "...W...", "...V...",
};

enum { WIDTH = 96, HEIGHT = 64 };
static const SDL_FRect shell = {0, 0, 38, 27}, feather = {40, 0, 26, 17},
                       slice = {68, 0, 19, 19}, toast = {68, 20, 19, 19},
                       star = {0, 30, 7, 7};

static void stamp(Uint32 *pixels, int x, int y, const char *const *rows, int n)
{
    static const Uint32 ink[128] = {
        ['#'] = 0xff17142f, ['B'] = 0xff343060, ['D'] = 0xff515686,
        ['L'] = 0xff849bca, ['A'] = 0xffa9cfee, ['V'] = 0xffdcf6ff,
        ['W'] = 0xffffffff, ['p'] = 0xffff9a93, ['r'] = 0xffff4d54,
        ['s'] = 0xff913c24, ['o'] = 0xffcc6024, ['y'] = 0xffffa930,
        ['t'] = 0xffef9940, ['c'] = 0xffffd072, ['C'] = 0xffffeeaa,
        ['Y'] = 0xfffff154,
    };
    for (int i = 0; i < n; ++i) {
        for (int j = 0; rows[i][j]; ++j) {
            Uint32 color = ink[(unsigned char)rows[i][j]];
            if (color)
                pixels[(y + i) * WIDTH + x + j] = color;
        }
    }
}

SDL_Texture *effect_create(SDL_Renderer *renderer)
{
    Uint32 pixels[HEIGHT * WIDTH] = {0};
    stamp(pixels, shell.x, shell.y, body, SDL_arraysize(body));
    stamp(pixels, feather.x, feather.y, wing, SDL_arraysize(wing));
    stamp(pixels, slice.x, slice.y, bread, SDL_arraysize(bread));
    stamp(pixels, toast.x, toast.y, bread, SDL_arraysize(bread));
    stamp(pixels, toast.x + 6, toast.y + 7, butter, SDL_arraysize(butter));
    stamp(pixels, star.x, star.y, sparkle, SDL_arraysize(sparkle));
    for (int i = 0; i < HEIGHT; ++i) {
        int blue = 32 + 42 * i / HEIGHT;
        int red = 6 + 27 * i / HEIGHT;
        pixels[(i + 1) * WIDTH - 1] = 0xff000000u | (red << 16) | (12 << 8) | blue;
    }
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                             SDL_TEXTUREACCESS_STATIC, WIDTH, HEIGHT);
    if (texture && (!SDL_UpdateTexture(texture, NULL, pixels, WIDTH * sizeof(Uint32)) ||
                    !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND) ||
                    !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST))) {
        SDL_DestroyTexture(texture);
        return NULL;
    }
    return texture;
}

static double wrap(double x, double period)
{
    return x - floor(x / period) * period;
}

static bool sky(SDL_Renderer *renderer, SDL_Texture *texture, double t, float unit, int w, int h)
{
    SDL_FRect gradient = {WIDTH - 1, 0, 1, HEIGHT};
    if (!SDL_RenderTexture(renderer, texture, &gradient, NULL))
        return false;

    // A fixed seed keeps star positions stable across frames and resizes.
    Uint32 seed = 12345;
    for (int i = 0; i < 115; ++i) {
        seed = seed * 1664525u + 1013904223u;
        double drift = t * unit * (1.5 + i % 5);
        float x = wrap(w * (seed / 4294967296.0) - drift, w);
        float y = wrap(h * ((seed & 65535) / 65536.0) + drift * 0.34, h);
        float pulse = 0.5 + 0.5 * sin(2.4 * t + i * 17.0);
        if (i % 7 == 0) {
            // Odd sizes preserve the central row and column at thumbnail scale.
            float size = 1 + 2 * floorf(unit * (1.4f + 2.4f * pulse));
            SDL_FRect dst = {x - size / 2, y - size / 2, size, size};
            if (!SDL_RenderTexture(renderer, texture, &star, &dst))
                return false;
        } else {
            float size = fmaxf(1, unit * (i % 4 == 0 ? 1.35f : 0.75f));
            SDL_FRect dst = {x, y, size, size};
            Uint8 b = 102 + 145 * pulse;
            if (!SDL_SetRenderDrawColor(renderer, b * 0.68, b * 0.78, b, 255) ||
                !SDL_RenderFillRect(renderer, &dst))
                return false;
        }
    }
    return true;
}

static bool fly(SDL_Renderer *renderer, SDL_Texture *texture, float x, float y,
                float s, double phase, double pop)
{
    SDL_FRect dst = {x - 19*s, y - 13*s, 38*s, 27*s};
    SDL_FRect far = {x - 32*s, y - 13*s, 26*s, 17*s};
    SDL_FRect near = {x + 9*s, y - 10*s, 26*s, 17*s};
    SDL_FPoint left = {22*s, 12*s}, right = {4*s, 12*s};
    double angle = 39 * sin(phase);
    if (!SDL_RenderTextureRotated(renderer, texture, &feather, &far,
                                  -angle, &left, SDL_FLIP_HORIZONTAL) ||
        !SDL_RenderTexture(renderer, texture, &shell, &dst))
        return false;

    SDL_FRect top = slice;
    top.h = 5 + round(7 * pop * pop);
    SDL_FRect crust = {x - 8*s, y - (9 + top.h)*s, top.w*s, top.h*s};
    return SDL_RenderTexture(renderer, texture, &top, &crust) &&
           SDL_RenderTextureRotated(renderer, texture, &feather, &near,
                                    angle, &right, SDL_FLIP_NONE);
}

bool effect_draw(SDL_Renderer *renderer, SDL_Texture *texture, double time)
{
    int w, h;
    if (!SDL_GetRenderOutputSize(renderer, &w, &h) ||
        !SDL_SetRenderDrawColor(renderer, 6, 12, 32, 255) || !SDL_RenderClear(renderer))
        return false;
    if (w <= 0 || h <= 0)
        return true;
    float unit = fminf(w / 240.0f, h / 180.0f);
    double width = w / unit, height = h / unit;
    if (!sky(renderer, texture, time, unit, w, h))
        return false;

    // Each diagonal flight path has its own speed. Evaluate an infinite
    // train analytically so no sprite has to teleport at a screen edge.
    for (int row = -1; row * 51 < height + width * 0.34; ++row) {
        double speed = 20 + wrap(row * 7, 11);
        double spacing = 92 + wrap(row * 13, 20);
        double start = 46 - 20 * (row & 1) + wrap(row * 7, 54) - (time - 3) * speed;
        int first = (int)floor((-60 - start) / spacing);
        for (int i = first; ; ++i) {
            double x = start + i * spacing;
            if (x > width + 60)
                break;
            double id = row * 43.7 + i * 17.3;
            double phase = time * (5.4 + 0.8 * sin(id)) + id;
            double y = 59 + row * 51 - x * 0.34 + 3 * sin(phase * 0.5);
            if (y < -45 || y > height + 45)
                continue;
            float cx = x * unit, cy = y * unit;
            if ((row + i) % 2 == 0) {
                float s = unit * (1.12 - 0.22 * sin(id + 0.3));
                double pop = 0.5 + 0.5 * cos(time * 2.1 + id + 1.4);
                if (!fly(renderer, texture, cx, cy, s, phase, pop))
                    return false;
            } else {
                float size = unit * (22 + 5 * sin(id));
                SDL_FRect dst = {cx - size / 2, cy - size / 2, size, size};
                double angle = 29 * sin(time * 1.5 + id);
                if (!SDL_RenderTextureRotated(renderer, texture, &toast, &dst,
                                              angle, NULL, SDL_FLIP_NONE))
                    return false;
            }
        }
    }
    return true;
}
