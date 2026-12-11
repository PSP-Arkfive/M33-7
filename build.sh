#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
workdir=$(mktemp -d "${TMPDIR:-/tmp}/m33-build.XXXXXXXX")
trap 'rm -rf -- "$workdir"' EXIT

mkdir -p "$workdir/source" "$workdir/packages"
tar -C "$root" --exclude=./.git --exclude=./dist -cf - . |
    tar -C "$workdir/source" -xf -
cd "$workdir/source"

for firmware in 500 550 570 502; do
    case "$firmware" in 502) pkg=502TT ;; *) pkg=$firmware ;; esac
    echo "Building M33 for firmware $firmware"
    make clean
    make "FW=$firmware"
    test -s "dist/FLASH${pkg}.M33"
    cp "dist/FLASH${pkg}.M33" "$workdir/packages/"
done

mkdir -p "$root/dist"
cp "$workdir"/packages/FLASH*.M33 "$root/dist/"
echo "M33 packages written to $root/dist"
