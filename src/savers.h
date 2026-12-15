#pragma once

#include "config.h"

enum { BUILTINS = 3 };
extern const char *const builtin_names[BUILTINS];
#define CUSTOM "custom:"

// The service supplies the absolute Plasma path. Built-ins live alongside it;
// user IDs are filenames, never paths or command lines.
bool saver_path(char path[PATH_MAX], const char *plasma, const char *id);
bool custom_name(const char *name);
bool install_saver(const char *source, char id[SAVER_ID_SIZE]);
bool remove_saver(const char *id);
