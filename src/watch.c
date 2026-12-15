#define _POSIX_C_SOURCE 200809L

#include "config.h"
#include "idle.h"
#include "playback.h"
#include "savers.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <wayland-client.h>

extern char **environ;

struct session {
    struct wl_seat *seat;
    struct ext_idle_notifier_v1 *notifier;
    bool idle;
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
    struct pollfd fd = {.fd = wl_display_get_fd(display), .events = POLLIN};
    pid_t child = 0;
    bool dismissed = false;
    for (;;) {
        // No timer, D-Bus traffic or SDL context while the user is active.
        int timeout = !session->idle || dismissed ? -1 : child ? 2000 : 15000;
        int ready = poll(&fd, 1, timeout);
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready < 0 || (ready && wl_display_dispatch(display) < 0))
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
            if (wl_display_roundtrip(display) < 0)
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
    fprintf(stderr, "Lost connection to the Wayland compositor\n");
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: plasmasaver-watch IDLE_SECONDS /path/to/plasmasaver\n");
        return 2;
    }
    struct settings settings;
    if (!load_settings(&settings, argv[1]))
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
    struct wl_display *display = wl_display_connect(NULL);
    if (!display) {
        fprintf(stderr, "Cannot connect to Wayland\n");
        return 1;
    }
    struct session session = {0};
    struct wl_registry *registry = wl_display_get_registry(display);
    const struct wl_registry_listener globals = {global, removed};
    wl_registry_add_listener(registry, &globals, &session);
    if (wl_display_roundtrip(display) < 0 || !session.seat || !session.notifier) {
        fprintf(stderr, "Wayland seat and ext-idle-notify-v1 are required\n");
        return 1;
    }
    // The regular notification, unlike input-only notifications, respects
    // idle inhibitors held by visible Wayland surfaces such as video players.
    struct ext_idle_notification_v1 *notification =
        ext_idle_notifier_v1_get_idle_notification(session.notifier, (uint32_t)settings.seconds * 1000,
                                                   session.seat);
    const struct ext_idle_notification_v1_listener events = {idled, resumed};
    ext_idle_notification_v1_add_listener(notification, &events, &session);
    if (wl_display_flush(display) < 0)
        return 1;
    int status = watch(display, &session, command);
    ext_idle_notification_v1_destroy(notification);
    ext_idle_notifier_v1_destroy(session.notifier);
    wl_seat_destroy(session.seat);
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return status;
}
