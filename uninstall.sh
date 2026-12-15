#!/bin/sh
set -eu

if [ "$(id -u)" = 0 ]; then
    echo "Run as your desktop user, without sudo." >&2
    exit 1
fi

config_dir="${XDG_CONFIG_HOME:-$HOME/.config}"
unit="$config_dir/systemd/user/plasmasaver.service"
xdg_watcher="$HOME/.local/libexec/plasmasaver-watch-xdg"
if [ -f "$xdg_watcher" ]; then
    "$xdg_watcher" --xdg-stop
    rm -f "$config_dir/autostart/plasmasaver.desktop" "$xdg_watcher"
    if [ -n "${XDG_RUNTIME_DIR:-}" ] && [ -p "$XDG_RUNTIME_DIR/plasmasaver.fifo" ]; then
        rm -f "$XDG_RUNTIME_DIR/plasmasaver.fifo"
    fi
fi
if [ -f "$unit" ]; then
    systemctl --user disable --now plasmasaver.service
    rm -f "$unit"
    systemctl --user daemon-reload
fi
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}"
app=PlasmaSaver-ControlCenter
rm -f "$HOME/.local/bin/plasmasaver" "$HOME/.local/libexec/plasmasaver-watch" \
    "$HOME/.local/bin/plasmasaver-toaster" "$HOME/.local/bin/plasmasaver-maze" \
    "$HOME/.local/bin/$app" "$data_dir/applications/$app.desktop" \
    "$data_dir/icons/hicolor/scalable/apps/$app.svg" "$data_dir/plasmasaver/flurry.bmp" \
    "$data_dir/plasmasaver/toaster.bmp" "$data_dir/plasmasaver/maze.bmp"
echo "Uninstalled PlasmaSaver."
