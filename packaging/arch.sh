#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. ./packaging/common.sh
require_tool makepkg
if [ "$(id -u)" = 0 ]; then
    echo "Run makepkg as a regular user, without sudo." >&2
    exit 1
fi

prepare_source
archive_source
checksum=$(sha256sum "$archive")
sed -e "s/@VERSION@/$version/" -e "s/@SHA256@/${checksum%% *}/" \
    packaging/PKGBUILD.in > "$work/PKGBUILD"
cd "$work"
PKGDEST="$work" PKGEXT=.pkg.tar.zst makepkg
mv -v plasmasaver-*.pkg.tar.zst "$dist/"
