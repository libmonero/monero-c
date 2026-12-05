#!/usr/bin/env bash
# Installs groups of the packages that bin/msys2_pins.txt pins, in the MSYS2 of the Windows jobs: it downloads each one, checks it against its
# sha256 and installs the groups with a single pacman -U, since the packages of a group depend on each other.
#
#   bin/install_msys2_pins.sh <group>...
set -euo pipefail

[ $# -gt 0 ] || { echo "usage: $0 <group>..." >&2; exit 1; }
pins="$(dirname "${BASH_SOURCE[0]}")/msys2_pins.txt"
repo=${MSYS2_REPO:-https://repo.msys2.org/mingw/mingw64}

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

files=()
for group in "$@"; do
  found=0
  while read -r pin_group sha256 file; do
    [ "$pin_group" = "$group" ] || continue
    found=1
    wget --tries=5 --waitretry=5 --timeout=30 --retry-on-http-error=500,502,503,504 -nv -P "$work" "$repo/$file"
    echo "$sha256  $work/$file" | sha256sum -c
    files+=("$work/$file")
  done < <(grep -v '^#' "$pins")
  if [ "$found" -eq 0 ]; then
    echo "No package of the group $group in $pins" >&2
    exit 1
  fi
done

pacman -U --noconfirm "${files[@]}"
