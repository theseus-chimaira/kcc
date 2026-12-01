#!/bin/sh
# Canonical common PDP-6 library. Both toolchains consume the same build.
set -eu
src=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
root=$(CDPATH= cd -- "$src/../.." && pwd)
out=$1
part=${2:-all}
case "$part" in all|core|heap) ;; *) echo "invalid common library part: $part" >&2; exit 2;; esac
: "${PDP10_PREFIX:?set PDP10_PREFIX}"
cc=${P10_CORE_KCC:-$PDP10_PREFIX/bin/kcc}
das=${PDP10_DAS:-$PDP10_PREFIX/bin/das}
darc=${PDP10_DARC:-$PDP10_PREFIX/bin/darc}
tmp=${TMPDIR:-$HOME/tmp}
mkdir -p "$tmp" "$out"
out=$(CDPATH= cd -- "$out" && pwd)
work=$(mktemp -d "$tmp/p10-common-core-v3.XXXXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
if [ "$part" != heap ]; then
    "$cc" -S -v=nostats -x=pdp6 -I"$root/self/include/" -o "$work/kcc-libc-string-v1.s" "$src/kcc-libc-string-v1.c"
    set --
    for name in kcc-libc-memcpy-v1 kcc-libc-memmove-v1 kcc-libc-memset-v1 \
        kcc-libc-memcmp-v2 kcc-libc-strlen-v1 kcc-libc-strcmp-v1 \
        kcc-libc-strncmp-v1 kcc-libc-strstr-v1 kcc-libc-strpbrk-v1 \
        kcc-libc-strspn-v1 kcc-libc-dimode-float-pdp6-v1 p10bytes-v2 \
        kcc-libc-string-v1; do
        input=$src/$name.s
        if [ "$name" = kcc-libc-string-v1 ]; then input=$work/$name.s; fi
        "$das" -F -C -O "$work/$name.dobj" "$input"
        cp "$input" "$out/$name.s"
        set -- "$@" "$work/$name.dobj"
    done
    "$darc" -o "$out/libp10c-v2.a" "$@"
    for pair in kcc-libc-ctype-c-locale-v1:libp10ctype-c-locale-v1 \
        kcc-libc-fp36-pdp6-v1:libp10fp36-pdp6-v1 \
        kcc-libc-fp36-signed-df-pdp6-v1:libp10fp36-signed-df-pdp6-v1; do
        member=${pair%:*}
        archive=${pair#*:}
        "$das" -F -C -O "$work/$member.dobj" "$src/$member.s"
        "$darc" -o "$out/$archive.a" "$work/$member.dobj"
        cp "$src/$member.s" "$out/"
    done
fi
# The public allocator ABI is shared. GCC -Os produces the smaller
# implementation, with no external compiler-helper dependency.
if [ "$part" != core ]; then
    gcc=${P10_CORE_GCC:-$PDP10_PREFIX/bin/pdp10-dec-none-gcc}
    "$gcc" -std=c99 -ffreestanding -fno-builtin -fno-common \
        -march=base -mtune=166 -munextended -mno-string -Os -S \
        "$src/p10heap-arena-v1.c" -o "$work/p10heap-arena-v1.s"
    "$das" -F -C -O "$work/p10heap-arena-v1.dobj" "$work/p10heap-arena-v1.s"
    "$darc" -o "$out/libp10heap-arena-v1.a" "$work/p10heap-arena-v1.dobj"
    cp "$work/p10heap-arena-v1.s" "$out/"
fi
