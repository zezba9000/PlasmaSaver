#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. ./packaging/common.sh
require_tool dpkg-buildpackage
require_tool dh

prepare_source
cp -R packaging/debian "$source_dir/"
sed "s/@VERSION@/$version/" packaging/debian/changelog.in > "$source_dir/debian/changelog"
cd "$source_dir"
dpkg-buildpackage -b -us -uc
mv -v "$work"/plasmasaver_*.deb "$dist/"
