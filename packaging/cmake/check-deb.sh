#!/usr/bin/env bash
# Installs the two .deb packages of the library on the system that this runs on (Debian, Ubuntu and the like), as a user of that system does, and
# uses them: the runtime package is named after the soname of the library, the development package needs it, a program finds the library with CMake
# and with pkg-config, asks for the soname, and prints the ABI version, which is compared with the header. Then it checks the files of the packages
# with dpkg -V and removes them, which leaves nothing of them.
#
# It installs the compiler and CMake with apt and removes the packages, so run it as root on a system that can be changed, such as a container.
#
# usage: check-deb.sh <runtime .deb> <development .deb>   (in any order: the development package is libmonero-c-dev)
set -euo pipefail

if [ "$#" -ne 2 ]; then
  echo "usage: $0 <runtime .deb> <development .deb>" >&2
  exit 2
fi
runtime_deb=""
development_deb=""
for argument in "$@"; do
  path=$(cd "$(dirname "$argument")" && pwd)/$(basename "$argument")
  if [ "$(dpkg-deb -f "$path" Package)" = libmonero-c-dev ]; then development_deb=$path; else runtime_deb=$path; fi
done
[ -n "$runtime_deb" ] && [ -n "$development_deb" ] || { echo "the packages have to be a runtime one and libmonero-c-dev" >&2; exit 2; }

here=$(cd "$(dirname "$0")" && pwd)
root=$here/../..
abi=$(awk '/#define MONERO_C_ABI_VERSION_(MAJOR|MINOR|PATCH)/ {printf "%s%s", sep, $3; sep="."}' "$root/src/utils/monero_c_utils.h")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL  $*"; failures=$((failures + 1)); }

runtime=$(dpkg-deb -f "$runtime_deb" Package)
development=$(dpkg-deb -f "$development_deb" Package)
# the soname is in the library of the runtime package: libmonero-c.so.0.4, and the package is libmonero-c0.4
soversion=$(dpkg-deb -c "$runtime_deb" | sed -n 's|.* \./usr/lib/.*/libmonero-c\.so\.\([0-9][0-9.]*\) -> .*|\1|p')
[ -n "$soversion" ] || { echo "FAIL  the runtime package has no libmonero-c.so.<version>"; exit 1; }
# the soname follows the ABI, as the version of find_package() does: the major version, and major.minor while the major version is 0
IFS=. read -r abi_major abi_minor _ <<< "$abi"
if [ "$abi_major" = 0 ]; then expected_soversion=0.$abi_minor; else expected_soversion=$abi_major; fi
[ "$soversion" = "$expected_soversion" ] || fail "the soname of the package is libmonero-c.so.$soversion, and the ABI $abi asks for libmonero-c.so.$expected_soversion"
[ "$runtime" = "libmonero-c$soversion" ] || fail "the runtime package is $runtime, and the soname libmonero-c.so.$soversion asks for libmonero-c$soversion"
[ "$development" = libmonero-c-dev ] || fail "the development package is $development, not libmonero-c-dev"
dpkg-deb -f "$development_deb" Depends | grep -F "$runtime (= $(dpkg-deb -f "$runtime_deb" Version))" > /dev/null \
  || fail "the development package does not need the runtime package of its version: $(dpkg-deb -f "$development_deb" Depends)"

# The images of Debian and Ubuntu ask dpkg not to install documentation (path-exclude), and a system does
sed -i '/^path-exclude/d' /etc/dpkg/dpkg.cfg.d/* 2> /dev/null || true
apt-get update
apt-get install -y --no-install-recommends gcc libc6-dev cmake make pkg-config
# apt resolves what the runtime package needs from the system, which is how a user gets libusb
apt-get install -y --no-install-recommends "$runtime_deb" "$development_deb"
dpkg -s "$runtime" "$development" | grep -E '^(Package|Version|Depends):'
dpkg -L "$runtime" "$development" | grep -v '/include/\|/licenses/'

libdir=/usr/lib/$(gcc -print-multiarch)
for file in "$libdir/libmonero-c.so.$soversion" /usr/share/doc/monero_c/LICENSE /usr/share/doc/monero_c/THIRD-PARTY-NOTICES.md; do
  [ -e "$file" ] || fail "no $file"
  dpkg -S "$file" | grep -F "$runtime:" > /dev/null || fail "$file is not of $runtime"
done
for file in "$libdir/libmonero-c.so" "$libdir/pkgconfig/monero_c.pc" "$libdir/cmake/monero_c/monero_cConfig.cmake" /usr/include/monero_c/monero_c.h; do
  [ -e "$file" ] || fail "no $file"
  dpkg -S "$file" | grep -F "$development:" > /dev/null || fail "$file is not of $development"
done
# the name without a version only points at the library
[ "$(readlink "$libdir/libmonero-c.so")" = "libmonero-c.so.$soversion" ] || fail "libmonero-c.so does not point at libmonero-c.so.$soversion"
# not grep -q: it ends the pipe early, which pipefail counts as a failure of ldconfig
ldconfig -p | grep "libmonero-c\.so\.$soversion" > /dev/null || fail "libmonero-c.so.$soversion is not in the cache of the linker"

# only the version of the ABI is read, so the check says that the library loads with what it needs and that the install paths are the right ones.
# The programs ask for the soname, and not for the name without a version
cmake -S "$here/test" -B "$work/cmake" > /dev/null
cmake --build "$work/cmake" > /dev/null
"$work/cmake/consumer" "$abi" || fail "the program found with find_package() does not report the ABI version $abi"
readelf -d "$work/cmake/consumer" | grep -F "Shared library: [libmonero-c.so.$soversion]" > /dev/null || fail "the program found with find_package() does not ask for libmonero-c.so.$soversion"
# shellcheck disable=SC2046
cc "$here/test/main.c" $(pkg-config --cflags --libs monero_c) -o "$work/consumer-pc"
"$work/consumer-pc" "$abi" || fail "the program found with pkg-config does not report the ABI version $abi"
readelf -d "$work/consumer-pc" | grep -F "Shared library: [libmonero-c.so.$soversion]" > /dev/null || fail "the program found with pkg-config does not ask for libmonero-c.so.$soversion"

dpkg -V "$runtime" "$development" || fail "dpkg -V says that a file of the packages is not as it was installed"

# the development package can't be without the runtime package, so removing the runtime package takes both
apt-get remove -y "$runtime"
for package in "$runtime" "$development"; do
  status=$(dpkg-query -W -f='${db:Status-Status}' "$package" 2> /dev/null || true)
  [ "$status" != installed ] || fail "$package is still installed"
done
for file in "$libdir/libmonero-c.so" "$libdir/libmonero-c.so.$soversion" "$libdir/pkgconfig/monero_c.pc" "$libdir/cmake/monero_c" /usr/include/monero_c /usr/share/doc/monero_c; do
  [ ! -e "$file" ] || fail "$file is still there after the removal"
done

if [ "$failures" -ne 0 ]; then
  echo "$failures check(s) failed"
  exit 1
fi
system=$(grep '^PRETTY_NAME=' /etc/os-release | cut -d '=' -f 2- | tr -d '"')
echo "ok    $(basename "$runtime_deb") and $(basename "$development_deb") install, work and are removed on $system"
