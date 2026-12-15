#define _POSIX_C_SOURCE 200809L
#include "ui.h"

#include <SDL3_ttf/SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    BG = 0x10131c, PANEL = 0x1b202d, EDGE = 0x303746, HOVER = 0x292f40,
    WHITE = 0xf1f4fe, MUTED = 0xa7b1c8, MINT = 0x6ce5d6, INK = 0x0d252a,
    LILAC = 0xb2acff, DANGER = 0xff9ba5
};

static SDL_Renderer *r;
static SDL_Texture *art[BUILTINS], *canvas;
static TTF_Font *regular, *strong;
static const SDL_Rect rects[ACTIONS] = {
    [PREV] = {592, 25, 36, 36}, [NEXT] = {635, 25, 36, 36},
    [INSTALL] = {687, 23, 137, 40},
    [FIRST] = {28, 87, 256, 196}, [SECOND] = {298, 87, 256, 196},
    [THIRD] = {568, 87, 256, 196},
    [ENABLE] = {28, 307, 796, 74},
    [LESS] = {588, 397, 38, 40}, [SECONDS] = {626, 397, 138, 40},
    [MORE] = {764, 397, 38, 40},
    [AUTO_FPS] = {500, 471, 76, 40},
    [FPS_LESS] = {588, 471, 38, 40}, [FPS] = {626, 471, 138, 40},
    [FPS_MORE] = {764, 471, 38, 40},
    [PREVIEW] = {28, 556, 134, 44}, [REMOVE] = {174, 556, 112, 44},
    [APPLY] = {684, 556, 140, 44},
    [CANCEL] = {418, 368, 104, 40}, [CONFIRM] = {534, 368, 112, 40}
};

bool available(const struct panel *p, enum action a)
{
    if (p->picking || a == NONE)
        return false;
    if (p->modal)
        return a == CANCEL || a == CONFIRM;
    switch (a) {
    case PREV: return p->first > 0;
    case NEXT: return p->first + VISIBLE < p->count;
    case LESS: return p->settings.seconds > 0;
    case MORE: return p->settings.seconds < MAX_SECONDS;
    case AUTO_FPS: case FPS_LESS: return p->selected < BUILTINS && p->settings.max_fps > 0;
    case FPS: return p->selected < BUILTINS;
    case FPS_MORE: return p->selected < BUILTINS && p->settings.max_fps < FPS_LIMIT;
    case REMOVE: return p->selected >= BUILTINS;
    case CANCEL: case CONFIRM: return false;
    default: return true;
    }
}

enum action hit(const struct panel *p, float x, float y)
{
    SDL_Point point = {(int)x, (int)y};
    for (int i = 1; i < ACTIONS; ++i)
        if (available(p, i) && SDL_PointInRect(&point, &rects[i]))
            return i;
    return NONE;
}

static TTF_Font *system_font(const char *pattern)
{
    const char *args[] = {"fc-match", "-f", "%{file}", pattern, NULL};
    SDL_Process *proc = SDL_CreateProcess(args, true);
    if (!proc)
        return NULL;
    char *path = SDL_ReadProcess(proc, NULL, NULL);
    SDL_DestroyProcess(proc);
    TTF_Font *font = path ? TTF_OpenFont(path, 30) : NULL;
    SDL_free(path);
    return font;
}

static SDL_Texture *thumbnail(const char *name)
{
    const char *base = SDL_GetBasePath();
    const char *data = getenv("XDG_DATA_HOME");
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s%s.bmp", base, name);
    SDL_Surface *image = SDL_LoadBMP(path);
    if (!image) {
        snprintf(path, sizeof path, "%s../share/plasmasaver/%s.bmp", base, name);
        image = SDL_LoadBMP(path);
    }
    if (!image && data && *data == '/') {
        snprintf(path, sizeof path, "%s/plasmasaver/%s.bmp", data, name);
        image = SDL_LoadBMP(path);
    }
    if (!image)
        return NULL;
    SDL_Texture *texture = SDL_CreateTextureFromSurface(r, image);
    SDL_DestroySurface(image);
    return texture;
}

bool ui_init(SDL_Renderer *renderer)
{
    r = renderer;
    if (!TTF_Init())
        return false;
    regular = system_font("sans-serif");
    strong = system_font("sans-serif:weight=demibold");
    if (!regular || !strong)
        return SDL_SetError("Could not load system fonts. Install fontconfig and a sans-serif font.");
    const char *names[] = {"flurry", "toaster", "maze"};
    for (int i = 0; i < BUILTINS; ++i)
        art[i] = thumbnail(names[i]);
    // Supersample the small controls and icon strokes, even on 1x displays.
    canvas = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
                               WIDTH * 2, HEIGHT * 2);
    return canvas && SDL_SetRenderLogicalPresentation(r, WIDTH, HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

void ui_close(void)
{
    for (int i = 0; i < BUILTINS; ++i)
        SDL_DestroyTexture(art[i]);
    SDL_DestroyTexture(canvas);
    TTF_CloseFont(regular);
    TTF_CloseFont(strong);
    TTF_Quit();
}

static void color(int c)
{
    SDL_SetRenderDrawColor(r, c >> 16, c >> 8, c, 255);
}

static void box(float x, float y, float w, float h, float radius, int c)
{
    color(c);
    SDL_RenderFillRect(r, &(SDL_FRect){x, y + radius, w, h - 2 * radius});
    for (float i = 0; i < radius; i += 0.5f) {
        float a = radius - i - 0.25f;
        float d = radius - sqrtf(radius * radius - a * a);
        SDL_RenderFillRect(r, &(SDL_FRect){x+d, y+i, w-2*d, 0.5f});
        SDL_RenderFillRect(r, &(SDL_FRect){x+d, y+h-i-0.5f, w-2*d, 0.5f});
    }
}

static void dot(float x, float y, float size, int c)
{
    box(x-size, y-size, size*2, size*2, size, c);
}

static void line(float x, float y, float u, float v, int c)
{
    color(c);
    SDL_RenderLine(r, x, y, u, v);
    SDL_RenderLine(r, x+0.5f, y, u+0.5f, v);
    SDL_RenderLine(r, x, y+0.5f, u, v+0.5f);
}

static void label(const char *text, int x, int y, int size, int c, bool bold, bool centered, int limit)
{
    TTF_Font *font = bold ? strong : regular;
    TTF_SetFontSize(font, size * 2);
    SDL_Color tint = {c >> 16, c >> 8, c, 255};
    SDL_Surface *s = TTF_RenderText_Blended(font, text, 0, tint);
    if (!s)
        return;
    SDL_Texture *texture = SDL_CreateTextureFromSurface(r, s);
    int w = SDL_min(s->w, 2 * limit);
    SDL_FRect src = {0, 0, w, s->h};
    SDL_FRect dst = {centered ? x-w/4.f : x, y-s->h/4.f, w/2.f, s->h/2.f};
    SDL_RenderTexture(r, texture, &src, &dst);
    SDL_DestroyTexture(texture);
    SDL_DestroySurface(s);
}

static void orbit(int x, int y, float scale)
{
    for (int j = 0; j < 2; ++j) {
        float a = j ? 0.28f : -0.75f;
        for (int i = 0; i < 200; ++i) {
            float t = i * 2 * SDL_PI_F / 200;
            float u = 19 * scale * cosf(t), v = 7 * scale * sinf(t);
            dot(x + u*cosf(a) - v*sinf(a), y + v*cosf(a) + u*sinf(a),
                scale, j ? LILAC : MINT);
        }
    }
    dot(x, y, 3*scale, WHITE);
}

static void button(const struct panel *p, enum action a, const char *text, int tint, int offset)
{
    SDL_Rect b = rects[a];
    bool primary = a == APPLY || a == CONFIRM;
    bool hot = p->hover == a || p->focus == a;
    int fill = primary ? (hot ? 0x98f5e8 : tint) : hot ? HOVER : PANEL;
    box(b.x, b.y, b.w, b.h, 10, primary ? fill : hot ? MINT : 0x394156);
    box(b.x+1, b.y+1, b.w-2, b.h-2, 9, fill);
    if (text)
        label(text, b.x+b.w/2+offset, b.y+b.h/2, 15, primary ? INK : tint, true, true, b.w);
}

static void card(const struct panel *p, int slot)
{
    int index = p->first + slot;
    enum action a = FIRST + slot;
    SDL_Rect b = rects[a];
    int x = b.x, y = b.y;
    bool selected = p->selected == index;
    bool hot = p->hover == a || p->focus == a;
    int fill = selected ? 0x1a333b : hot ? HOVER : PANEL;
    box(x, y, b.w, b.h, 15, selected ? MINT : hot ? 0x858fa8 : EDGE);
    box(x+2, y+2, b.w-4, b.h-4, 13, fill);
    if (index < BUILTINS && art[index]) {
        SDL_RenderTexture(r, art[index], NULL, &(SDL_FRect){x+8, y+8, 240, 135});
    } else {
        box(x+8, y+8, 240, 135, 7, 0x14172a);
        orbit(x+128, y+65, 1.65f);
        label(index < BUILTINS ? "Built-in" : "Custom", x+128, y+112, 13, LILAC, true, true, 200);
    }
    const char *name = p->ids[index] + (index >= BUILTINS ? strlen(CUSTOM) : 0);
    label(name, x+19, y+168, 17, selected ? MINT : WHITE, true, false, 185);
    dot(x+225, y+168, 10, selected ? MINT : 0x66718a);
    if (selected) {
        line(x+220, y+168, x+224, y+172, INK);
        line(x+224, y+172, x+230, y+164, INK);
    } else {
        dot(x+225, y+168, 8.5f, fill);
    }
}

static void stepper(const struct panel *p, enum action field, int value, const char *unit)
{
    int y = rects[field].y + 20;
    bool automatic = field == FPS && !value;
    box(588, y-20, 214, 40, 9, p->focus == field ? MINT : 0x3e475d);
    box(589, y-19, 212, 38, 8, BG);
    box(625, y-19, 1, 38, 0, EDGE);
    box(764, y-19, 1, 38, 0, EDGE);
    char text[16];
    snprintf(text, sizeof text, "%d", value);
    int center = automatic ? 695 : 666;
    if (p->focus == field && p->replace)
        box(center-36, y-14, 72, 28, 5, 0x26515d);
    label(automatic ? "Auto" : text, center, y, 16, automatic ? MINT : WHITE, true, true, 76);
    if (!automatic)
        label(unit, 731, y, 14, MUTED, false, true, 52);
    for (int i = 0; i < 2; ++i) {
        enum action a = field == FPS ? (i ? FPS_MORE : FPS_LESS) : (i ? MORE : LESS);
        int c = !available(p, a) ? EDGE : p->hover == a || p->focus == a ? MINT : WHITE;
        int x = i ? 783 : 607;
        line(x-6, y, x+6, y, c);
        if (i)
            line(x, y-6, x, y+6, c);
    }
}

static void options(const struct panel *p)
{
    bool enabled = p->settings.enabled;
    bool hot = p->hover == ENABLE || p->focus == ENABLE;
    box(28, 307, 796, 222, 15, EDGE);
    box(29, 308, 794, 220, 14, PANEL);
    box(50, 380, 752, 1, 0, EDGE);
    box(50, 454, 752, 1, 0, EDGE);
    // Moon, clock and display
    dot(63, 344, 11, LILAC);
    dot(68, 339, 10, PANEL);
    dot(71, 338, 2, LILAC);
    dot(63, 417, 11, LILAC);
    dot(63, 417, 9, PANEL);
    line(63, 411, 63, 417, LILAC);
    line(63, 417, 68, 420, LILAC);
    box(51, 481, 24, 17, 4, LILAC);
    box(53, 483, 20, 13, 2, PANEL);
    box(62, 498, 2, 3, 0, LILAC);
    box(56, 501, 14, 2, 1, LILAC);
    label("Enable screensaver", 95, 333, 16, WHITE, true, false, 440);
    label("Start automatically when the desktop is idle", 95, 355, 14, MUTED, false, false, 520);
    box(751, 330, 51, 28, 14, enabled ? MINT : hot ? 0x758099 : 0x485166);
    dot(enabled ? 788 : 765, 344, 10, enabled ? INK : WHITE);
    label("Start after", 95, 406, 16, WHITE, true, false, 400);
    char time[80];
    int n = p->settings.seconds;
    snprintf(time, sizeof time, "%d min %d sec of inactivity", n/60, n%60);
    label(n <= 5 ? "Disabled at 5 seconds or less" : time,
          95, 428, 14, n <= 5 ? 0xffc277 : MUTED, false, false, 460);
    stepper(p, SECONDS, n, "sec");
    bool builtin = p->selected < BUILTINS;
    label("Max FPS", 95, 480, 16, builtin ? WHITE : MUTED, true, false, 400);
    const char *hint = !builtin ? "Custom savers control their own frame rate" :
                       p->settings.max_fps ? "VSync stays on for all built-in savers" :
                       "Syncs with the display refresh rate (VSync)";
    label(hint, 95, 502, 14, MUTED, false, false, 400);
    if (builtin) {
        if (p->settings.max_fps)
            button(p, AUTO_FPS, "Auto", MINT, 0);
        stepper(p, FPS, p->settings.max_fps, "FPS");
    }
}

static void modal(const struct panel *p)
{
    bool add = p->modal == INSTALL;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 4, 6, 12, 180);
    SDL_RenderFillRect(r, NULL);
    box(180, 197, 492, 236, 18, EDGE);
    box(181, 198, 490, 234, 17, PANEL);
    label(add ? "Install this screensaver?" : "Remove this screensaver?",
          206, 235, 21, WHITE, true, false, 440);
    const char *name = add ? SDL_strrchr(p->source, '/') : NULL;
    label(add ? (name ? name+1 : p->source) : p->ids[p->selected]+strlen(CUSTOM),
          206, 275, 16, MINT, true, false, 440);
    label(add ? "Only install programs you trust. This executable" : "Only the installed copy will be removed.",
          206, 311, 15, MUTED, false, false, 440);
    label(add ? "will run as your user when selected." : "If it is active, Plasma will take its place.",
          206, 333, 15, MUTED, false, false, 440);
    button(p, CANCEL, "Cancel", WHITE, 0);
    button(p, CONFIRM, add ? "Install" : "Remove", add ? MINT : DANGER, 0);
}

void ui_draw(const struct panel *p)
{
    SDL_SetRenderTarget(r, canvas);
    SDL_SetRenderScale(r, 2, 2);
    color(BG);
    SDL_RenderClear(r);
    orbit(49, 43, 1.07f);
    label("PlasmaSaver", 84, 42, 24, WHITE, true, false, 174);
    box(251, 30, 1, 26, 0, 0x41475a);
    label("Control Center", 270, 43, 17, MUTED, false, false, 252);
    if (p->count > VISIBLE) {
        for (int i = 0; i < 2; ++i) {
            enum action a = i ? NEXT : PREV;
            button(p, a, NULL, WHITE, 0);
            int x = rects[a].x + 18, d = i ? 3 : -3;
            int c = available(p, a) ? WHITE : 0x515a70;
            line(x-d, 37, x+d, 43, c);
            line(x+d, 43, x-d, 49, c);
        }
    }
    button(p, INSTALL, "Install saver", WHITE, 10);
    line(703, 43, 715, 43, MINT);
    line(709, 37, 709, 49, MINT);
    for (int i = 0; i < VISIBLE; ++i)
        card(p, i);
    options(p);
    button(p, PREVIEW, "Preview", WHITE, 10);
    for (int i = 0; i < 11; ++i)
        line(50+i, 571+i*0.65f, 50+i, 585-i*0.65f, MINT);
    if (p->selected >= BUILTINS)
        button(p, REMOVE, "Remove", DANGER, 0);
    if (p->status)
        label(p->status, 485, 578, 14, MUTED, false, true, 378);
    button(p, APPLY, "Apply", MINT, 0);
    if (p->modal)
        modal(p);
    if (p->focus != NONE && available(p, p->focus)) {
        SDL_Rect b = rects[p->focus];
        color(LILAC);
        SDL_RenderRect(r, &(SDL_FRect){b.x-3,b.y-3,b.w+6,b.h+6});
    }
    SDL_SetRenderTarget(r, NULL);
    color(BG);
    SDL_RenderClear(r);
    SDL_RenderTexture(r, canvas, NULL, NULL);
    SDL_RenderPresent(r);
}
