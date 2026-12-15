# PlasmaSaver

A small C screensaver for KDE Plasma 6 on Wayland. Four moving streams of
light leave twisting, translucent trails. The renderer uses SDL3 textures,
additive blending and `SDL_RenderGeometry` with no graphics-API-specific code.
It opens one fullscreen window and caps animation at 60 FPS.

## Build and preview

On Fedora, install the build dependencies:

```sh
sudo dnf install gcc make pkgconf-pkg-config SDL3-devel wayland-devel wayland-protocols-devel systemd-devel
make check
./build/plasmasaver --preview
```

Run `./build/plasmasaver` for fullscreen. Move the pointer, click, scroll,
touch the screen or press a key to exit. Manual launches skip the idle and
playback checks. `make check` also renders a frame without a display or GPU.

## Install and remove

Run `./install.sh` as your desktop user **without sudo** from this checkout
or an extracted release. It installs `~/.local/bin/plasmasaver`,
`~/.local/libexec/plasmasaver-watch` and a systemd user unit, then enables
and starts the watcher. The unit starts with Plasma on subsequent logins.
Run `./uninstall.sh` to stop and remove it. Settings and user-created overrides
are preserved across uninstall and reinstall.

## Settings

Edit `~/.config/plasmasaver/config.ini` (or `$XDG_CONFIG_HOME/plasmasaver/config.ini`
if set). The installer creates this file only if it doesn't already exist.

```ini
[General]
Enable=true
IdleSeconds=180
```

Set `Enable=false` or `IdleSeconds` to **5 or less** to disable automatic
launches. To re-enable them, use `Enable=true` (the default) and at least
6 seconds. Manual launches and previews always work.

The template leaves `IdleSeconds` commented out to use the service timeout
(`PLASMASAVER_IDLE_SECONDS`, default 180). A service timeout of 5 or less
also disables the watcher, regardless of the file.

Apply edits with `systemctl --user restart plasmasaver.service`. When disabled,
the watcher exits successfully and the service shows as inactive.

PlasmaSaver is **not a screen locker**. Keep Plasma's lock and display power
settings enabled and choose a saver timeout shorter than both if you want
to see the animation before the screen locks or turns off.

## Idle and media behavior

The watcher waits for KWin's `ext-idle-notify-v1` events. While you're active
there is no polling, renderer or GPU context. A resume event dismisses the
saver even when it doesn't have keyboard focus.

Wayland idle inhibitors, PowerDevil inhibitors, the Plasma lock screen and
MPRIS players reporting `Playing` suppress automatic launch. Playback is
rechecked every two seconds while animating and every 15 seconds while
blocked and still idle. MPRIS doesn't reliably distinguish video from music,
so audio playback can also suppress the saver. Players that neither inhibit
idle nor report playback cannot be detected reliably.

## Package

`./publish.sh` rebuilds, runs the headless test and creates a local
`dist/PlasmaSaver-linux-<architecture>.tar.gz`. It does not upload anything.
The binaries require compatible SDL3 (3.2+), Wayland client, systemd and C
runtime libraries. No compiler is needed to install the archive.
