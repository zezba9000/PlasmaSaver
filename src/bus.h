#pragma once

#if defined(USE_BASU)
#include <basu/sd-bus.h>
#elif defined(USE_ELOGIND)
#include <elogind/sd-bus.h>
#else
#include <systemd/sd-bus.h>
#endif
