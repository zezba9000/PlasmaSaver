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
    bool preview = argc == 2 && strcmp(argv[1], "--preview") == 0;
    if (argc != 1 && !preview) {
        fprintf(stderr, "Usage: %s [--preview]\n", argv[0]);
        return 2;
    }

    // SDL would otherwise inhibit the idle notification that launched us,
    // as well as Plasma's own screen lock and display power management.
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1", SDL_HINT_OVERRIDE);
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
    SDL_SetRenderVSync(renderer, 1);
    texture = effect_create(renderer);
    if (!texture)
        goto done;

    Uint64 start = SDL_GetTicksNS();
    double phase = SDL_randf() * 1000;
    while (!dismissed(start)) {
        Uint64 now = SDL_GetTicksNS();
        double seconds = (double)(now - start) / SDL_NS_PER_SECOND;
        if (!effect_draw(renderer, texture, phase + seconds) || !SDL_RenderPresent(renderer))
            goto done;
        Uint64 elapsed = SDL_GetTicksNS() - now;
        if (elapsed < SDL_NS_PER_SECOND / 60)
            SDL_DelayNS(SDL_NS_PER_SECOND / 60 - elapsed);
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
