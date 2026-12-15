#include "effect.h"

#include <math.h>
#include <stdlib.h>

const char effect_title[] = "Maze";

enum { SIZE = 25, STEPS = 256, RES = 640, TILE = 256 };
typedef struct { int x, y; } Point;
static const Point dir[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
static Point route[STEPS + SIZE * 2];
static int count;
static bool open_cell[SIZE][SIZE];
static Uint32 tiles[4][TILE * TILE + 128 * 128 + 64 * 64 + 32 * 32];

static unsigned random_word(void)
{
    static Uint32 state = 93211;
    state = state * 1664525u + 1013904223u;
    return state >> 8;
}

static void carve(int d)
{
    Point p = route[count - 1];
    for (int i = 0; i < 2; ++i) {
        p.x += dir[d].x;
        p.y += dir[d].y;
        open_cell[p.y][p.x] = true;
    }
    route[count++] = p;
}

// Carve the tour itself, then add side passages. Reserve the west edge
// for a return lane so that the last turn flows into the first.
static void generate(void)
{
    route[count++] = (Point){1, 9};
    for (int i = 0; i < 6; ++i) carve(0);
    open_cell[8][7] = open_cell[10][7] = true;
    carve(1);
    int d = 1;
    while (count < STEPS) {
        Point p = route[count - 1];
        int next;
        do {
            static const int turns[] = {0, 0, 0, 1, 3};
            next = (d + turns[random_word() % 5]) % 4;
        } while (p.x + 2 * dir[next].x < 3 || p.x + 2 * dir[next].x >= SIZE ||
                 p.y + 2 * dir[next].y < 1 || p.y + 2 * dir[next].y >= SIZE);
        d = next;
        carve(d);
    }
    if (d == 0) carve(route[count - 1].y > 9 ? 3 : 1);
    while (route[count - 1].x > 3) carve(2);
    if (route[count - 1].y == 9) carve(d == 1 ? 1 : 3);
    carve(2);
    while (route[count - 1].y != 9) carve(route[count - 1].y < 9 ? 1 : 3);
    --count;
    for (int y = 1; y < SIZE - 1; ++y)
        for (int x = 1; x < SIZE - 1; ++x)
            if ((x & y & 1) || (((x ^ y) & 1) && random_word() % 6 == 0))
                open_cell[y][x] = true;
}

static Uint32 rgb(float r, float g, float b)
{
    return ((Uint32)SDL_clamp(r, 0, 255) << 16) |
           ((Uint32)SDL_clamp(g, 0, 255) << 8) | (Uint32)SDL_clamp(b, 0, 255);
}

static Uint32 mix(Uint32 a, Uint32 b, unsigned t)
{
    const Uint32 rb = 0xff00ff, g = 0xff00;
    return ((((a & rb) * (256 - t) + (b & rb) * t) >> 8) & rb) |
           ((((a & g) * (256 - t) + (b & g) * t) >> 8) & g);
}

static float glow(float d)
{
    return 1 / (1 + d * d);
}

// Bake light pools, brushed alloy panels and recessed strip lights once.
static Uint32 material(int kind, int u, int v)
{
    int x = abs(u - 128), y = abs(v - 128);
    float grain = (int)(random_word() % 10) - 5;
    if (kind >= 2) {
        int seam = SDL_min(abs((u & 127) - 64), abs((v & 127) - 64));
        float light = glow(x / 48.f) * glow(y / 48.f);
        float a = (kind == 2 ? 13 + 46 * light : 9 + 95 * light) + grain;
        if (seam < 2 || x > 125 || y > 125) a *= 0.25f;
        if (seam == 2) a += 12;
        if (kind == 3) {
            int frame = SDL_max(x, y);
            if (frame < 48) a *= 0.26f;
            if (frame < 36 && SDL_min(x, y) > 2) a = 285;
            if (frame > 97 && frame < 118 && (u + v) % 8 < 5) a *= .3f;
        }
        return rgb(a * .75f, a * 1.35f, a * 2.2f);
    }

    int frame = SDL_max(SDL_max(x - 101, y - 88), x + y - 164);
    float a = 18 + grain + 19 * glow((v - 48) / 75.f);
    if (frame < 0) a += 12;
    if (abs(frame) < 4 || x > 124 || abs(y - 104) < 4) a *= .22f;
    if (frame == -4 || x == 123 || y == 109) a += 36;
    if (x > 59 && x < 88 && y < 52 && (v % 10) < 7) a *= .25f;
    if (x < 27 && y < 72) a *= .24f;
    if (x < 23 && y > 56 && y < 70 && (u + v) % 12 < 6) a += 50;
    float lamp = glow(x / 32.f) * glow(SDL_max(0, y - 36) / 25.f);
    float rail = glow((y - 115) / 6.f);
    float light = 145 * lamp + 109 * rail;
    if ((x < 10 && y < 49) || (abs(y - 115) < 3 && x < 119) ||
        (x > 68 && x < 85 && y > 62 && y < 66)) light += 355;
    float white = SDL_max(0.f, light - 300);
    return kind ? rgb(a + light, a + white, a * 1.7f + light * .57f) :
                  rgb(a * .55f + white, a + light * .82f, a * 1.7f + light * 1.55f);
}

SDL_Texture *effect_create(SDL_Renderer *renderer)
{
    if (!count) {
        generate();
        for (int k = 0; k < 4; ++k) {
            Uint32 *src = tiles[k];
            for (int i = 0; i < TILE * TILE; ++i)
                src[i] = material(k, i % TILE, i / TILE);
            for (int s = TILE; s > 32; s /= 2) {
                Uint32 *dst = src + s * s;
                for (int i = 0; i < s * s / 4; ++i) {
                    Uint32 *p = src + 2 * (i % (s / 2) + i / (s / 2) * s);
                    dst[i] = mix(mix(p[0], p[1], 128), mix(p[s], p[s + 1], 128), 128);
                }
                src = dst;
            }
        }
    }
    return SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888,
                             SDL_TEXTUREACCESS_STREAMING, RES, RES);
}

static Uint32 sample(int k, int u, int v, int mip)
{
    static const int offset[] = {0, 65536, 81920, 86016};
    return tiles[k][offset[mip] + ((v & 255) >> mip) * (TILE >> mip) + ((u & 255) >> mip)];
}

bool effect_draw(SDL_Renderer *renderer, SDL_Texture *texture, double time)
{
    int w, h, pitch;
    void *pixels;
    if (!SDL_GetRenderOutputSize(renderer, &w, &h) || w <= 0 || h <= 0) return false;
    float scale = (float)RES / SDL_max(w, h);
    w = SDL_max(1, (int)(w * scale));
    h = SDL_max(1, (int)(h * scale));
    SDL_Rect area = {0, 0, w, h};
    if (!SDL_LockTexture(texture, &area, &pixels, &pitch)) return false;

    // Round corners with a quadratic spline and ease the camera's yaw.
    double progress = fmod(time * .56, count);
    int i = (int)(progress + .5);
    float t = 2 * (progress - i);
    Point a = route[(i + count - 1) % count], b = route[i % count], c = route[(i + 1) % count];
    float f = SDL_clamp(.5f + t / 1.36f, 0.f, 1.f);
    float s = t > .68f ? t : .68f * f * f;
    float px = b.x + .5f + .5f * ((b.x - a.x) * (t - s) + (c.x - b.x) * s);
    float py = b.y + .5f + .5f * ((b.y - a.y) * (t - s) + (c.y - b.y) * s);
    float yaw = atan2f(b.y - a.y, b.x - a.x) + .065f * sinf(time * .85);
    yaw += ((b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x)) *
           (SDL_PI_F / 8) * f * f * (3 - 2 * f);
    float dx = cosf(yaw), dy = sinf(yaw), eye = .48f + .008f * sinf(time * 7);
    float focal = SDL_max(w * .51f, h * .62f);
    float depth[RES];
    for (int y = 0; y < h; ++y) {
        float row = y + .5f - h * .5f;
        depth[y] = row == 0 ? 1000 : focal * (row < 0 ? eye - 1 : eye) / row;
    }
    for (int x = 0; x < w; ++x) {
        float side = (x + .5f - w * .5f) / focal;
        float vx = dx - side * dy, vy = dy + side * dx;
        int ix = (int)px, iy = (int)py, sx = vx > 0 ? 1 : -1, sy = vy > 0 ? 1 : -1;
        float tx = 1 / SDL_max(fabsf(vx), .00001f), ty = 1 / SDL_max(fabsf(vy), .00001f);
        float ax = fabsf(ix + (sx > 0) - px) * tx, ay = fabsf(iy + (sy > 0) - py) * ty;
        bool vertical;
        float d;
        do {
            vertical = ax < ay;
            if (vertical) { ix += sx; d = ax; ax += tx; }
            else          { iy += sy; d = ay; ay += ty; }
        } while (open_cell[iy][ix]);

        int u = TILE * (vertical ? py + d * vy : px + d * vx);
        int k = (ix + 3 * iy) % 5 < 2;
        int mip = (d > 1.35f) + (d > 2.7f) + (d > 5.4f);
        int fog = 256 * (1 - glow(d / 4.5f));
        float step = TILE * d / focal;
        Uint32 *out = (Uint32 *)pixels + x;
        for (int y = 0; y < h; ++y) {
            float row = y + .5f - h * .5f;
            float z = depth[y];
            Uint32 color;
            int haze = fog;
            if (z >= d) {
                int v = TILE * (1 - eye) + row * step;
                color = sample(k, u, v, mip);
            } else {
                int map = row < 0 ? 3 : 2;
                int lod = (z > .9f) + (z > 1.5f) + (z > 2.5f);
                color = sample(map, TILE * (px + vx * z), TILE * (py + vy * z), lod);
                haze = 256 * (1 - glow(z / 4.5f));
                if (map == 2) {
                    // Mirror the wall below its foot using the blurriest mip.
                    float v = TILE * (1 + eye) - row * step;
                    if (v > 0) color = mix(color, sample(k, u, v, 3), (int)(v * .57f));
                }
            }
            out[y * (pitch / 4)] = mix(color, 0x503783, haze);
        }
    }
    SDL_UnlockTexture(texture);
    SDL_FRect src = {0, 0, w, h};
    return SDL_RenderTexture(renderer, texture, &src, NULL);
}
