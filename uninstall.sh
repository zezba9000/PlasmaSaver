#!/bin/sh
set -eu

if [ "$(id -u)" = 0 ]; then
    echo "Run as your desktop user, without sudo." >&2
    exit 1
fi

unit="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user/plasmasaver.service"
if [ -f "$unit" ]; then
    systemctl --user disable --now plasmasaver.service
    rm -f "$unit"
fi
rm -f "$HOME/.local/bin/plasmasaver" "$HOME/.local/libexec/plasmasaver-watch"
systemctl --user daemon-reload
echo "Uninstalled PlasmaSaver."
