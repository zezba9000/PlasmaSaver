"""Exercise the real watcher against a private Wayland display and D-Bus."""
import os
import select
import signal
import subprocess
import tempfile
from pathlib import Path

import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
loop = GLib.MainLoop()
monitor = "org.gnome.Mutter.IdleMonitor"


def dispatch(ms=100):
    GLib.timeout_add(ms, loop.quit)
    loop.run()


class Desktop(dbus.service.Object):
    locked = inhibited = playing = False
    timeout = active_watch = 0
    idle_ms = 6000

    @dbus.service.method(monitor, in_signature="t", out_signature="u")
    def AddIdleWatch(self, timeout):
        self.timeout = timeout
        return 1

    @dbus.service.method(monitor, in_signature="", out_signature="u")
    def AddUserActiveWatch(self):
        self.active_watch += 1
        return 1 + self.active_watch

    @dbus.service.method(monitor, in_signature="", out_signature="t")
    def GetIdletime(self):
        return self.idle_ms

    @dbus.service.signal(monitor, signature="u")
    def WatchFired(self, watch):
        pass

    @dbus.service.method("org.gnome.ScreenSaver", in_signature="", out_signature="b")
    def GetActive(self):
        return self.locked

    @dbus.service.method("org.gnome.SessionManager", in_signature="u", out_signature="b")
    def IsInhibited(self, flags):
        return flags == 8 and self.inhibited

    @dbus.service.method(dbus.PROPERTIES_IFACE, in_signature="ss", out_signature="v")
    def Get(self, interface, key):
        if interface == "org.freedesktop.login1.Session" and key == "LockedHint":
            return self.locked
        assert interface == "org.mpris.MediaPlayer2.Player" and key == "PlaybackStatus"
        return "Playing" if self.playing else "Paused"


class GnomeProxy(dbus.service.Object):
    # GNOME's freedesktop proxy exposes GetActive but does not implement it.
    @dbus.service.method("org.freedesktop.ScreenSaver", in_signature="", out_signature="b")
    def GetActive(self):
        raise dbus.DBusException("Inhibit only", name="org.freedesktop.DBus.Error.NotSupported")


def exercise(desktop, mutter=None):
    with tempfile.TemporaryDirectory() as tmp:
        saver = Path(tmp, "saver")
        saver.write_text("#!/bin/sh\nexec sleep 60\n")
        saver.chmod(0o700)
        env = dict(os.environ, HOME=tmp, XDG_CONFIG_HOME=tmp, XDG_RUNTIME_DIR=tmp,
                   WAYLAND_DISPLAY="test-display", XDG_CURRENT_DESKTOP=desktop,
                   DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"])
        env.pop("WAYLAND_SOCKET", None)
        args = ["build/idle-display"]
        if not mutter and desktop != "unsupported":
            args.append("--notifier")
        display = subprocess.Popen(args, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        assert display.stdout.readline() == b"ready\n"
        proc = subprocess.Popen(["build/plasmasaver-watch", "6", saver], env=env,
                                start_new_session=True)

        def event(idle, expected):
            if mutter:
                previous = mutter.active_watch
                mutter.WatchFired(1 if idle else 1 + previous)
            else:
                display.stdin.write(b"i" if idle else b"r")
                display.stdin.flush()
            dispatch(200)
            assert proc.poll() is None
            if mutter and idle:
                assert mutter.active_watch == previous + 1
            children = Path(f"/proc/{proc.pid}/task/{proc.pid}/children").read_text()
            assert bool(children.strip()) == expected, (desktop, idle, children)

        try:
            if desktop == "unsupported":
                assert proc.wait(timeout=3) == 2
                return
            if mutter:
                dispatch(200)
                assert mutter.timeout == 6000
            else:
                assert select.select([display.stdout], [], [], 2)[0]
                assert display.stdout.readline() == b"6000\n"
            event(True, desktop != "KDE")
            event(False, False)
            player.playing = True
            event(True, False)
            player.playing = False
            event(False, False)
            if desktop == "COSMIC":
                login.locked = True
                event(True, False)
                login.locked = False
                event(False, False)
                event(True, True)
                event(False, False)
            if mutter:
                for obj, flag in [(locker, "locked"), (manager, "inhibited")]:
                    setattr(obj, flag, True)
                    event(True, False)
                    setattr(obj, flag, False)
                    event(False, False)
                mutter.idle_ms = 0  # Input during activity-watch registration.
                event(True, False)
                event(False, False)
                mutter.idle_ms = 6000
                event(True, True)
                event(False, False)
            print(desktop, "passed")
        finally:
            if proc.poll() is None:
                os.killpg(proc.pid, signal.SIGTERM)
            proc.wait(timeout=2)
            display.stdin.close()
            display.wait(timeout=2)


names = [dbus.service.BusName("org.mpris.MediaPlayer2.test", bus),
         dbus.service.BusName("org.freedesktop.login1", bus)]
login = Desktop(bus, "/org/freedesktop/login1/session/auto")
player = Desktop(bus, "/org/mpris/MediaPlayer2")
exercise("unsupported")
exercise("COSMIC")
exercise("KDE")  # Missing Plasma services should still block on KDE.
names.extend(dbus.service.BusName(name, bus) for name in
             (monitor, "org.gnome.ScreenSaver", "org.gnome.SessionManager", "org.freedesktop.ScreenSaver"))
locker = Desktop(bus, "/org/gnome/ScreenSaver")
manager = Desktop(bus, "/org/gnome/SessionManager")
proxy = GnomeProxy(bus, "/ScreenSaver")
proxy2 = GnomeProxy(bus, "/org/freedesktop/ScreenSaver")
exercise("GNOME", Desktop(bus, "/org/gnome/Mutter/IdleMonitor/Core"))
