#!/bin/sh
# Install only ABI-neutral common members, never compiler-specific archives.
# Replacing files with install (rather than cp) preserves hardlinked backups.
set -eu
stage=$1
shift
members='kcc-libc-memcpy-v1 kcc-libc-memmove-v1 kcc-libc-memset-v1
kcc-libc-memcmp-v2 kcc-libc-strlen-v1 kcc-libc-strcmp-v1
kcc-libc-strncmp-v1 kcc-libc-strstr-v1 kcc-libc-strpbrk-v1
kcc-libc-strspn-v1 kcc-libc-dimode-float-pdp6-v1 p10bytes-v2
kcc-libc-string-v1 kcc-libc-ctype-c-locale-v1 kcc-libc-fp36-pdp6-v1
kcc-libc-fp36-signed-df-pdp6-v1 p10heap-arena-v1'
archives='libp10c-v2 libp10ctype-c-locale-v1 libp10fp36-pdp6-v1
libp10fp36-signed-df-pdp6-v1 libp10heap-arena-v1'
# Validate the complete source set before changing either installation.
for name in $members; do test -s "$stage/$name.s"; done
for name in $archives; do test -s "$stage/$name.a"; done
install_member()
{
    tmp=$(mktemp "$dest/.p10core-v3.XXXXXXXX")
    if install -m 644 "$stage/$1" "$tmp" && mv -f "$tmp" "$dest/$1"; then
        return 0
    fi
    rm -f "$tmp"
    return 1
}
for dest do
    mkdir -p "$dest"
    for name in $members; do install_member "$name.s"; done
    for name in $archives; do install_member "$name.a"; done
done
