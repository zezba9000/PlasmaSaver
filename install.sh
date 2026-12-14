#!/bin/sh
set -eu
cd "$(dirname "$0")"

if [ "$(id -u)" = 0 ]; then
    echo "Run as your desktop user, without sudo." >&2
    exit 1
fi

if [ -f Makefile ]; then
    make all
    bin=build
else
    bin=bin
fi

unit_dir="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
install -Dm755 "$bin/plasmasaver" "$HOME/.local/bin/plasmasaver"
install -Dm755 "$bin/plasmasaver-watch" "$HOME/.local/libexec/plasmasaver-watch"
install -Dm644 plasmasaver.service "$unit_dir/plasmasaver.service"
systemctl --user daemon-reload
systemctl --user enable plasmasaver.service
systemctl --user restart plasmasaver.service
echo "Installed PlasmaSaver. Preview with: ~/.local/bin/plasmasaver --preview"
