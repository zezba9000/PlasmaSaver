CC ?= cc
PKG_CONFIG ?= pkg-config
VERSION := $(file <VERSION)
libexecdir ?= /usr/libexec
CFLAGS ?= -O2
WARN = -std=c11 -Wall -Wextra -Wpedantic
SDL_FLAGS = $(shell $(PKG_CONFIG) --cflags --libs sdl3) -lm
TTF_FLAGS ?= $(shell $(PKG_CONFIG) --cflags --libs sdl3-ttf)
APP_FLAGS = $(CPPFLAGS) -DPLASMASAVER_VERSION='"$(VERSION)"' $(CFLAGS) $(WARN)
APPS = build/plasmasaver build/plasmasaver-toaster build/plasmasaver-maze build/PlasmaSaver-ControlCenter
ART = build/flurry.bmp build/toaster.bmp build/maze.bmp
SETTINGS = src/config.c src/config.h src/savers.c src/savers.h
# The same sd-bus API is available without systemd on e.g. Alpine and Void.
ifndef SD_BUS
SD_BUS := $(shell for p in libsystemd libelogind basu; do \
	$(PKG_CONFIG) --exists $$p && { echo $$p; break; }; done)
endif
WATCH_FLAGS = $(shell $(PKG_CONFIG) --cflags --libs wayland-client $(SD_BUS))
ifeq ($(SD_BUS),basu)
WATCH_FLAGS += -DUSE_BASU
else ifeq ($(SD_BUS),libelogind)
WATCH_FLAGS += -DUSE_ELOGIND
endif
IDLE_XML := $(shell $(PKG_CONFIG) --variable=pkgdatadir wayland-protocols)/staging/ext-idle-notify/ext-idle-notify-v1.xml

.PHONY: all check check-session check-install install clean
all: $(APPS) build/plasmasaver-watch $(ART)

build:
	mkdir -p $@

build/idle.h: $(wildcard $(IDLE_XML)) | build
	wayland-scanner client-header $(IDLE_XML) $@

build/idle.c: $(wildcard $(IDLE_XML)) | build
	wayland-scanner private-code $(IDLE_XML) $@

build/plasmasaver: src/flurry.c
build/plasmasaver-toaster: src/toaster.c
build/plasmasaver-maze: src/maze.c
build/plasmasaver build/plasmasaver-toaster build/plasmasaver-maze: src/main.c src/effect.h src/config.c src/config.h VERSION | build
	$(CC) $(APP_FLAGS) $(filter %.c,$^) $(LDFLAGS) $(SDL_FLAGS) -o $@

build/PlasmaSaver-ControlCenter: src/control.c src/ui.c src/ui.h $(SETTINGS) VERSION | build $(ART)
	$(CC) $(APP_FLAGS) $(filter %.c,$^) $(LDFLAGS) $(TTF_FLAGS) $(SDL_FLAGS) -o $@

build/plasmasaver-watch: src/watch.c src/xdg.c src/xdg.h src/bus.h $(SETTINGS) src/playback.c src/playback.h build/idle.c build/idle.h
	@test -n "$(SD_BUS)" || { echo "Install the development files for libsystemd, libelogind or basu." >&2; exit 1; }
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -Ibuild $(filter %.c,$^) $(LDFLAGS) $(WATCH_FLAGS) -o $@

build/frame-%: tests/frame.c src/%.c src/effect.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -Isrc $(filter %.c,$^) $(LDFLAGS) $(SDL_FLAGS) -o $@

build/%.bmp: build/frame-%
	$< 3 $@

build/test-savers: tests/savers.c $(SETTINGS) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -Isrc $(filter %.c,$^) $(LDFLAGS) -o $@

check: all build/test-savers build/frame-flurry build/frame-toaster build/frame-maze
	build/frame-flurry
	build/frame-toaster
	build/frame-maze
	sh tests/settings.sh

# Optional integration tests: no logged-in desktop or running user service needed.
build/idle-server.h: $(wildcard $(IDLE_XML)) | build
	wayland-scanner server-header $(IDLE_XML) $@

build/idle-display: tests/idle-display.c build/idle.c build/idle-server.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -Ibuild $(filter %.c,$^) $(LDFLAGS) $(shell $(PKG_CONFIG) --cflags --libs wayland-server) -o $@

check-session: build/plasmasaver-watch build/idle-display
	dbus-run-session -- python3 tests/session.py

check-install: all build/idle-display
	dbus-run-session -- python3 tests/install.py

# Stage system packages only. The desktop user's install.sh keeps its own paths.
install: all
	test -n "$(DESTDIR)" || { echo "Set DESTDIR for packaging or run ./install.sh" >&2; exit 1; }
	install -Dm755 -t "$(DESTDIR)/usr/bin" $(APPS)
	install -Dm755 build/plasmasaver-watch "$(DESTDIR)$(libexecdir)/plasmasaver-watch"
	sed -e 's|%h/\.local/libexec/|$(libexecdir)/|' -e 's|%h/\.local/bin/|/usr/bin/|' \
		plasmasaver.service > build/plasmasaver.service
	install -Dm644 build/plasmasaver.service "$(DESTDIR)/usr/lib/systemd/user/plasmasaver.service"
	install -Dm644 -t "$(DESTDIR)/usr/share/plasmasaver" config.ini $(ART)
	install -Dm644 -t "$(DESTDIR)/usr/share/applications" PlasmaSaver-ControlCenter.desktop
	install -Dm644 -t "$(DESTDIR)/usr/share/icons/hicolor/scalable/apps" PlasmaSaver-ControlCenter.svg
	install -Dm644 README.md "$(DESTDIR)/usr/share/doc/plasmasaver/README.md"

clean:
	rm -rf build
