#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include "bus.h"
#include "config.h"
#include "idle.h"
#include "playback.h"
#include "savers.h"
#include "xdg.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>

extern char **environ;

struct session {
    struct wl_seat *seat;
    struct ext_idle_notifier_v1 *notifier;
    bool idle;
    int control;
    bool stopping;
    sd_bus *mutter;
    uint64_t timeout_ms;
    uint32_t idle_watch, active_watch;
};

static void global(void *data, struct wl_registry *registry, uint32_t name,
                   const char *interface, uint32_t version)
{
    (void)version;
    struct session *session = data;
    if (!session->seat && !strcmp(interface, wl_seat_interface.name))
        session->seat = wl_registry_bind(registry, name, &wl_seat_interface, 1);
    if (!session->notifier && !strcmp(interface, ext_idle_notifier_v1_interface.name))
        session->notifier = wl_registry_bind(registry, name, &ext_idle_notifier_v1_interface, 1);
}

static void removed(void *data, struct wl_registry *registry, uint32_t name)
{
    (void)data;
    (void)registry;
    (void)name;
}

static void idled(void *data, struct ext_idle_notification_v1 *notification)
{
    (void)notification;
    ((struct session *)data)->idle = true;
}

static void resumed(void *data, struct ext_idle_notification_v1 *notification)
{
    (void)notification;
    ((struct session *)data)->idle = false;
}

static const char monitor[] = "org.gnome.Mutter.IdleMonitor";
static const char core[] = "/org/gnome/Mutter/IdleMonitor/Core";

static int watch_fired(sd_bus_message *message, void *data, sd_bus_error *error)
{
    (void)error;
    struct session *session = data;
    uint32_t id;
    if (sd_bus_message_read(message, "u", &id) <= 0 || !id)
        return 0;
    if (id == session->idle_watch)
        session->idle = true;
    else if (id == session->active_watch) {
        session->active_watch = 0; // Mutter removes an activity watch after one use.
        session->idle = false;
    }
    return 0;
}

static int add_watch(struct session *session, bool idle)
{
    sd_bus_message *reply = NULL;
    uint32_t *id = idle ? &session->idle_watch : &session->active_watch;
    int result = sd_bus_call_method(session->mutter, monitor, core, monitor,
                                    idle ? "AddIdleWatch" : "AddUserActiveWatch",
                                    NULL, &reply, idle ? "t" : "", session->timeout_ms);
    if (result >= 0)
        result = sd_bus_message_read(reply, "u", id) > 0 && *id ? 0 : -EBADMSG;
    sd_bus_message_unref(reply);
    return result;
}

static int start_mutter(struct session *session)
{
    int result = sd_bus_open_user(&session->mutter);
    if (result < 0)
        return result;
    sd_bus_set_method_call_timeout(session->mutter, 2000000);
    result = sd_bus_match_signal(session->mutter, NULL, monitor, core, monitor,
                                 "WatchFired", watch_fired, session);
    return result < 0 ? result : add_watch(session, true);
}

static bool confirm_idle(struct session *session)
{
    // Input could have arrived between WatchFired and AddUserActiveWatch.
    sd_bus_message *reply = NULL;
    uint64_t ms;
    int result = sd_bus_call_method(session->mutter, monitor, core, monitor,
                                    "GetIdletime", NULL, &reply, "");
    bool ok = result >= 0 && sd_bus_message_read(reply, "t", &ms) > 0;
    session->idle = ok && ms >= session->timeout_ms;
    sd_bus_message_unref(reply);
    return ok;
}

static bool wait_session(struct wl_display *display, struct session *session, int timeout)
{
    sd_bus *bus = session->mutter;
    struct pollfd fds[] = {
        {.fd = wl_display_get_fd(display), .events = POLLIN},
        {.fd = bus ? sd_bus_get_fd(bus) : -1, .events = POLLIN},
        {.fd = session->control, .events = POLLIN}
    };
    // A synchronous method call may already have queued a WatchFired signal.
    if (bus) {
        uint64_t queued;
        if (fds[1].fd < 0 || sd_bus_get_n_queued_read(bus, &queued) < 0)
            return false;
        if (queued)
            timeout = 0;
    }
    int ready;
    do {
        ready = poll(fds, 3, timeout);
    } while (ready < 0 && errno == EINTR);
    if (ready > 0 && fds[2].revents) {
        session->stopping = true;
        return false;
    }
    if (ready < 0 || (fds[0].revents && wl_display_dispatch(display) < 0))
        return false;
    if (bus) {
        int result;
        while ((result = sd_bus_process(bus, NULL)) > 0)
            continue;
        if (result < 0 || !sd_bus_is_open(bus))
            return false;
        if (session->idle && !session->active_watch && add_watch(session, false) < 0)
            return false;
    }
    return true;
}

static void stop_saver(pid_t pid)
{
    kill(pid, SIGTERM);
    // A user-installed saver may ignore SIGTERM. Don't stall future wakeups.
    for (int i = 0; i < 25; ++i) {
        if (waitpid(pid, NULL, WNOHANG) == pid)
            return;
        nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
    }
    kill(pid, SIGKILL);
    while (waitpid(pid, NULL, 0) < 0 && errno == EINTR)
        continue;
}

static int watch(struct wl_display *display, struct session *session, char **command)
{
    pid_t child = 0;
    bool dismissed = false;
    for (;;) {
        // No timer, D-Bus traffic or SDL context while the user is active.
        int timeout = !session->idle || dismissed ? -1 : child ? 2000 : 15000;
        if (!wait_session(display, session, timeout))
            break;
        if (!session->idle) {
            if (child)
                stop_saver(child);
            child = 0;
            dismissed = false;
            continue;
        }
        if (dismissed)
            continue;
        if (child && waitpid(child, NULL, WNOHANG) == child) {
            child = 0;
            dismissed = true;
            continue;
        }
        if (session_blocked()) {
            if (child)
                stop_saver(child);
            child = 0;
            continue;
        }
        if (!child) {
            // Drain a possible resume that arrived during the D-Bus calls.
            if (session->mutter ? !confirm_idle(session) : wl_display_roundtrip(display) < 0)
                break;
            if (!session->idle)
                continue;
            int error = posix_spawn(&child, command[0], NULL, NULL, command, environ);
            if (error) {
                fprintf(stderr, "Cannot launch %s: %s\n", command[0], strerror(error));
                return 1;
            }
        }
    }
    if (child)
        stop_saver(child);
    if (session->stopping)
        return 0;
    fprintf(stderr, "Lost connection to the compositor or idle monitor\n");
    return 1;
}

int main(int argc, char **argv)
{
    bool stop = argc == 2 && !strcmp(argv[1], "--xdg-stop");
    if (argc != 3 && !stop) {
        fprintf(stderr, "Usage: plasmasaver-watch IDLE_SECONDS|--xdg|--xdg-apply /path/to/plasmasaver\n"
                        "       plasmasaver-watch --xdg-stop\n");
        return 2;
    }
    bool apply = !strcmp(argv[1], "--xdg-apply");
    int control = -1;
    if (stop || apply || !strcmp(argv[1], "--xdg")) {
        int result;
        control = xdg_start(argv[1], &result);
        if (control < 0)
            return result;
        setenv("SDL_VIDEO_DRIVER", "wayland", 1);
    }
    struct settings settings;
    if (!load_settings(&settings, control >= 0 ? "180" : argv[1]))
        return 2;
    if (!settings.enabled || settings.seconds <= 5) {
        fprintf(stderr, "PlasmaSaver automatic activation disabled\n");
        return 0;
    }
    char path[PATH_MAX];
    if (!saver_path(path, argv[2], settings.saver)) {
        fprintf(stderr, "Unavailable screensaver: %s\n", settings.saver);
        return 2;
    }
    char *command[] = {path, NULL};
    // Apply is invoked synchronously by the installer or Control Center.
    // The normal autostart and systemd launches stay in the foreground.
    if (apply && daemon(0, 0) < 0) {
        perror("Cannot start PlasmaSaver watcher");
        return 1;
    }
    struct wl_display *display = wl_display_connect(NULL);
    if (!display) {
        fprintf(stderr, "Cannot connect to Wayland\n");
        return 1;
    }
    struct session session = {.timeout_ms = (uint64_t)settings.seconds * 1000, .control = control};
    struct wl_registry *registry = wl_display_get_registry(display);
    const struct wl_registry_listener globals = {global, removed};
    wl_registry_add_listener(registry, &globals, &session);
    int status = 1;
    struct ext_idle_notification_v1 *notification = NULL;
    if (wl_display_roundtrip(display) < 0)
        goto done;
    static const struct ext_idle_notification_v1_listener events = {idled, resumed};
    if (session.seat && session.notifier) {
        // The regular notification respects visible surfaces' idle inhibitors.
        notification = ext_idle_notifier_v1_get_idle_notification(
            session.notifier, (uint32_t)session.timeout_ms, session.seat);
        if (!notification || ext_idle_notification_v1_add_listener(notification, &events, &session) < 0 ||
            wl_display_flush(display) < 0)
            goto done;
        fprintf(stderr, "Using Wayland ext-idle-notify-v1\n");
    } else {
        int result = start_mutter(&session);
        if (result < 0) {
            // Do not restart indefinitely on desktops without either protocol.
            if (result == -EHOSTUNREACH || result == -ENOSYS || result == -EOPNOTSUPP) {
                fprintf(stderr, "Neither Wayland ext-idle-notify-v1 nor GNOME Mutter idle monitoring is available\n");
                status = 2;
            } else {
                fprintf(stderr, "Cannot start GNOME Mutter idle monitor: %s\n", strerror(-result));
            }
            goto done;
        }
        fprintf(stderr, "Using GNOME Mutter idle monitor\n");
    }
    status = watch(display, &session, command);
done:
    // Mutter removes all watches owned by this connection when it closes.
    sd_bus_close(session.mutter);
    sd_bus_unref(session.mutter);
    if (notification)
        ext_idle_notification_v1_destroy(notification);
    if (session.notifier)
        ext_idle_notifier_v1_destroy(session.notifier);
    if (session.seat)
        wl_seat_destroy(session.seat);
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return status;
}
