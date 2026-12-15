#include "playback.h"

#include <stdlib.h>
#include <string.h>
#include <systemd/sd-bus.h>

static bool plasma_session(void)
{
    const char *desktop = getenv("XDG_CURRENT_DESKTOP");
    while (desktop && *desktop) {
        size_t len = strcspn(desktop, ":");
        if (len == 3 && !strncmp(desktop, "KDE", len))
            return true;
        desktop = desktop[len] ? desktop + len + 1 : NULL;
    }
    return false;
}

// Some desktops only implement the Inhibit part of the freedesktop API.
// Distinguish missing methods from a timeout or a broken service.
enum flag { UNSUPPORTED, CLEAR, BLOCKED };

static enum flag check_flag(sd_bus *bus, const char *service, const char *path,
                            const char *method, uint32_t flags)
{
    sd_bus_error error = SD_BUS_ERROR_NULL;
    sd_bus_message *reply = NULL;
    int value = 0;
    int result = sd_bus_call_method(bus, service, path, service, method,
                                    &error, &reply, flags ? "u" : "", flags);
    if (result >= 0)
        result = sd_bus_message_read(reply, "b", &value);
    bool missing = sd_bus_error_has_name(&error, SD_BUS_ERROR_NOT_SUPPORTED) ||
                   sd_bus_error_has_name(&error, SD_BUS_ERROR_UNKNOWN_METHOD) ||
                   sd_bus_error_has_name(&error, SD_BUS_ERROR_UNKNOWN_INTERFACE) ||
                   sd_bus_error_has_name(&error, SD_BUS_ERROR_UNKNOWN_OBJECT);
    sd_bus_error_free(&error);
    sd_bus_message_unref(reply);
    if (missing)
        return UNSUPPORTED;
    return result <= 0 || value ? BLOCKED : CLEAR;
}

static bool locked_hint(void)
{
    // A compositor without a screensaver service may report locks to logind.
    sd_bus *bus = NULL;
    if (sd_bus_open_system(&bus) < 0)
        return false;
    sd_bus_set_method_call_timeout(bus, 500000);
    int locked = 0;
    int result = sd_bus_get_property_trivial(bus, "org.freedesktop.login1",
        "/org/freedesktop/login1/session/auto", "org.freedesktop.login1.Session",
        "LockedHint", NULL, 'b', &locked);
    sd_bus_unref(bus);
    return result >= 0 && locked;
}

static bool blocked_by_services(sd_bus *bus, char **names)
{
    const char prefix[] = "org.mpris.MediaPlayer2.";
    bool kde = plasma_session(), have_lock = false, have_power = false, gnome_lock = false;
    for (char **name = names; *name; ++name) {
        if (!strcmp(*name, "org.freedesktop.ScreenSaver")) {
            enum flag active = check_flag(bus, *name, "/ScreenSaver", "GetActive", 0);
            if (active == UNSUPPORTED)
                active = check_flag(bus, *name, "/org/freedesktop/ScreenSaver", "GetActive", 0);
            if (active == BLOCKED)
                return true;
            have_lock = active == CLEAR;
        } else if (!strcmp(*name, "org.freedesktop.PowerManagement.Inhibit")) {
            enum flag inhibited = check_flag(bus, *name, "/org/freedesktop/PowerManagement/Inhibit",
                                             "HasInhibit", 0);
            if (inhibited == BLOCKED)
                return true;
            have_power = inhibited == CLEAR;
        } else if (!strcmp(*name, "org.gnome.ScreenSaver") ||
                   !strcmp(*name, "org.gnome.Shell.ScreenShield")) {
            gnome_lock = true;
        } else if (!strcmp(*name, "org.gnome.SessionManager")) {
            // GNOME_SESSION_INHIBITOR_FLAG_IDLE
            if (check_flag(bus, *name, "/org/gnome/SessionManager", "IsInhibited", 8) == BLOCKED)
                return true;
        } else if (!strncmp(*name, prefix, sizeof prefix - 1)) {
            char *state = NULL;
            int result = sd_bus_get_property_string(bus, *name, "/org/mpris/MediaPlayer2",
                                                    "org.mpris.MediaPlayer2.Player",
                                                    "PlaybackStatus", NULL, &state);
            bool playing = result >= 0 && !strcmp(state, "Playing");
            free(state);
            if (playing)
                return true;
        }
    }
    // Keep Plasma's fail-closed behavior if its locker or PowerDevil is down.
    if (kde)
        return !have_lock || !have_power;
    if (gnome_lock) {
        // Shell's screen shield may be running before its D-Bus proxy starts.
        enum flag active = check_flag(bus, "org.gnome.ScreenSaver", "/org/gnome/ScreenSaver",
                                      "GetActive", 0);
        if (active != UNSUPPORTED)
            return active == BLOCKED;
    }
    return !have_lock && locked_hint();
}

bool session_blocked(void)
{
    sd_bus *bus = NULL;
    if (sd_bus_open_user(&bus) < 0)
        return true;
    sd_bus_set_method_call_timeout(bus, 500000);
    char **names = NULL;
    bool blocked = sd_bus_list_names(bus, &names, NULL) < 0;
    if (!blocked) {
        blocked = blocked_by_services(bus, names);
        for (char **name = names; *name; ++name)
            free(*name);
        free(names);
    }
    sd_bus_unref(bus);
    return blocked;
}
