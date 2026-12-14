#include "playback.h"

#include <stdlib.h>
#include <string.h>
#include <systemd/sd-bus.h>

static bool check_flag(sd_bus *bus, const char *service, const char *path, const char *method)
{
    sd_bus_message *reply = NULL;
    int value = 0;
    int result = sd_bus_call_method(bus, service, path, service, method, NULL, &reply, "");
    if (result >= 0)
        result = sd_bus_message_read(reply, "b", &value);
    sd_bus_message_unref(reply);
    // Do not cover the desktop if Plasma's lock or inhibition state is unknown.
    return result <= 0 || value;
}

static bool media_playing(sd_bus *bus)
{
    const char prefix[] = "org.mpris.MediaPlayer2.";
    char **names = NULL;
    if (sd_bus_list_names(bus, &names, NULL) < 0)
        return true;

    bool playing = false;
    for (char **name = names; *name; ++name) {
        if (!playing && !strncmp(*name, prefix, sizeof prefix - 1)) {
            char *state = NULL;
            int result = sd_bus_get_property_string(bus, *name, "/org/mpris/MediaPlayer2",
                                                    "org.mpris.MediaPlayer2.Player",
                                                    "PlaybackStatus", NULL, &state);
            playing = result >= 0 && !strcmp(state, "Playing");
            free(state);
        }
        free(*name);
    }
    free(names);
    return playing;
}

bool session_blocked(void)
{
    sd_bus *bus = NULL;
    if (sd_bus_open_user(&bus) < 0)
        return true;
    sd_bus_set_method_call_timeout(bus, 500000);
    bool blocked = check_flag(bus, "org.freedesktop.ScreenSaver", "/ScreenSaver", "GetActive") ||
                   check_flag(bus, "org.freedesktop.PowerManagement.Inhibit",
                              "/org/freedesktop/PowerManagement/Inhibit", "HasInhibit") ||
                   media_playing(bus);
    sd_bus_unref(bus);
    return blocked;
}
