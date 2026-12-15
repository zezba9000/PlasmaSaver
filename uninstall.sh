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
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}"
app=PlasmaSaver-ControlCenter
rm -f "$HOME/.local/bin/plasmasaver" "$HOME/.local/libexec/plasmasaver-watch" \
    "$HOME/.local/bin/plasmasaver-toaster" "$HOME/.local/bin/plasmasaver-maze" \
    "$HOME/.local/bin/$app" "$data_dir/applications/$app.desktop" \
    "$data_dir/icons/hicolor/scalable/apps/$app.svg" "$data_dir/plasmasaver/flurry.bmp" \
    "$data_dir/plasmasaver/toaster.bmp" "$data_dir/plasmasaver/maze.bmp"
systemctl --user daemon-reload
echo "Uninstalled PlasmaSaver."
