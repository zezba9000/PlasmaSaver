#define _POSIX_C_SOURCE 200809L
#include "ui.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

static SDL_Window *window;
static SDL_Process *preview;
static char plasma[PATH_MAX];
static Uint32 chosen_event;

static void select_card(struct panel *p, int index)
{
    p->selected = index;
    if (index < p->first || index >= p->first + VISIBLE)
        p->first = SDL_min(index, p->count - VISIBLE);
    p->status = NULL;
}

static bool reload(struct panel *p, const char *selected)
{
    char path[PATH_MAX], dir[PATH_MAX];
    if (!user_dir(dir, true, false))
        return false;
    struct dirent **entries = NULL;
    int n = scandir(dir, &entries, NULL, alphasort);
    if (n < 0 && errno != ENOENT)
        return false;
    char (*ids)[SAVER_ID_SIZE] = calloc(BUILTINS + SDL_max(n, 0), sizeof *ids);
    if (!ids) {
        for (int i = 0; i < n; ++i)
            free(entries[i]);
        free(entries);
        return false;
    }
    int count = BUILTINS;
    for (int i = 0; i < BUILTINS; ++i)
        strcpy(ids[i], builtin_names[i]);
    for (int i = 0; i < n; ++i) {
        const char *name = entries[i]->d_name;
        if (custom_name(name)) {
            snprintf(ids[count], SAVER_ID_SIZE, CUSTOM "%s", name);
            if (saver_path(path, plasma, ids[count]))
                ++count;
        }
        free(entries[i]);
    }
    free(entries);
    free(p->ids);
    p->ids = ids;
    p->count = count;
    p->first = 0;
    for (int i = 0; i < count; ++i) {
        if (i < BUILTINS ? !strcasecmp(selected, ids[i]) : !strcmp(selected, ids[i])) {
            select_card(p, i);
            return true;
        }
    }
    select_card(p, 0);
    p->status = "Saver missing. Apply to use Plasma.";
    return true;
}

static bool run_command(const char *const *args)
{
    SDL_Process *proc = SDL_CreateProcess(args, false);
    if (!proc)
        return false;
    int code;
    bool ok = SDL_WaitProcess(proc, true, &code) && code == 0;
    SDL_DestroyProcess(proc);
    return ok;
}

static bool service(const char *action)
{
    const char *args[] = {"systemctl", "--user", action, "plasmasaver.service", NULL};
    return run_command(args);
}

static const char *update_service(const struct settings *s)
{
    bool active = s->enabled && s->seconds > 5;
    // Only the manual --xdg install provides this sibling executable.
    char watcher[PATH_MAX];
    if (snprintf(watcher, sizeof watcher, "%s../libexec/plasmasaver-watch-xdg",
                 SDL_GetBasePath()) < PATH_MAX && access(watcher, F_OK) == 0) {
        const char *args[] = {watcher, active ? "--xdg-apply" : "--xdg-stop",
                              active ? plasma : NULL, NULL};
        if (!run_command(args))
            return "Saved. Check the XDG watcher.";
    } else if ((active && !service("enable")) || !service(active ? "restart" : "stop")) {
        return "Saved. Check the PlasmaSaver service.";
    }
    return active ? "Settings applied" : "Automatic activation off";
}

static void confirm(struct panel *p)
{
    if (p->modal == INSTALL) {
        char id[SAVER_ID_SIZE];
        if (!install_saver(p->source, id)) {
            p->status = errno == EEXIST ? "This saver is already installed." :
                        errno == EACCES ? "Choose a file with execute permission." :
                        "Can't install. Check the file and its name.";
        } else if (reload(p, id)) {
            p->status = "Installed. Apply to use this saver.";
        } else {
            p->status = "Reopen to refresh the library.";
        }
    } else if (p->modal == REMOVE && p->selected >= BUILTINS) {
        const char *id = p->ids[p->selected];
        struct settings saved;
        if (!load_settings(&saved, "180")) {
            p->status = "Could not load settings.";
            return;
        }
        bool active = !strcmp(saved.saver, id);
        if (active) {
            strcpy(saved.saver, builtin_names[0]);
            if (!save_settings(&saved)) {
                p->status = "Cannot switch to Plasma. Nothing removed.";
                return;
            }
            strcpy(p->settings.saver, saved.saver);
        }
        bool removed = remove_saver(id);
        const char *status = active ? update_service(&saved) : "Screensaver removed";
        if (!reload(p, saved.saver)) {
            p->status = "Reopen to refresh the library.";
            return;
        }
        p->status = removed ? status : "Could not remove the screensaver.";
    }
}

// SDL may deliver a portal response on another thread. Only touch UI state
// on the event loop, and copy the filename before the callback returns.
static void SDLCALL chosen(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    SDL_Event ev = {.type = chosen_event};
    ev.user.code = files ? 0 : 1;
    if (files && *files)
        ev.user.data1 = SDL_strdup(*files);
    if (!SDL_PushEvent(&ev))
        SDL_free(ev.user.data1);
}

static void change_value(struct panel *p, enum action field, int value)
{
    if (field == FPS) {
        p->settings.max_fps = SDL_clamp(value, 0, FPS_LIMIT);
    } else {
        p->settings.seconds = SDL_clamp(value, 0, MAX_SECONDS);
        p->settings.override_seconds = true;
    }
    p->replace = false;
    p->status = NULL;
}

static void activate(struct panel *p, enum action a)
{
    if (!available(p, a))
        return;
    switch (a) {
    case FIRST: case SECOND: case THIRD:
        select_card(p, p->first + a - FIRST);
        break;
    case PREV: case NEXT:
        p->first = SDL_clamp(p->first + (a == NEXT ? VISIBLE : -VISIBLE), 0, p->count - VISIBLE);
        select_card(p, p->first + (a == NEXT ? VISIBLE - 1 : 0));
        break;
    case ENABLE:
        p->settings.enabled = !p->settings.enabled;
        p->status = NULL;
        break;
    case LESS: case MORE:
        change_value(p, SECONDS, p->settings.seconds + (a == MORE ? 1 : -1));
        break;
    case FPS_LESS: case FPS_MORE:
        change_value(p, FPS, p->settings.max_fps + (a == FPS_MORE ? 1 : -1));
        break;
    case AUTO_FPS:
        change_value(p, FPS, 0);
        p->focus = FPS;
        break;
    case SECONDS: case FPS:
        p->replace = true;
        p->focus = a;
        break;
    case PREVIEW: case APPLY: {
        char path[PATH_MAX];
        if (!saver_path(path, plasma, p->ids[p->selected])) {
            p->status = "Saver not found. Reopen to refresh.";
        } else if (a == APPLY) {
            strcpy(p->settings.saver, p->ids[p->selected]);
            p->status = save_settings(&p->settings) ? update_service(&p->settings) :
                                                      "Could not save settings.";
        } else if (!preview) {
            char fps[16];
            const char *args[] = {path, NULL, NULL, NULL};
            if (p->selected < BUILTINS) {
                snprintf(fps, sizeof fps, "%d", p->settings.max_fps);
                args[1] = "--max-fps";
                args[2] = fps;
            }
            preview = SDL_CreateProcess(args, false);
            p->status = preview ? NULL : "Could not start this saver.";
        }
        break;
    }
    case INSTALL:
        p->picking = true;
        SDL_ShowOpenFileDialog(chosen, NULL, window, NULL, 0, NULL, false);
        break;
    case REMOVE:
        p->modal = REMOVE;
        p->focus = CANCEL;
        break;
    case CONFIRM: case CANCEL:
        if (a == CONFIRM)
            confirm(p);
        SDL_free(p->source);
        p->source = NULL;
        p->modal = p->focus = NONE;
        break;
    default: break;
    }
}

static bool keypress(struct panel *p, SDL_KeyboardEvent key)
{
    SDL_Keycode k = key.key;
    if (p->picking)
        return true;
    if (k == SDLK_ESCAPE) {
        if (!p->modal)
            return false;
        activate(p, CANCEL);
    } else if (k == SDLK_TAB) {
        int step = key.mod & SDL_KMOD_SHIFT ? -1 : 1;
        do {
            p->focus = (p->focus + step + ACTIONS) % ACTIONS;
        } while (!available(p, p->focus));
        p->replace = p->focus == SECONDS || p->focus == FPS;
    } else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) {
        if (!key.repeat)
            activate(p, !p->focus || p->focus == SECONDS || p->focus == FPS ? APPLY : p->focus);
    } else if (!p->modal && (k == SDLK_LEFT || k == SDLK_RIGHT)) {
        select_card(p, SDL_clamp(p->selected + (k == SDLK_RIGHT ? 1 : -1), 0, p->count - 1));
        p->focus = FIRST + p->selected - p->first;
    } else if (!p->modal && (p->focus == SECONDS || p->focus == FPS)) {
        int value = p->focus == FPS ? p->settings.max_fps : p->settings.seconds;
        int n = p->replace ? 0 : value;
        if (k >= SDLK_KP_1 && k <= SDLK_KP_9)
            k = SDLK_1 + k - SDLK_KP_1;
        if (k == SDLK_KP_0)
            k = SDLK_0;
        if (k >= SDLK_0 && k <= SDLK_9)
            change_value(p, p->focus, n * 10 + (int)(k - SDLK_0));
        else if (k == SDLK_BACKSPACE || k == SDLK_DELETE)
            change_value(p, p->focus, n / 10);
        else if (k == SDLK_UP || k == SDLK_DOWN)
            change_value(p, p->focus, value + (k == SDLK_UP ? 1 : -1));
        else if (k == SDLK_A && key.mod & SDL_KMOD_CTRL)
            p->replace = true;
    }
    return true;
}

static void run(struct panel *p, SDL_Renderer *r)
{
    SDL_Cursor *hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    bool running = true, redraw = true;
    while (running) {
        if (redraw)
            ui_draw(p);
        redraw = false;
        SDL_Event ev;
        bool event = preview ? SDL_WaitEventTimeout(&ev, 200) : SDL_WaitEvent(&ev);
        int code;
        if (preview && SDL_WaitProcess(preview, false, &code)) {
            redraw = true;
            SDL_DestroyProcess(preview);
            preview = NULL;
            if (code != 0)
                p->status = "Preview exited with an error.";
        }
        if (!event)
            continue;
        do {
            if (ev.type != SDL_EVENT_MOUSE_MOTION)
                redraw = true;
            if (ev.type == chosen_event) {
                p->picking = false;
                if (ev.user.code)
                    p->status = "Unable to open the file chooser.";
                if (ev.user.data1) {
                    p->source = ev.user.data1;
                    p->modal = INSTALL;
                    p->focus = CANCEL;
                }
            } else if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                running = keypress(p, ev.key);
            } else if (ev.type == SDL_EVENT_MOUSE_MOTION || ev.type == SDL_EVENT_MOUSE_BUTTON_UP) {
                SDL_ConvertEventToRenderCoordinates(r, &ev);
                if (ev.type == SDL_EVENT_MOUSE_MOTION) {
                    enum action a = hit(p, ev.motion.x, ev.motion.y);
                    redraw |= p->hover != a;
                    p->hover = a;
                } else if (ev.button.button == SDL_BUTTON_LEFT) {
                    enum action a = hit(p, ev.button.x, ev.button.y);
                    if (a != NONE)
                        p->focus = NONE;
                    activate(p, a);
                    p->hover = hit(p, ev.button.x, ev.button.y);
                }
                SDL_Cursor *cursor = p->hover && hand ? hand : SDL_GetDefaultCursor();
                if (cursor && cursor != SDL_GetCursor())
                    SDL_SetCursor(cursor);
            }
        } while (running && SDL_PollEvent(&ev));
    }
    SDL_DestroyCursor(hand);
}

int main(void)
{
    SDL_SetAppMetadata("PlasmaSaver Control Center", PLASMASAVER_VERSION, "PlasmaSaver-ControlCenter");
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    struct panel panel = {0};
    SDL_Renderer *renderer = NULL;
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer("PlasmaSaver Control Center v" PLASMASAVER_VERSION, WIDTH, HEIGHT,
            SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN, &window, &renderer) ||
        !ui_init(renderer)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PlasmaSaver", SDL_GetError(), NULL);
        return 1;
    }
    if (snprintf(plasma, sizeof plasma, "%splasmasaver", SDL_GetBasePath()) >= PATH_MAX ||
        !load_settings(&panel.settings, "180") || !reload(&panel, panel.settings.saver)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PlasmaSaver",
            "Unable to load the screensaver library or config.ini. Check its settings and permissions.", NULL);
        return 1;
    }
    chosen_event = SDL_RegisterEvents(1);
    SDL_ShowWindow(window);
    run(&panel, renderer);
    if (preview)
        SDL_DestroyProcess(preview);
    SDL_free(panel.source);
    free(panel.ids);
    ui_close();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
