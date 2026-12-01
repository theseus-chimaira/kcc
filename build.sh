#!/bin/sh
# Build the host component and install into the selected PDP-10 prefix.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
: "${PDP10_PREFIX:?set PDP10_PREFIX}"
export PDP10_PREFIX
: "${TMPDIR:=$HOME/tmp}"
export TMPDIR
mkdir -p "$TMPDIR" "$PDP10_PREFIX/bin"
: "${JOBS:=2}"
case "$JOBS" in ''|*[!0-9]*|0) echo "invalid JOBS" >&2; exit 2;; esac
# --host-only is the first step of a new cross-toolchain bootstrap.
# The complete freestanding heap build needs an installed GCC.
cd "$root"
work=$(mktemp -d "$TMPDIR/kcc-host-build-v1.XXXXXXXX")
printf 'Build directory: %s\n' "$work"
case "${1:-}" in
    --host-only)
        make -j"$JOBS" cross HOST_BUILD_DIR="$work" KCC="$work/kcc" PREFIX="$PDP10_PREFIX"
        install -m 755 "$work/kcc" "$PDP10_PREFIX/bin/kcc"
        make install-runtime install-headers HOST_BUILD_DIR="$work" KCC="$work/kcc" PREFIX="$PDP10_PREFIX"
        ;;
    '')
        make -j"$JOBS" install HOST_BUILD_DIR="$work" KCC="$work/kcc" PREFIX="$PDP10_PREFIX"
        ;;
    *) echo "usage: $0 [--host-only]" >&2; exit 2;;
esac
