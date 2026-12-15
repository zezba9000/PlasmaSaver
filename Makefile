CC ?= cc
PKG_CONFIG ?= pkg-config
VERSION := $(file <VERSION)
libexecdir ?= /usr/libexec
CFLAGS ?= -O2
WARN = -std=c11 -Wall -Wextra -Wpedantic
SDL_FLAGS = $(shell $(PKG_CONFIG) --cflags --libs sdl3) -lm
WATCH_FLAGS = $(shell $(PKG_CONFIG) --cflags --libs wayland-client libsystemd)
IDLE_XML := $(shell $(PKG_CONFIG) --variable=pkgdatadir wayland-protocols)/staging/ext-idle-notify/ext-idle-notify-v1.xml

.PHONY: all check install clean
all: build/plasmasaver build/plasmasaver-watch

build:
	mkdir -p $@

build/idle.h: $(wildcard $(IDLE_XML)) | build
	wayland-scanner client-header $(IDLE_XML) $@

build/idle.c: $(wildcard $(IDLE_XML)) | build
	wayland-scanner private-code $(IDLE_XML) $@

build/plasmasaver: src/main.c src/flurry.c src/flurry.h VERSION | build
	$(CC) $(CPPFLAGS) -DPLASMASAVER_VERSION='"$(VERSION)"' $(CFLAGS) $(WARN) $(filter %.c,$^) $(LDFLAGS) $(SDL_FLAGS) -o $@

build/plasmasaver-watch: src/watch.c src/config.c src/config.h src/playback.c src/playback.h build/idle.c build/idle.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -Ibuild $(filter %.c,$^) $(LDFLAGS) $(WATCH_FLAGS) -o $@

build/frame: tests/frame.c src/flurry.c src/flurry.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -Isrc $(filter %.c,$^) $(LDFLAGS) $(SDL_FLAGS) -o $@

check: all build/frame
	build/frame
	sh tests/settings.sh

# Stage system packages only. The desktop user's install.sh keeps its own paths.
install: all
	test -n "$(DESTDIR)" || { echo "Set DESTDIR for packaging or run ./install.sh" >&2; exit 1; }
	install -Dm755 build/plasmasaver "$(DESTDIR)/usr/bin/plasmasaver"
	install -Dm755 build/plasmasaver-watch "$(DESTDIR)$(libexecdir)/plasmasaver-watch"
	sed -e 's|%h/\.local/libexec/|$(libexecdir)/|' -e 's|%h/\.local/bin/|/usr/bin/|' \
		plasmasaver.service > build/plasmasaver.service
	install -Dm644 build/plasmasaver.service "$(DESTDIR)/usr/lib/systemd/user/plasmasaver.service"
	install -Dm644 config.ini "$(DESTDIR)/usr/share/plasmasaver/config.ini"
	install -Dm644 README.md "$(DESTDIR)/usr/share/doc/plasmasaver/README.md"

clean:
	rm -rf build
