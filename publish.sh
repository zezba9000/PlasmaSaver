#!/bin/sh
set -eu
cd "$(dirname "$0")"

make -B check
name="PlasmaSaver-linux-$(uname -m)"
mkdir -p dist
stage=$(mktemp -d dist/stage.XXXXXXXX)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/$name/bin"
install -m755 build/plasmasaver build/plasmasaver-watch build/plasmasaver-toaster \
    build/plasmasaver-maze build/PlasmaSaver-ControlCenter "$stage/$name/bin/"
install -m644 build/flurry.bmp build/toaster.bmp build/maze.bmp "$stage/$name/bin/"
install -m755 install.sh uninstall.sh "$stage/$name/"
install -m644 README.md config.ini plasmasaver.service PlasmaSaver-ControlCenter.desktop \
    PlasmaSaver-ControlCenter.svg "$stage/$name/"
tar -C "$stage" -czf "dist/$name.tar.gz" "$name"
echo "Created dist/$name.tar.gz"
