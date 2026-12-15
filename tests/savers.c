#define _POSIX_C_SOURCE 200809L
#include "savers.h"

#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] != '/' || chdir(argv[1]) ||
        setenv("HOME", argv[1], 1) || unsetenv("XDG_DATA_HOME") || unsetenv("XDG_CONFIG_HOME"))
        return 1;
    struct settings s;
    char path[PATH_MAX], id[SAVER_ID_SIZE];
    const char *base = "/usr/bin/plasmasaver";
    assert(load_settings(&s, "180"));
    assert(s.enabled && s.seconds == 180 && !strcmp(s.saver, "Plasma"));
    assert(s.max_fps == 0);
    for (int i = 0; i < BUILTINS; ++i) {
        assert(!remove_saver(builtin_names[i]));
        assert(!custom_name(builtin_names[i]));
    }
    assert(saver_path(path, base, "Toaster") && !strcmp(path, "/usr/bin/plasmasaver-toaster"));
    assert(saver_path(path, base, "Maze") && !strcmp(path, "/usr/bin/plasmasaver-maze"));
    assert(!saver_path(path, base, "unknown"));
    assert(!remove_saver("custom:../plasmasaver"));
    assert(!remove_saver("custom:/bin/true"));
    assert(!remove_saver("custom:Plasma"));

    const char *source = "My saver";
    FILE *f = fopen(source, "wx");
    assert(f);
    fputs("#!/bin/sh\nexit 0\n", f);
    assert(!fclose(f));
    assert(!install_saver(source, id));
    assert(chmod(source, 0700) == 0);
    assert(install_saver(source, id));
    assert(!strcmp(id, "custom:My saver"));
    assert(!install_saver(source, id) && errno == EEXIST);
    assert(saver_path(path, base, id));
    assert(!access(path, X_OK));
    strcpy(s.saver, id);
    s.enabled = false;
    s.override_seconds = true;
    s.seconds = 5;
    s.max_fps = 30;
    assert(save_settings(&s));
    s.max_fps = 0;
    assert(load_settings(&s, "180"));
    assert(!s.enabled && s.seconds == 5 && s.max_fps == 30 && !strcmp(s.saver, id));
    s.max_fps = 0;
    assert(save_settings(&s));
    assert(load_settings(&s, "180") && s.max_fps == 0);
    assert(remove_saver(id));
    assert(!saver_path(path, base, id));
    assert(!access(source, X_OK));
    return 0;
}
