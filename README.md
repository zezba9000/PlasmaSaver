# PlasmaSaver

<img src="control-center.png" alt="PlasmaSaver Control Center showing Plasma, Toaster and Maze" width="426">

Three standalone SDL3 screensavers and a Control Center for KDE Plasma 6,
GNOME, COSMIC and other compatible Wayland desktops. All are written in C
and use SDL's portable renderer. Each saver opens a fullscreen window and
syncs to the display by default.

## PlasmaSaver Control Center

After installation, open **PlasmaSaver Control Center** from the application
menu or run `PlasmaSaver-ControlCenter`. Select a card, then **Preview** to
launch it fullscreen. Preview doesn't change the saved selection.

- **Plasma** (`plasmasaver`) — twisting trails of colored light, the default.
- **Toaster** (`plasmasaver-toaster`) — flying toasters and toast.
- **Maze** (`plasmasaver-maze`) — a first-person trip through a 3D maze.

Click the seconds field to type a timeout, or adjust it with **−** and **+**.
For **Max FPS**, leave **Auto** to follow the display refresh rate, or type
a limit such as `30` to reduce rendering work. VSync always stays on.
The limit applies to all three built-in savers, including previews, but not
to custom savers. **Preview** lets you try a limit before saving it.

**Apply** saves your selection and settings. If automatic activation is on
and the timeout exceeds five seconds, it restarts the watcher using the
installed startup mode. Otherwise it stops the watcher. You can then close the Control Center.
The built-in savers can also run independently with `--preview` for a window.

### Custom screensavers

Choose **Install saver** and select a trusted, self-contained Linux executable
with execute permission. Confirm to copy it to
`$XDG_DATA_HOME/plasmasaver/savers/` (default `~/.local/share/plasmasaver/savers/`).
Use the arrows to browse the library. **Apply** makes the selected saver active.
**Remove** is only available for custom savers. It deletes the installed copy,
not the source file, and replaces an active selection with Plasma.

Custom savers run as your user, without a sandbox or command-line arguments.
They should open fullscreen, stay in the foreground, allow screen locking,
exit on input and respond to SIGTERM. Dependencies and other files are not
copied. Give each saver a unique filename without `#` or `;`.

## Build the tarball and all five native packages

`./publish-all.sh` first runs `./publish.sh` on the host to build, test and
create `dist/PlasmaSaver-linux-<architecture>.tar.gz`. If that fails, no
container builds start. Install the [host build dependencies](#build-from-source)
plus Bash, GNU tar, gzip and rootless Podman. On Fedora:

```sh
sudo dnf install podman tar gzip gcc make pkgconf-pkg-config SDL3-devel SDL3_ttf-devel fontconfig wayland-devel wayland-protocols-devel systemd-devel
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

Use a recent distribution with SDL3 **3.2 or newer**. SDL3 and SDL3_ttf are
system dependencies, not bundled. Automatic activation needs a Wayland
session with [idle monitoring](#idle-and-media-behavior) and a D-Bus session
bus. The default install uses the systemd user manager. For systems without
systemd see [XDG Autostart](#xdg-autostart-without-systemd).
Install the dependencies for **one**
of the following distributions.

### Fedora

```sh
sudo dnf install gcc make pkgconf-pkg-config SDL3-devel SDL3_ttf-devel fontconfig wayland-devel wayland-protocols-devel systemd-devel
```

### Debian 13+ and Ubuntu 26.04 LTS

```sh
sudo apt update
sudo apt install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev fontconfig libwayland-dev wayland-protocols libsystemd-dev
```

On Ubuntu, enable the Universe repository if `libsdl3-dev` is unavailable.
Debian 12 and Ubuntu 24.04 do not ship it in their standard repositories.
SDL2 development packages are not a substitute.

### Arch Linux and derivatives

```sh
sudo pacman -Syu --needed base-devel sdl3 sdl3_ttf fontconfig wayland wayland-protocols systemd systemd-libs
```

### openSUSE Tumbleweed

```sh
sudo zypper install gcc make pkg-config SDL3-devel SDL3_ttf-devel fontconfig wayland-devel wayland-protocols-devel systemd-devel
```

### Compile, test and preview

From the repository root on any of the above distributions, as a normal user:

```sh
make
make check
./build/PlasmaSaver-ControlCenter
```

Run `./build/plasmasaver` for fullscreen. Move the pointer, click, scroll,
touch the screen or press a key to exit. Manual launches skip the idle and
playback checks. `make check` also renders a frame without a display or GPU.

`make check-session` optionally tests the watcher against a private Wayland
server and simulated desktop services. It needs the Wayland server development
files, `dbus-run-session`, Python 3, dbus-python and PyGObject.
`make check-install` tests both manual installation modes in a temporary
home with a private display and a simulated `systemctl`. It needs Python 3,
`dbus-run-session`, `desktop-file-validate` and the Wayland server development files.

## Install for your user (source or tarball)

Run `./install.sh` (equivalent to `./install.sh --systemd`) as your desktop
user **without sudo** from this checkout or an extracted release. It installs
the apps in `~/.local/bin`, a desktop launcher, `~/.local/libexec/plasmasaver-watch`
and a systemd user unit, then enables
and starts the watcher. The unit starts with `graphical-session.target` on
subsequent Wayland logins. If upgrading from a Plasma-only installation,
run `./install.sh` again to update the unit and its login target.
Run `./uninstall.sh` to stop and remove either installation before switching
modes. Settings, custom savers and user-created overrides are preserved.

### XDG Autostart without systemd

For a manual installation on a desktop that runs XDG Autostart entries:

```sh
./install.sh --xdg
```

This installs `~/.config/autostart/plasmasaver.desktop` (or under
`$XDG_CONFIG_HOME`) and starts the watcher immediately when run in a
Wayland session. Otherwise it starts at the next Wayland login. The
installed Control Center manages the watcher directly, without `systemctl`.
Running the startup entry twice won't create a second watcher.

When building without systemd, use **basu** or **elogind** development
files instead of `systemd-devel`/`libsystemd-dev`. The build detects the
available sd-bus library. For example, on Alpine with SDL3 available:

```sh
sudo apk add build-base pkgconf sdl3-dev sdl3_ttf-dev fontconfig wayland-dev wayland-protocols basu-dev coreutils dbus
./install.sh --xdg
```

Use a source build if a prebuilt tarball needs a library your distribution
doesn't provide. `--xdg` changes startup, not the libraries linked into an
existing binary. If your compositor doesn't process XDG Autostart, add this
to its startup commands instead:

```sh
"$HOME/.local/libexec/plasmasaver-watch-xdg" --xdg "$HOME/.local/bin/plasmasaver"
```

## Native packages

Native packages support **systemd only**. Use them **instead of** `./install.sh`
for a system-wide installation. If switching from a per-user installation,
run `./uninstall.sh` first to remove the old startup entry.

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

Native packages provide the Control Center, all built-in savers and a systemd
**user** unit. Each desktop user can enable automatic activation using **Apply**
in the Control Center or by running the following without sudo:

```sh
systemctl --user daemon-reload
systemctl --user enable --now plasmasaver.service
```

After upgrading from a Plasma-only package, use **Apply** in the Control
Center to enable the new login target and restart the watcher.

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
Saver=Plasma
IdleSeconds=180
MaxFPS=0
```

`MaxFPS=0` (or omitting the key) selects Auto. Values from 1 to 1000 set
an upper bound in frames per second, never overriding VSync.

Set `Enable=false` or `IdleSeconds` to **5 or less** to disable automatic
launches. To re-enable them, use `Enable=true` (the default) and at least
6 seconds. Manual launches and previews always work.

The template leaves `IdleSeconds` commented out to use the service timeout
(`PLASMASAVER_IDLE_SECONDS`, default 180). A service timeout of 5 or less
also disables the watcher, regardless of the file.

After manual edits, reopen the Control Center and click **Apply** in either
mode. For systemd installs you can also run
`systemctl --user restart plasmasaver.service`. When disabled, the watcher
exits successfully.

PlasmaSaver is **not a screen locker**. Keep your desktop's lock and display power
settings enabled and choose a saver timeout shorter than both if you want
to see the animation before the screen locks or turns off.

## Idle and media behavior

The watcher selects an idle monitor automatically:

- **KDE Plasma 6, COSMIC and other compatible compositors:** the standard
  Wayland `ext-idle-notify-v1` protocol, which respects idle inhibitors.
- **GNOME on Wayland:** if the protocol isn't available, the watcher uses
  `org.gnome.Mutter.IdleMonitor` on the session bus.

Both monitors use events, with no polling or rendering while you're active.
Activity dismisses the saver even if it doesn't have keyboard focus. If
neither interface is available, only manual launches and previews work.
On systemd, check `journalctl --user -u plasmasaver.service -b` for the selected monitor.
If your compositor doesn't start `graphical-session.target`, run the following
from its startup hooks once the Wayland session is ready:

```sh
systemctl --user import-environment WAYLAND_DISPLAY XDG_CURRENT_DESKTOP
systemctl --user start plasmasaver.service
```

The watcher checks Plasma's locker and PowerDevil, GNOME's screen shield and
idle inhibitors, and available freedesktop services. Where no screen saver
service reports lock state it checks logind's `LockedHint` if available.
MPRIS players reporting `Playing` suppress automatic launch. Playback is
rechecked every two seconds while animating and every 15 seconds while
blocked and still idle. MPRIS doesn't reliably distinguish video from music,
so audio playback can also suppress the saver. Players that neither inhibit
idle nor report playback cannot be detected reliably.

## Build a per-user tarball

`./publish.sh` rebuilds, runs the headless tests and creates a local
`dist/PlasmaSaver-linux-<architecture>.tar.gz`. It does not upload anything.
The binaries require compatible SDL3 (3.2+), Wayland client, C runtime and
the build host's sd-bus library (`libsystemd`, `libelogind` or `basu`).
The Control Center also needs SDL3_ttf and Fontconfig's
`fc-match`. No compiler is needed to install the archive.
