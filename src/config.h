#pragma once

// Seconds to wait, zero when disabled, or -1 for a configuration error.
int idle_timeout(const char *service_seconds);
