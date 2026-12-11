#!/usr/bin/env bash
# Builds the XCFramework of the iOS libraries and zips it. It has a slice for the iOS device (a static libmonero-c.a for arm64) and one for the iOS
# simulator (a static libmonero-c.a, x86_64 and arm64 in one file), both with the headers and a module map, so Swift can import MoneroC. There is no
# slice for macOS: an XCFramework can not have a dynamic library (the dylib of macOS) next to static ones, and xcodebuild refuses it. Run it on macOS,
# which has lipo and xcodebuild.
#
# usage: build-xcframework.sh <version> <output folder> <iOS arm64 folder> <iOS simulator arm64 folder> <iOS simulator x86_64 folder>
# The folders are the ones that CI uploads: libmonero-c.a for iOS.
set -euo pipefail

if [ "$#" -ne 5 ]; then
  echo "usage: $0 <version> <output folder> <iOS arm64 folder> <iOS simulator arm64 folder> <iOS simulator x86_64 folder>" >&2
  exit 2
fi
version=$1
out=$2
ios=$3
simulator_arm64=$4
simulator_x86_64=$5

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
common=$root/packaging/common
name=MoneroC

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/include" "$work/ios-device" "$work/ios-simulator"

# a static library is not signed, and the app that links it is. The two architectures of the simulator are one file
for folder in "$ios" "$simulator_arm64" "$simulator_x86_64"; do
  [ -s "$folder/libmonero-c.a" ] || { echo "no libmonero-c.a in $folder" >&2; exit 1; }
done
cp "$ios/libmonero-c.a" "$work/ios-device/libmonero-c.a"
lipo -create "$simulator_arm64/libmonero-c.a" "$simulator_x86_64/libmonero-c.a" -output "$work/ios-simulator/libmonero-c.a"

# the headers, in the layout that monero_c.h includes them in
while read -r header; do
  mkdir -p "$work/include/$(dirname "$header")"
  cp "$root/src/$header" "$work/include/$header"
done < "$common/headers.txt"
cat > "$work/include/module.modulemap" <<'MODULEMAP'
module MoneroC {
    header "monero_c.h"
    // the static libraries of iOS need the C++ library and iconv (Boost.Locale) of the system, and the program that imports the module links them
    link "c++"
    link "iconv"
    export *
}
MODULEMAP

xcodebuild -create-xcframework \
  -library "$work/ios-device/libmonero-c.a" -headers "$work/include" \
  -library "$work/ios-simulator/libmonero-c.a" -headers "$work/include" \
  -output "$work/$name.xcframework"

# the licenses, without the source archive of libusb, which the library does not link
cp "$root/LICENSE" "$common/THIRD-PARTY-NOTICES.md" "$work/$name.xcframework/"
cp -R "$common/licenses" "$work/$name.xcframework/licenses"
rm -rf "$work/$name.xcframework/licenses/source"

mkdir -p "$out"
out=$(cd "$out" && pwd)
rm -f "$out/$name-$version.xcframework.zip"
ditto -c -k --sequesterRsrc --keepParent "$work/$name.xcframework" "$out/$name-$version.xcframework.zip"

echo "$out/$name-$version.xcframework.zip"
echo "checksum for a binaryTarget: $(shasum -a 256 "$out/$name-$version.xcframework.zip" | awk '{print $1}')"
