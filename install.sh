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

config_dir="${XDG_CONFIG_HOME:-$HOME/.config}"
settings="$config_dir/plasmasaver/config.ini"
if [ ! -e "$settings" ]; then
    install -Dm644 config.ini "$settings"
fi
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}"
app=PlasmaSaver-ControlCenter
install -Dm755 -t "$HOME/.local/bin" "$bin/plasmasaver" "$bin/plasmasaver-toaster" \
    "$bin/plasmasaver-maze" "$bin/$app"
install -Dm644 -t "$data_dir/plasmasaver" "$bin/flurry.bmp" "$bin/toaster.bmp" "$bin/maze.bmp"
install -Dm644 "$app.svg" "$data_dir/icons/hicolor/scalable/apps/$app.svg"
# Desktop launchers don't expand $HOME or necessarily have ~/.local/bin in PATH.
mkdir -p "$data_dir/applications"
exec_path=$(printf '%s' "$HOME/.local/bin/$app" | sed 's/[%]/%%/g; s/["$`\\]/\\\\&/g; s/[\\&|]/\\&/g')
sed "s|^Exec=.*|Exec=\"$exec_path\"|" "$app.desktop" > "$data_dir/applications/$app.desktop"
install -Dm755 "$bin/plasmasaver-watch" "$HOME/.local/libexec/plasmasaver-watch"
install -Dm644 plasmasaver.service "$config_dir/systemd/user/plasmasaver.service"
systemctl --user daemon-reload
systemctl --user enable plasmasaver.service
systemctl --user restart plasmasaver.service
echo "Installed PlasmaSaver. Open PlasmaSaver Control Center from the application menu."
