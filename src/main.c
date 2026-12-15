#define _POSIX_C_SOURCE 200809L
#include "config.h"
#include "effect.h"

#include <stdio.h>
#include <string.h>

static bool dismissed(Uint64 start)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_WHEEL:
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_PEN_DOWN:
            return true;
        case SDL_EVENT_MOUSE_MOTION:
            // Mapping a fullscreen window can generate a pointer enter.
            if (SDL_GetTicksNS() - start > 250 * SDL_NS_PER_MS &&
                (event.motion.xrel != 0 || event.motion.yrel != 0))
                return true;
            break;
        }
    }
    return false;
}

int main(int argc, char **argv)
{
    bool preview = argc > 1 && strcmp(argv[1], "--preview") == 0;
    int arg = preview ? 2 : 1;
    int max_fps;
    if (argc == arg) {
        struct settings settings;
        max_fps = load_settings(&settings, "180") ? settings.max_fps : 0;
    } else if (argc == arg + 2 && strcmp(argv[arg], "--max-fps") == 0) {
        max_fps = parse_max_fps(argv[arg + 1]);
        if (max_fps < 0)
            return 2;
    } else {
        fprintf(stderr, "Usage: %s [--preview] [--max-fps N]\n", argv[0]);
        return 2;
    }

    // SDL would otherwise inhibit the idle notification that launched us,
    // as well as Plasma's own screen lock and display power management.
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_VSYNC, "1", SDL_HINT_OVERRIDE);
    // The watcher must be able to dismiss us even if the compositor has
    // stopped delivering frames to a hidden or locked surface.
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    SDL_SetAppMetadata(effect_title, PLASMASAVER_VERSION, NULL);
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *texture = NULL;
    int status = 1;
    SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY |
                            (preview ? SDL_WINDOW_RESIZABLE : SDL_WINDOW_FULLSCREEN);
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer(effect_title, 960, 540, flags, &window, &renderer))
        goto done;
    if (!preview)
        SDL_HideCursor();
    if (!SDL_SetRenderVSync(renderer, 1))
        goto done;
    texture = effect_create(renderer);
    if (!texture)
        goto done;

    Uint64 start = SDL_GetTicksNS();
    const Uint64 interval = max_fps ? SDL_NS_PER_SECOND / max_fps : 0;
    Uint64 next = start;
    double phase = SDL_randf() * 1000;
    while (!dismissed(start)) {
        Uint64 now = SDL_GetTicksNS();
        // Count time spent rendering and waiting for VSync toward the cap.
        // Wake on input even when the requested frame interval is very long.
        if (now < next) {
            Uint64 remaining = next - now;
            if (remaining >= SDL_NS_PER_MS)
                SDL_WaitEventTimeout(NULL, (Sint32)(remaining / SDL_NS_PER_MS));
            else
                SDL_DelayNS(remaining);
            continue;
        }
        // Some compositors accept VSync but queue frames faster than scanout.
        // Follow the current output's cadence without adding a full delay
        // after a blocking present. The user's cap may only slow it down.
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
        Uint64 refresh = mode && mode->refresh_rate > 0
                       ? (Uint64)(SDL_NS_PER_SECOND / (double)mode->refresh_rate) : 0;
        next = SDL_max(next + refresh, now + interval);
        double seconds = (double)(now - start) / SDL_NS_PER_SECOND;
        if (!effect_draw(renderer, texture, phase + seconds) || !SDL_RenderPresent(renderer))
            goto done;
    }
    status = 0;

done:
    if (status)
        fprintf(stderr, "PlasmaSaver: %s\n", SDL_GetError());
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
