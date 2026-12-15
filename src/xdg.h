#pragma once

// Returns a pollable control fd, or -1 to exit with the supplied status.
int xdg_start(const char *action, int *status);
