#!/usr/bin/env bash
# Checks the zip of the XCFramework: that the static libraries of iOS are for the device and for the simulator, the headers, the module maps and the
# licenses, and links a Swift program against each iOS library, which can only be linked here. Run it on macOS.
#
# usage: check-xcframework.sh <zip>
set -u

if [ "$#" -ne 1 ]; then
  echo "usage: $0 <zip>" >&2
  exit 2
fi
zip=$1

here=$(cd "$(dirname "$0")" && pwd)
common=$here/../common
failures=0
fail() { echo "FAIL  $*"; failures=$((failures + 1)); }

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
ditto -x -k "$zip" "$work" || { echo "FAIL  $zip is not an archive"; exit 1; }
framework=$work/MoneroC.xcframework
[ -d "$framework" ] || { echo "FAIL  no MoneroC.xcframework at the top of the zip"; exit 1; }
plutil -lint "$framework/Info.plist" > /dev/null || fail "Info.plist is not valid"

for file in LICENSE THIRD-PARTY-NOTICES.md; do
  [ -s "$framework/$file" ] || fail "no $file"
done
for license in $(cd "$common/licenses" && find . -type f ! -path './source/*' | sed 's#^\./##'); do
  [ -s "$framework/licenses/$license" ] || fail "no licenses/$license"
done
[ ! -e "$framework/licenses/source" ] || fail "the source archive of libusb is in the XCFramework, and the library links no libusb"

# the slices of iOS: a static library each, for the device (arm64) and for the simulator (x86_64 and arm64), built for that platform. otool prints the
# number of the platform: 2 is iOS and 7 is the simulator
check_ios_slice() {
  local slice_dir=$1 expected_archs=$2 expected_platform=$3
  if [ ! -s "$slice_dir/libmonero-c.a" ]; then
    fail "no $(basename "$slice_dir")/libmonero-c.a"
    return
  fi
  local found arch platforms
  found=$(lipo -archs "$slice_dir/libmonero-c.a" 2> /dev/null)
  for arch in $expected_archs; do
    case " $found " in *" $arch "*) ;; *) fail "$(basename "$slice_dir") has no $arch slice ($found)" ;; esac
  done
  platforms=$(otool -l "$slice_dir/libmonero-c.a" 2> /dev/null | awk '/^ *platform / { print $2 }' | sort -u)
  [ -n "$platforms" ] || fail "$(basename "$slice_dir") has no object with a platform"
  if echo "$platforms" | grep -Ev "$expected_platform" > /dev/null; then
    fail "$(basename "$slice_dir") has objects for another platform than $expected_platform: $(echo "$platforms" | tr '\n' ' ')"
  fi
  grep -q 'module MoneroC' "$slice_dir/Headers/module.modulemap" || fail "no module map in $(basename "$slice_dir")"
  while read -r header; do
    [ -s "$slice_dir/Headers/$header" ] || fail "no header $header in $(basename "$slice_dir")"
  done < "$common/headers.txt"
}

device=$framework/ios-arm64
simulator=$framework/ios-arm64_x86_64-simulator
check_ios_slice "$device" arm64 '^(2|IOS)$'
check_ios_slice "$simulator" "x86_64 arm64" '^(7|IOSSIMULATOR)$'

# a Swift program for iOS that imports the module is linked against the static library, which finds what the library needs and the module map does
# not name. It is not run: this system has no device and no simulator booted
link_ios() {
  local sdk=$1 target=$2 slice_dir=$3
  xcrun --sdk "$sdk" swiftc -target "$target" -I "$slice_dir/Headers" "$here/smoke/smoke.swift" -L "$slice_dir" -lmonero-c -o "$work/smoke-$target" \
    || fail "the Swift program for $target does not link"
}
link_ios iphoneos arm64-apple-ios13.0 "$device"
link_ios iphonesimulator arm64-apple-ios13.0-simulator "$simulator"
link_ios iphonesimulator x86_64-apple-ios13.0-simulator "$simulator"

[ "$failures" -eq 0 ] || { echo "$failures check(s) failed"; exit 1; }
echo "the XCFramework is as expected"
