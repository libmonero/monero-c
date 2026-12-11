#!/usr/bin/env bash
# Makes the static library of an iOS app from the archives that monero-c needs. The CMake build of monero-c lists them in
# monero_c_archives.txt, one path in a line: the objects of monero-c, monero-cpp, monero-project and the dependencies that are linked statically.
# An app links one library, and has no other way to get the rest. Run it on macOS, which has libtool.
#
# usage: merge-archives.sh <monero_c_archives.txt> <output library>
set -euo pipefail

if [ "$#" -ne 2 ]; then
  echo "usage: $0 <monero_c_archives.txt> <output library>" >&2
  exit 2
fi
list=$1
output=$2

archives=()
while IFS= read -r archive; do
  [ -n "$archive" ] || continue
  [ -s "$archive" ] || { echo "no archive $archive, which $list lists" >&2; exit 1; }
  archives+=("$archive")
done < "$list"
[ "${#archives[@]}" -gt 1 ] || { echo "$list lists no archive of a dependency" >&2; exit 1; }

mkdir -p "$(dirname "$output")"
rm -f "$output"
# libtool -static keeps members that have the same name in two archives, as they are
xcrun libtool -static -o "$output" "${archives[@]}"
echo "$output has ${#archives[@]} archives:"
printf '  %s\n' "${archives[@]}"
