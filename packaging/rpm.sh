#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
. ./packaging/common.sh
require_tool rpmbuild

prepare_source
archive_source
rpmbuild -bb --define "_topdir $work" --define "_sourcedir $work" \
    --define "plasmasaver_version $version" packaging/plasmasaver.spec
mv -v "$work"/RPMS/*/plasmasaver-"$version"-*.rpm "$dist/"
