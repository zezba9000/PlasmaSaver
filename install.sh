#!/bin/sh
set -eu
cd "$(dirname "$0")"

usage() {
    echo "Usage: ./install.sh [--systemd | --xdg]"
    echo "  --systemd  Install the systemd user service (default)."
    echo "  --xdg      Use XDG Autostart instead, without systemctl."
}

if [ "$#" -gt 1 ]; then
    usage >&2
    exit 2
fi
case "${1:-}" in
    ''|--systemd) mode=systemd ;;
    --xdg) mode=xdg ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
esac

if [ "$(id -u)" = 0 ]; then
    echo "Run as your desktop user, without sudo." >&2
    exit 1
fi

config_dir="${XDG_CONFIG_HOME:-$HOME/.config}"
unit="$config_dir/systemd/user/plasmasaver.service"
autostart="$config_dir/autostart/plasmasaver.desktop"
watcher="$HOME/.local/libexec/plasmasaver-watch"
xdg_watcher="${watcher}-xdg"
if { [ "$mode" = xdg ] && [ -e "$unit" ]; } ||
   { [ "$mode" = systemd ] && [ -e "$xdg_watcher" ]; }; then
    echo "Run ./uninstall.sh before switching startup modes. Your settings will be kept." >&2
    exit 1
fi
if [ "$mode" = systemd ] && ! command -v systemctl >/dev/null 2>&1; then
    echo "systemctl not found. For XDG Autostart use ./install.sh --xdg." >&2
    exit 1
fi

if [ -f Makefile ]; then
    make all
    bin=build
else
    bin=bin
    # Check the prebuilt watcher's dynamic libraries without starting a session.
    if [ "$mode" = xdg ] && ! error=$("$bin/plasmasaver-watch" 0 /dev/null 2>&1); then
        echo "$error" >&2
        echo "This watcher's runtime is unavailable. Build from source with basu or elogind." >&2
        exit 1
    fi
fi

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
desktop_path() {
    printf '%s' "$1" | sed 's/[%]/%%/g; s/["$`\\]/\\\\&/g'
}
mkdir -p "$data_dir/applications"
exec_path=$(desktop_path "$HOME/.local/bin/$app" | sed 's/[\\&|]/\\&/g')
sed "s|^Exec=.*|Exec=\"$exec_path\"|" "$app.desktop" > "$data_dir/applications/$app.desktop"
if [ "$mode" = xdg ]; then
    install -Dm755 "$bin/plasmasaver-watch" "$xdg_watcher"
    mkdir -p "$config_dir/autostart"
    cat > "$autostart" <<EOF
[Desktop Entry]
Type=Application
Name=PlasmaSaver
Exec="$(desktop_path "$xdg_watcher")" --xdg "$(desktop_path "$HOME/.local/bin/plasmasaver")"
Terminal=false
NoDisplay=true
EOF
    if [ -n "${WAYLAND_DISPLAY:-}" ] && [ -n "${XDG_RUNTIME_DIR:-}" ]; then
        "$xdg_watcher" --xdg-apply "$HOME/.local/bin/plasmasaver"
    else
        echo "XDG Autostart configured for your next Wayland login."
    fi
else
    install -Dm755 "$bin/plasmasaver-watch" "$watcher"
    install -Dm644 plasmasaver.service "$unit"
    systemctl --user daemon-reload
    systemctl --user enable plasmasaver.service
    systemctl --user restart plasmasaver.service
fi
echo "Installed PlasmaSaver. Open PlasmaSaver Control Center from the application menu."
