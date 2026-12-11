#!/usr/bin/env bash
# Installs the two .rpm packages of the library on the system that this runs on (Fedora, AlmaLinux and the like), as a user of that system does, and
# uses them: the development package needs the runtime package, a program finds the library with CMake and with pkg-config, asks for the soname,
# and prints the ABI version, which is compared with the header. Then it checks the files of the packages with rpm -V and removes them, which
# leaves nothing of them.
#
# It installs the compiler and CMake with dnf and removes the packages, so run it as root on a system that can be changed, such as a container.
#
# usage: check-rpm.sh <runtime rpm> <development rpm>   (in any order: the development package is the one that is named monero-c-devel)
set -euo pipefail

if [ "$#" -ne 2 ]; then
  echo "usage: $0 <runtime rpm> <development rpm>" >&2
  exit 2
fi
runtime_rpm=""
development_rpm=""
for argument in "$@"; do
  path=$(cd "$(dirname "$argument")" && pwd)/$(basename "$argument")
  case "$(rpm -qp --queryformat '%{NAME}' "$path")" in
    monero-c) runtime_rpm=$path ;;
    monero-c-devel) development_rpm=$path ;;
  esac
done
[ -n "$runtime_rpm" ] && [ -n "$development_rpm" ] || { echo "the packages have to be monero-c and monero-c-devel" >&2; exit 2; }

here=$(cd "$(dirname "$0")" && pwd)
root=$here/../..
abi=$(awk '/#define MONERO_C_ABI_VERSION_(MAJOR|MINOR|PATCH)/ {printf "%s%s", sep, $3; sep="."}' "$root/src/utils/monero_c_utils.h")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL  $*"; failures=$((failures + 1)); }

# the soname is the name of the symlink of the runtime package: libmonero-c.so.0.4. It follows the ABI, as the version of find_package() does: the
# major version, and major.minor while the major version is 0
soversion=$(rpm -qp --dump "$runtime_rpm" | awk '$1 ~ /\/libmonero-c\.so\.[0-9.]+$/ && $NF != "X" { sub(".*libmonero-c[.]so[.]", "", $1); print $1 }')
[ -n "$soversion" ] || { echo "FAIL  the runtime package has no symlink libmonero-c.so.<version>"; exit 1; }
IFS=. read -r abi_major abi_minor _ <<< "$abi"
if [ "$abi_major" = 0 ]; then expected_soversion=0.$abi_minor; else expected_soversion=$abi_major; fi
[ "$soversion" = "$expected_soversion" ] || fail "the soname of the package is libmonero-c.so.$soversion, and the ABI $abi asks for libmonero-c.so.$expected_soversion"
runtime_nevra=$(rpm -qp --queryformat '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}' "$runtime_rpm")
development_nevra=$(rpm -qp --queryformat '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}' "$development_rpm")
rpm -qp --requires "$development_rpm" | grep -F "monero-c = $(rpm -qp --queryformat '%{VERSION}-%{RELEASE}' "$runtime_rpm")" > /dev/null \
  || fail "the development package does not need the runtime package of its version"

dnf -y install gcc cmake make pkgconf-pkg-config
# dnf resolves what the packages require from the system, which is how a user gets libusb. The images of Fedora ask dnf not to install documentation
# (tsflags=nodocs), and a system does
dnf -y --setopt=tsflags= install "$runtime_rpm" "$development_rpm"
rpm -qi monero-c monero-c-devel
rpm -ql monero-c monero-c-devel | grep -v '/include/\|/licenses/'
rpm -q --requires monero-c | grep -v '(GLIBC\|(GLIBCXX\|(CXXABI\|(GCC_'
rpm -q libusb1 || fail "the package did not bring libusb"

# 64-bit libraries are in lib64 on these systems, which the linker finds without a path
for file in /usr/lib64/libmonero-c.so.$soversion /usr/share/doc/monero_c/LICENSE /usr/share/doc/monero_c/THIRD-PARTY-NOTICES.md; do
  [ -e "$file" ] || fail "no $file"
  [ "$(rpm -qf "$file" 2> /dev/null)" = "$runtime_nevra" ] || fail "$file is not of monero-c"
done
for file in /usr/lib64/libmonero-c.so /usr/lib64/pkgconfig/monero_c.pc /usr/lib64/cmake/monero_c/monero_cConfig.cmake /usr/include/monero_c/monero_c.h; do
  [ -e "$file" ] || fail "no $file"
  [ "$(rpm -qf "$file" 2> /dev/null)" = "$development_nevra" ] || fail "$file is not of monero-c-devel"
done
# the name without a version only points at the library
[ "$(readlink /usr/lib64/libmonero-c.so)" = "libmonero-c.so.$soversion" ] || fail "libmonero-c.so does not point at libmonero-c.so.$soversion"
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

rpm -V monero-c monero-c-devel || fail "rpm -V says that a file of the packages is not as it was installed"

# the development package can't be without the runtime package, so removing the runtime package takes both
dnf -y remove monero-c
for package in monero-c monero-c-devel; do
  if rpm -q "$package" > /dev/null; then fail "$package is still installed"; fi
done
for file in /usr/lib64/libmonero-c.so /usr/lib64/libmonero-c.so.$soversion /usr/lib64/pkgconfig/monero_c.pc /usr/lib64/cmake/monero_c /usr/include/monero_c \
  /usr/share/doc/monero_c; do
  [ ! -e "$file" ] || fail "$file is still there after the removal"
done

if [ "$failures" -ne 0 ]; then
  echo "$failures check(s) failed"
  exit 1
fi
system=$(grep '^PRETTY_NAME=' /etc/os-release | cut -d '=' -f 2- | tr -d '"')
echo "ok    $(basename "$runtime_rpm") and $(basename "$development_rpm") install, work and are removed on $system"
