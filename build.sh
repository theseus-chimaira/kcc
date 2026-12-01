#!/bin/sh
# Build the host component and install into the selected PDP-10 prefix.
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
: "${PDP10_PREFIX:?set PDP10_PREFIX}"
case "$PDP10_PREFIX" in /*) ;; *) PDP10_PREFIX="$PWD/$PDP10_PREFIX" ;; esac
export PDP10_PREFIX
: "${TMPDIR:=$HOME/tmp}"
export TMPDIR
mkdir -p "$TMPDIR"
. "$root/install-priv-v1.sh"
: "${JOBS:=2}"
case "$JOBS" in ''|*[!0-9]*|0) echo "invalid JOBS" >&2; exit 2;; esac
# --host-only is the first step of a new cross-toolchain bootstrap.
# The complete freestanding heap build needs an installed GCC.
cd "$root"
work=$(mktemp -d "$TMPDIR/kcc-host-build-v1.XXXXXXXX")
printf 'Build directory: %s\n' "$work"
case "${1:-}" in
    --host-only) mode=host ;;
    '') mode=full ;;
    *) echo "usage: $0 [--host-only]" >&2; exit 2;;
esac
make -j"$JOBS" cross HOST_BUILD_DIR="$work" KCC="$work/kcc" PREFIX="$PDP10_PREFIX" PDP10_PREFIX="$PDP10_PREFIX"
if [ "$mode" = full ]; then
    make -j"$JOBS" freestanding-core freestanding-heap freestanding-stdio freestanding-stdio-v3 freestanding-math \
        HOST_BUILD_DIR="$work" KCC="$work/kcc" PREFIX="$PDP10_PREFIX" PDP10_PREFIX="$PDP10_PREFIX"
    target=install-built-v1
else
    target=install-host-built-v1
fi
p10_install_select "$PDP10_PREFIX/bin/kcc" "$PDP10_PREFIX/lib/kcc" \
    "$PDP10_PREFIX/lib/kcc/"* "$PDP10_PREFIX/lib/kcc/include/"* \
    "$PDP10_PREFIX/lib/kcc/include/sys/"* "$PDP10_PREFIX/lib/kcc/freestanding/"* \
    "$PDP10_PREFIX/lib/gcc-lib/pdp10-dec-none/3.2/freestanding/"*
p10_install_run make "$target" HOST_BUILD_DIR="$work" KCC="$work/kcc" \
    PREFIX="$PDP10_PREFIX" PDP10_PREFIX="$PDP10_PREFIX" PDP10_PREFIX="$PDP10_PREFIX"
