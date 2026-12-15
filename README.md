# PlasmaSaver

A small C screensaver for KDE Plasma 6 on Wayland. Four moving streams of
light leave twisting, translucent trails. The renderer uses SDL3 textures,
additive blending and `SDL_RenderGeometry` with no graphics-API-specific code.
It opens one fullscreen window and caps animation at 60 FPS.

## Build the tarball and all five native packages

`./publish-all.sh` first runs `./publish.sh` on the host to build, test and
create `dist/PlasmaSaver-linux-<architecture>.tar.gz`. If that fails, no
container builds start. Install the [host build dependencies](#build-from-source)
plus Bash, GNU tar, gzip and rootless Podman. On Fedora:

```sh
sudo dnf install podman tar gzip gcc make pkgconf-pkg-config SDL3-devel wayland-devel wayland-protocols-devel systemd-devel
./publish-all.sh
```

Run the script **without sudo**. After the tarball succeeds, Podman builds
the native packages in parallel for the host CPU architecture using a single
snapshot of the working tree, including local edits. Each container runs its
own package builder and headless tests.
Packages are unsigned and local; nothing is installed on the host or uploaded.

- `dist/fedora/` — Fedora 45 RPM
- `dist/opensuse/` — openSUSE Tumbleweed RPM
- `dist/debian/` — Debian 13 DEB
- `dist/ubuntu/` — Ubuntu 26.04 DEB
- `dist/arch/` — Arch Linux `.pkg.tar.zst`

The first run downloads toolchains and needs several GB of free disk space.
Podman keeps the builder images for reuse and removes the build containers.
To build the tarball plus one distribution, or update the cached tools:

```sh
./publish-all.sh arch
./publish-all.sh --refresh
./publish-all.sh --refresh fedora
```

Use the directory names above as target names. If a build fails, see
`build/publish-<target>.log`. Successful packages are kept; a failed target
does not replace its previous package. After installing a package, follow
[the user service instructions](#enable-or-remove-a-native-installation).

## Build from source

Use a recent distribution with SDL3 **3.2 or newer**. SDL3 is a system
dependency, not bundled. Automatic activation targets KDE Plasma 6 on
Wayland with a systemd user session. Install the dependencies for **one**
of the following distributions.

### Fedora

```sh
sudo dnf install gcc make pkgconf-pkg-config SDL3-devel wayland-devel wayland-protocols-devel systemd-devel
```

### Debian 13+ and Ubuntu 26.04 LTS

```sh
sudo apt update
sudo apt install build-essential pkg-config libsdl3-dev libwayland-dev wayland-protocols libsystemd-dev
```

On Ubuntu, enable the Universe repository if `libsdl3-dev` is unavailable.
Debian 12 and Ubuntu 24.04 do not ship it in their standard repositories.
SDL2 development packages are not a substitute.

### Arch Linux and derivatives

```sh
sudo pacman -Syu --needed base-devel sdl3 wayland wayland-protocols systemd systemd-libs
```

### openSUSE Tumbleweed

```sh
sudo zypper install gcc make pkg-config SDL3-devel wayland-devel wayland-protocols-devel systemd-devel
```

### Compile, test and preview

From the repository root on any of the above distributions, as a normal user:

```sh
make
make check
./build/plasmasaver --preview
```

Run `./build/plasmasaver` for fullscreen. Move the pointer, click, scroll,
touch the screen or press a key to exit. Manual launches skip the idle and
playback checks. `make check` also renders a frame without a display or GPU.

## Install for your user (source or tarball)

Run `./install.sh` as your desktop user **without sudo** from this checkout
or an extracted release. It installs `~/.local/bin/plasmasaver`,
`~/.local/libexec/plasmasaver-watch` and a systemd user unit, then enables
and starts the watcher. The unit starts with Plasma on subsequent logins.
Run `./uninstall.sh` to stop and remove it. Settings and user-created overrides
are preserved across uninstall and reinstall.

## Native packages

Use this **instead of** `./install.sh` for a system-wide installation. If
switching from a per-user installation, run `./uninstall.sh` first so the
old user unit does not override the packaged one.

The scripts under `packaging/` run **on the target distribution** with the
dependencies above. Use `./publish-all.sh` instead to build for other distros.
Each native script builds a fresh copy of the working tree, runs the tests
and writes the package directly to `dist/`. Run the scripts **without sudo**.
If you already have a package, use just the install command with its actual
path, for example `sudo dnf install ./dist/fedora/plasmasaver-*.rpm`.

### Debian / Ubuntu (`.deb`)

```sh
sudo apt install debhelper dpkg-dev
./packaging/deb.sh
sudo apt install ./dist/plasmasaver_*.deb
```

### Fedora / openSUSE (`.rpm`)

```sh
sudo dnf install rpm-build tar gzip
./packaging/rpm.sh
sudo dnf install ./dist/plasmasaver-*.rpm
```

On openSUSE use `sudo zypper install` in place of `sudo dnf install` for
both commands. Build a separate RPM on each distribution.

### Arch Linux (`.pkg.tar.zst`)

`makepkg` and the packaging tools are included in the Arch setup above.

```sh
./packaging/arch.sh
sudo pacman -U ./dist/plasmasaver-*.pkg.tar.zst
```

### Enable or remove a native installation

Native packages provide `plasmasaver` and a systemd **user** unit. Each
desktop user who wants automatic activation runs the following without sudo:

```sh
systemctl --user daemon-reload
systemctl --user enable --now plasmasaver.service
```

To remove it, run `systemctl --user disable --now plasmasaver.service`
before removing `plasmasaver` with your package manager (`apt remove`,
`dnf remove`, `zypper remove` or `pacman -R`).

## Settings

Edit `~/.config/plasmasaver/config.ini` (or `$XDG_CONFIG_HOME/plasmasaver/config.ini`
if set). `./install.sh` creates it if missing. Native packages use the
defaults until you create the file. To copy the template without overwriting
an existing configuration:

```sh
config_dir="${XDG_CONFIG_HOME:-$HOME/.config}/plasmasaver"
mkdir -p "$config_dir"
cp -n /usr/share/plasmasaver/config.ini "$config_dir/"
```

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

## Build a per-user tarball

`./publish.sh` rebuilds, runs the headless test and creates a local
`dist/PlasmaSaver-linux-<architecture>.tar.gz`. It does not upload anything.
The binaries require compatible SDL3 (3.2+), Wayland client, systemd and C
runtime libraries. No compiler is needed to install the archive.
