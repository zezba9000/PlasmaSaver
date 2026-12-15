#!/bin/sh
set -eu

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export HOME="$tmp" XDG_CONFIG_HOME="$tmp/config"
export WAYLAND_DISPLAY="$tmp/no-compositor"
unset WAYLAND_SOCKET
file="$XDG_CONFIG_HOME/plasmasaver/config.ini"
mkdir -p "$(dirname "$file")"

# Disabled watchers exit successfully before accessing Wayland. Enabled
# watchers reach the deliberately missing display; invalid settings exit 2.
expect() {
    status=0
    build/plasmasaver-watch "$2" /bin/false 2>"$tmp/log" || status=$?
    if [ "$status" != "$1" ]; then
        cat "$tmp/log" >&2
        echo "Expected status $1, got $status for timeout $2" >&2
        exit 1
    fi
}

expect 1 180
expect 0 5
expect 0 0
expect 0 -1
expect 1 6
expect 2 invalid
cp config.ini "$file"
expect 1 180
printf '[General]\nEnable=false\nIdleSeconds=180\n' > "$file"
expect 0 180
printf '[General]\nEnable=true\nIdleSeconds=5\n' > "$file"
expect 0 180
printf '[General]\nIdleSeconds=6\n' > "$file"
expect 1 180
expect 0 5
printf '[General]\nEnable=unknown\n' > "$file"
expect 2 180
for fps in 0 1 60 144 1000; do
    printf '[General]\nEnable=false\nMaxFPS=%s\n' "$fps" > "$file"
    expect 0 180
done
for fps in -1 1001 30fps 1.5 ''; do
    printf '[General]\nEnable=false\nMaxFPS=%s\n' "$fps" > "$file"
    expect 2 180
done
unset XDG_CONFIG_HOME
mkdir -p "$HOME/.config/plasmasaver"
printf '[General]\nEnable = false\n' > "$HOME/.config/plasmasaver/config.ini"
expect 0 180

mkdir "$tmp/ui-home"
build/test-savers "$tmp/ui-home"
