#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
source ./packaging/common.sh

usage() {
    echo "Usage: ./publish-all.sh [--refresh] [fedora|opensuse|debian|ubuntu|arch]"
    echo "Run ./publish.sh first, then build all five native packages or one selected target."
    echo "--refresh updates the builder images."
}

targets=(fedora opensuse debian ubuntu arch)
build_flags=(--layers --pull=missing)
if [[ ${1:-} == --refresh ]]; then
    build_flags=(--pull=always --no-cache)
    shift
fi
if (( $# > 1 )); then
    usage >&2
    exit 2
fi
case ${1:-} in
    -h|--help) usage; exit 0 ;;
    '') ;;
    fedora|opensuse|debian|ubuntu|arch) targets=("$1") ;;
    *) usage >&2; exit 2 ;;
esac

require_tool podman
require_tool tar
if (( EUID == 0 )); then
    echo "Run ./publish-all.sh as a regular user with rootless Podman, without sudo." >&2
    exit 1
fi

# Stop before starting any containers if the host build or its tests fail.
./publish.sh

# Snapshot once so all native packages use the same sources, including local edits.
prepare_source
mkdir -p "$work/context" build
tar -cf "$work/source.tar" -C "$source_dir" . -C "$PWD" packaging

build_target() {
    local target=$1 image="localhost/plasmasaver-builder:$1" format suffix
    case $target in
        fedora|opensuse) format=rpm; suffix=rpm ;;
        debian|ubuntu) format=deb; suffix=deb ;;
        arch) format=arch; suffix=pkg.tar.zst ;;
    esac

    podman build "${build_flags[@]}" --target "$target" --tag "$image" \
        --file packaging/Containerfile "$work/context"

    # Stream the source and result, without mounting or relabelling the checkout.
    # The native scripts (including makepkg) run unprivileged and offline.
    mkdir "$work/$target"
    podman run --rm -i --pull=never --network=none --userns=keep-id -e HOME=/tmp -w /tmp \
        "$image" sh -ec '
            mkdir project
            cd project
            tar -xf -
            ./packaging/"$1".sh >&2
            tar -C dist -cf - .
        ' sh "$format" < "$work/source.tar" | tar -C "$work/$target" -xf -

    local packages=("$work/$target"/plasmasaver*."$suffix")
    if (( ${#packages[@]} != 1 )) || [[ ! -s ${packages[0]} ]]; then
        echo "Expected one nonempty .$suffix package for $target" >&2
        return 1
    fi
    mkdir -p "$dist/$target"
    mv -f "${packages[0]}" "$dist/$target/"
    echo "Built dist/$target/${packages[0]##*/}"
}

declare -A jobs
for target in "${targets[@]}"; do
    echo "Building $target (build/publish-$target.log)"
    build_target "$target" > "build/publish-$target.log" 2>&1 &
    jobs[$target]=$!
done

result=0
for target in "${targets[@]}"; do
    if wait "${jobs[$target]}"; then
        tail -n 1 "build/publish-$target.log"
    else
        echo "Failed: $target. See build/publish-$target.log" >&2
        result=1
    fi
done
exit "$result"
