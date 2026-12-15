#pragma once

#include <stdbool.h>
#include <limits.h>

#define MAX_SECONDS 4294967
#define FPS_LIMIT 1000
#define SAVER_ID_SIZE 263  // "custom:" + up to 255 filename bytes + NUL

struct settings {
    bool enabled;
    bool override_seconds;
    int seconds;
    int max_fps;  // 0 follows the display; VSync is always enabled.
    char saver[SAVER_ID_SIZE];
};

int parse_max_fps(const char *text);
bool load_settings(struct settings *settings, const char *service_seconds);
bool save_settings(const struct settings *settings);
bool user_dir(char path[PATH_MAX], bool data, bool create);
