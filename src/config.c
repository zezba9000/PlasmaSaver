#define _POSIX_C_SOURCE 200809L

#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static int parse_seconds(const char *text)
{
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno || end == text || *end || value > UINT32_MAX / 1000) {
        fprintf(stderr, "Invalid idle timeout: %s\n", text);
        return -1;
    }
    return value <= 5 ? 0 : (int)value;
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

int idle_timeout(const char *service_seconds)
{
    int seconds = parse_seconds(service_seconds);
    if (seconds <= 0)
        return seconds;

    const char *base = getenv("XDG_CONFIG_HOME");
    bool use_home = !base || *base != '/';
    if (use_home)
        base = getenv("HOME");
    if (!base || !*base)
        return seconds;
    char path[PATH_MAX];
    if (snprintf(path, sizeof path, "%s%s/plasmasaver/config.ini", base,
                 use_home ? "/.config" : "") >= PATH_MAX) {
        fprintf(stderr, "PlasmaSaver config path is too long\n");
        return -1;
    }
    FILE *file = fopen(path, "r");
    if (!file) {
        if (errno == ENOENT)
            return seconds;
        perror(path);
        return -1;
    }

    bool enabled = true, general = true;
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
            seconds = -1;
            break;
        }
        *value++ = '\0';
        key = trim(key);
        value = trim(value);
        if (!strcasecmp(key, "Enable") || !strcasecmp(key, "Enabled")) {
            if (!strcasecmp(value, "true"))
                enabled = true;
            else if (!strcasecmp(value, "false"))
                enabled = false;
            else {
                fprintf(stderr, "%s: Enable must be true or false\n", path);
                seconds = -1;
                break;
            }
        } else if (!strcasecmp(key, "IdleSeconds")) {
            seconds = parse_seconds(value);
            if (seconds < 0)
                break;
        }
    }
    if (ferror(file)) {
        perror(path);
        seconds = -1;
    }
    free(line);
    fclose(file);
    return enabled || seconds < 0 ? seconds : 0;
}
