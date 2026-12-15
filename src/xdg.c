#define _POSIX_C_SOURCE 200809L
#include "xdg.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

// A single private FIFO doubles as the instance lock and a wakeup for poll().
// The kernel releases the lock on exit, so no PID files or process searches
// are needed, even after a crash.
static bool take_lock(int fd, bool replace)
{
    if (flock(fd, LOCK_EX | LOCK_NB) == 0)
        return true;
    if (errno != EWOULDBLOCK || !replace)
        return false;
    if (write(fd, "q", 1) != 1)
        return false;
    for (int i = 0; i < 100; ++i) {
        nanosleep(&(struct timespec){.tv_nsec = 50000000}, NULL);
        if (flock(fd, LOCK_EX | LOCK_NB) == 0)
            return true;
        if (errno != EWOULDBLOCK)
            return false;
    }
    errno = ETIMEDOUT;
    return false;
}

int xdg_start(const char *action, int *status)
{
    bool stop = !strcmp(action, "--xdg-stop");
    bool apply = !strcmp(action, "--xdg-apply");
    const char *runtime = getenv("XDG_RUNTIME_DIR");
    *status = 0;
    if (!stop && !getenv("WAYLAND_DISPLAY"))
        return -1; // XDG Autostart also runs on X11.
    if (!runtime || runtime[0] != '/') {
        if (!stop) {
            fprintf(stderr, "XDG_RUNTIME_DIR is required for XDG Autostart\n");
            *status = 1;
        }
        return -1;
    }
    char path[PATH_MAX];
    if (snprintf(path, sizeof path, "%s/plasmasaver.fifo", runtime) >= PATH_MAX) {
        *status = 1;
        return -1;
    }
    if (!stop && mkfifo(path, 0600) && errno != EEXIST) {
        perror(path);
        *status = 1;
        return -1;
    }
    int fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        if (!stop || errno != ENOENT) {
            perror(path);
            *status = 1;
        }
        return -1;
    }
    struct stat st;
    if (fstat(fd, &st) || !S_ISFIFO(st.st_mode) || st.st_uid != getuid()) {
        fprintf(stderr, "Invalid PlasmaSaver control FIFO\n");
        *status = 1;
    } else if (!take_lock(fd, stop || apply)) {
        if (errno != EWOULDBLOCK || stop || apply) {
            perror("Cannot take over the PlasmaSaver watcher");
            *status = 1;
        }
    } else if (!stop) {
        // Discard the stop request for the previous instance.
        char buf[64];
        while (read(fd, buf, sizeof buf) > 0)
            continue;
        return fd;
    }
    close(fd);
    return -1;
}
