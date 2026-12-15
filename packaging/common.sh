# Sourced by the native package builders from the project root.
require_tool() {
    if ! command -v "$1" >/dev/null 2>&1; then
        echo "Missing $1. Install the packaging tools listed in README.md." >&2
        exit 1
    fi
}

# Build the current checkout (including uncommitted edits), never stale binaries.
prepare_source() {
    read -r version < VERSION
    dist="$PWD/dist"
    mkdir -p "$dist"
    work=$(mktemp -d "$dist/build.XXXXXXXX")
    trap 'rm -rf "$work"' EXIT
    source_dir="$work/plasmasaver-$version"
    mkdir -p "$source_dir/src" "$source_dir/tests"
    cp Makefile VERSION README.md config.ini plasmasaver.service \
        PlasmaSaver-ControlCenter.desktop PlasmaSaver-ControlCenter.svg "$source_dir/"
    cp src/*.c src/*.h "$source_dir/src/"
    cp tests/*.c tests/*.sh tests/session.py "$source_dir/tests/"
}

archive_source() {
    archive="$work/plasmasaver-$version.tar.gz"
    tar -C "$work" -czf "$archive" "plasmasaver-$version"
}
