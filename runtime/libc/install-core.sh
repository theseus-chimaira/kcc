#!/bin/sh
# Install only ABI-neutral common members, never compiler-specific archives.
# Replacing files with install (rather than cp) preserves hardlinked backups.
set -eu
stage=$1
shift
members='kcc-libc-memcpy kcc-libc-memmove kcc-libc-memset
kcc-libc-memcmp kcc-libc-strlen kcc-libc-strcmp
kcc-libc-strncmp kcc-libc-strstr kcc-libc-strpbrk
kcc-libc-strspn kcc-libc-dimode-float-pdp6 p10bytes
kcc-libc-strcpy kcc-libc-strncpy kcc-libc-strcat kcc-libc-strncat
kcc-libc-strchr kcc-libc-strrchr kcc-libc-strcspn kcc-libc-strtok
kcc-libc-ctype-c-locale kcc-libc-fp36-pdp6
kcc-libc-fp36-signed-df-pdp6 p10heap-arena'
archives='libp10c libp10ctype-c-locale libp10fp36-pdp6
libp10fp36-signed-df-pdp6 libp10heap-arena'
# Validate the complete source set before changing either installation.
for name in $members; do test -s "$stage/$name.s"; done
for name in $archives; do test -s "$stage/$name.a"; done
install_member()
{
    tmp=$(mktemp "$dest/.p10core.XXXXXXXX")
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
    rm -f "$dest/kcc-libc-string.s"
done
