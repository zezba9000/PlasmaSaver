#define _POSIX_C_SOURCE 200809L
#include "savers.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

const char *const builtin_names[BUILTINS] = {"Plasma", "Toaster", "Maze"};

bool custom_name(const char *name)
{
    size_t n = strlen(name);
    if (!n || n > NAME_MAX || name[0] == '.' || isspace((unsigned char)name[0]) ||
        isspace((unsigned char)name[n-1]) || strpbrk(name, "/#;"))
        return false;
    for (size_t i = 0; i < n; ++i)
        if (iscntrl((unsigned char)name[i]))
            return false;
    for (int i = 0; i < BUILTINS; ++i)
        if (!strcasecmp(name, builtin_names[i]))
            return false;
    return true;
}

static bool custom_path(char path[PATH_MAX], const char *id, bool create)
{
    if (strncmp(id, CUSTOM, strlen(CUSTOM)) || !custom_name(id + strlen(CUSTOM))) {
        errno = EINVAL;
        return false;
    }
    if (!user_dir(path, true, create))
        return false;
    strcat(path, id + strlen(CUSTOM));
    return true;
}

bool saver_path(char path[PATH_MAX], const char *plasma, const char *id)
{
    static const char *const suffix[BUILTINS] = {"", "-toaster", "-maze"};
    for (int i = 0; i < BUILTINS; ++i) {
        if (!strcasecmp(id, builtin_names[i]))
            return snprintf(path, PATH_MAX, "%s%s", plasma, suffix[i]) < PATH_MAX;
    }
    struct stat st;
    return custom_path(path, id, false) && lstat(path, &st) == 0 &&
           S_ISREG(st.st_mode) && access(path, X_OK) == 0;
}

bool install_saver(const char *source, char id[SAVER_ID_SIZE])
{
    const char *base = strrchr(source, '/');
    base = base ? base + 1 : source;
    if (!custom_name(base)) {
        errno = EINVAL;
        return false;
    }
    char path[PATH_MAX], name[SAVER_ID_SIZE] = CUSTOM;
    strcat(name, base);
    if (!custom_path(path, name, true))
        return false;

    struct stat st;
    if (stat(source, &st) || access(source, X_OK))
        return false;
    if (!S_ISREG(st.st_mode) || !st.st_size) {
        errno = EINVAL;
        return false;
    }
    int in = open(source, O_RDONLY);
    if (in < 0)
        return false;
    // Never overwrite an existing saver or expose a partial copy as executable.
    int out = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (out < 0) {
        close(in);
        return false;
    }
    char buf[65536];
    ssize_t n;
    while ((n = read(in, buf, sizeof buf)) > 0) {
        ssize_t written = write(out, buf, n);
        if (written != n) {
            if (written >= 0)
                errno = EIO;
            break;
        }
    }
    bool ok = n == 0 && fchmod(out, 0700) == 0;
    if (close(out))
        ok = false;
    int error = errno;
    close(in);
    if (!ok) {
        unlink(path);
        errno = error;
        return false;
    }
    strcpy(id, name);
    return true;
}

bool remove_saver(const char *id)
{
    char path[PATH_MAX];
    return custom_path(path, id, false) && unlink(path) == 0;
}
