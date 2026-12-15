#pragma once

#include "savers.h"
#include <SDL3/SDL.h>

enum { WIDTH = 852, HEIGHT = 630, VISIBLE = 3 };
enum action {
    NONE, PREV, NEXT, INSTALL, FIRST, SECOND, THIRD, ENABLE, LESS, SECONDS,
    MORE, AUTO_FPS, FPS_LESS, FPS, FPS_MORE, PREVIEW, REMOVE, APPLY, CANCEL, CONFIRM, ACTIONS
};

struct panel {
    struct settings settings;
    char (*ids)[SAVER_ID_SIZE];
    int count, selected, first;
    enum action hover, focus, modal;
    bool replace, picking;
    char *source;
    const char *status;
};

bool ui_init(SDL_Renderer *renderer);
void ui_close(void);
void ui_draw(const struct panel *panel);
bool available(const struct panel *panel, enum action action);
enum action hit(const struct panel *panel, float x, float y);
