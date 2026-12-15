#define _POSIX_C_SOURCE 200809L

#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static int parse_seconds(const char *text)
{
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno || end == text || *end || value > MAX_SECONDS) {
        fprintf(stderr, "Invalid idle timeout: %s\n", text);
        return -1;
    }
    return value < 0 ? 0 : (int)value;
}

int parse_max_fps(const char *text)
{
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno || end == text || *end || value < 0 || value > FPS_LIMIT) {
        fprintf(stderr, "MaxFPS must be an integer from 0 to %d\n", FPS_LIMIT);
        return -1;
    }
    return (int)value;
}

static char *trim(char *text)
{
    while (isspace((unsigned char)*text))
        ++text;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return text;
}

bool user_dir(char path[PATH_MAX], bool data, bool create)
{
    const char *base = getenv(data ? "XDG_DATA_HOME" : "XDG_CONFIG_HOME");
    const char *suffix = "";
    if (!base || *base != '/') {
        base = getenv("HOME");
        suffix = data ? "/.local/share" : "/.config";
    }
    if (!base || *base != '/') {
        errno = EINVAL;
        return false;
    }
    if (snprintf(path, PATH_MAX, "%s%s/plasmasaver/%s", base, suffix,
                 data ? "savers/" : "") >= PATH_MAX - SAVER_ID_SIZE) {
        errno = ENAMETOOLONG;
        return false;
    }
    if (create) {
        for (char *p = path + 1; (p = strchr(p, '/')); ++p) {
            *p = '\0';
            int rc = mkdir(path, 0700);
            *p = '/';
            if (rc && errno != EEXIST)
                return false;
        }
    }
    return true;
}

bool load_settings(struct settings *settings, const char *service_seconds)
{
    int seconds = parse_seconds(service_seconds);
    if (seconds < 0)
        return false;
    *settings = (struct settings){.enabled = true, .seconds = seconds, .saver = "Plasma"};
    if (seconds <= 5)
        return true;

    char path[PATH_MAX];
    if (!user_dir(path, false, false))
        return false;
    strcat(path, "config.ini");
    FILE *file = fopen(path, "r");
    if (!file) {
        if (errno == ENOENT)
            return true;
        perror(path);
        return false;
    }

    bool general = true, valid = true;
    char *line = NULL;
    size_t size = 0;
    while (getline(&line, &size, file) >= 0) {
        line[strcspn(line, "#;")] = '\0';
        char *key = trim(line);
        if (*key == '[') {
            general = !strcasecmp(key, "[General]");
            continue;
        }
        if (!general || !*key)
            continue;
        char *value = strchr(key, '=');
        if (!value) {
            fprintf(stderr, "%s: expected key=value: %s\n", path, key);
            valid = false;
            break;
        }
        *value++ = '\0';
        key = trim(key);
        value = trim(value);
        if (!strcasecmp(key, "Enable") || !strcasecmp(key, "Enabled")) {
            if (!strcasecmp(value, "true"))
                settings->enabled = true;
            else if (!strcasecmp(value, "false"))
                settings->enabled = false;
            else {
                fprintf(stderr, "%s: Enable must be true or false\n", path);
                valid = false;
                break;
            }
        } else if (!strcasecmp(key, "IdleSeconds")) {
            settings->override_seconds = true;
            settings->seconds = parse_seconds(value);
            if (settings->seconds < 0) {
                valid = false;
                break;
            }
        } else if (!strcasecmp(key, "MaxFPS")) {
            settings->max_fps = parse_max_fps(value);
            if (settings->max_fps < 0) {
                valid = false;
                break;
            }
        } else if (!strcasecmp(key, "Saver")) {
            if (!*value || strlen(value) >= sizeof settings->saver) {
                fprintf(stderr, "%s: invalid saver name\n", path);
                valid = false;
                break;
            }
            strcpy(settings->saver, value);
        }
    }
    if (ferror(file)) {
        perror(path);
        valid = false;
    }
    free(line);
    fclose(file);
    return valid;
}

bool save_settings(const struct settings *settings)
{
    char path[PATH_MAX], temp[PATH_MAX];
    if (!user_dir(path, false, true))
        return false;
    strcpy(temp, path);
    strcat(temp, "config.XXXXXX");
    strcat(path, "config.ini");
    int fd = mkstemp(temp);
    if (fd < 0)
        return false;
    bool ok = dprintf(fd, "[General]\nEnable=%s\nSaver=%s\nMaxFPS=%d\n",
                      settings->enabled ? "true" : "false", settings->saver, settings->max_fps) >= 0;
    if (settings->override_seconds)
        ok = ok && dprintf(fd, "IdleSeconds=%d\n", settings->seconds) >= 0;
    if (close(fd) == 0 && ok && rename(temp, path) == 0)
        return true;
    int error = errno;
    unlink(temp);
    errno = error;
    return false;
}
