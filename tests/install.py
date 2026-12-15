"""Run with dbus-run-session after building all apps and build/idle-display."""
import os
import select
import shlex
import subprocess
import tempfile
from pathlib import Path


with tempfile.TemporaryDirectory(prefix="plasmasaver test ") as temp:
    home = Path(temp)
    config = home / "config"
    settings = config / "plasmasaver/config.ini"
    desktop = config / "autostart/plasmasaver.desktop"
    unit = config / "systemd/user/plasmasaver.service"
    service_log = home / "service.log"
    stub = home / "systemctl"
    stub.write_text('#!/bin/sh\necho "$*" >> "$HOME/service.log"\n')
    stub.chmod(0o700)
    env = dict(os.environ, HOME=temp, XDG_CONFIG_HOME=str(config), XDG_DATA_HOME=temp + "/data",
               PATH=temp + ":" + os.environ["PATH"], XDG_RUNTIME_DIR=temp,
               WAYLAND_DISPLAY="test-display", XDG_CURRENT_DESKTOP="test",
               DBUS_SYSTEM_BUS_ADDRESS=os.environ["DBUS_SESSION_BUS_ADDRESS"])
    env.pop("WAYLAND_SOCKET", None)

    def run(*args):
        subprocess.run(args, env=env, timeout=10, check=True)

    display = subprocess.Popen(["build/idle-display", "--notifier"], env=env,
                               stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def expect(line):
        assert select.select([display.stdout], [], [], 3)[0], line
        assert display.stdout.readline().strip() == line

    try:
        expect(b"ready")
        run("./install.sh", "--xdg")
        expect(b"180000")
        assert not unit.exists() and desktop.exists()
        run("desktop-file-validate", desktop)
        command = shlex.split(next(line[5:] for line in desktop.read_text().splitlines()
                                   if line.startswith("Exec=")))
        run(*command)  # A second autostart should exit rather than launch a duplicate.
        settings.write_text("[General]\nIdleSeconds=12\n")
        run(command[0], "--xdg-apply", command[2])
        expect(b"12000")
        run(command[0], "--xdg-stop")
        proc = subprocess.Popen(command, env=env)
        expect(b"12000")
        run("./uninstall.sh")
        assert proc.wait(timeout=3) == 0
        assert not desktop.exists() and not Path(command[0]).exists()
        assert not service_log.exists() and settings.exists()

        run("./install.sh")
        assert unit.exists() and not desktop.exists()
        assert "--user restart plasmasaver.service" in service_log.read_text()
        run("./uninstall.sh")
        assert not unit.exists() and settings.exists()
        assert "--user disable --now plasmasaver.service" in service_log.read_text()
    finally:
        display.stdin.close()
        display.wait(timeout=3)
