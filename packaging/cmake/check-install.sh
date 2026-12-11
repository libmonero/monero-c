#!/usr/bin/env bash
# Runs the install rules of the build on macOS or on Windows (MSYS2, MinGW) and uses what they installed: the files are the expected ones and no
# other, a program finds the library with find_package() and with pkg-config, and prints its ABI version, which is compared with the header. The
# build folder is not built again, only installed. Linux has the same in build-linux.yml, with the paths of the .deb and the .rpm.
#
# On Windows the library is libmonero-c.dll in bin/ and its import library libmonero-c.dll.a in lib/, because a program finds a DLL through PATH and
# links an import library. On macOS the library is libmonero-c.dylib in lib/.
#
# usage: check-install.sh <build folder> <folder to install to>
set -u

if [ "$#" -ne 2 ]; then
  echo "usage: $0 <build folder> <folder to install to>" >&2
  exit 2
fi
build=$1
prefix=$(mkdir -p "$2" && cd "$2" && pwd)

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
abi=$(awk '/#define MONERO_C_ABI_VERSION_(MAJOR|MINOR|PATCH)/ {printf "%s%s", sep, $3; sep="."}' "$root/src/utils/monero_c_utils.h")
failures=0
fail() { echo "FAIL  $*"; failures=$((failures + 1)); }

# a native cmake and a native pkg-config of MSYS2 want the paths of Windows, with the drive letter
native() {
  if command -v cygpath > /dev/null; then cygpath -m "$1"; else printf '%s' "$1"; fi
}

case "$(uname -s)" in
  Darwin)
    library_files="lib/libmonero-c.dylib"
    exe_suffix=""
    # the executable finds a library that is installed under @rpath by an rpath, and the DLL by PATH
    rpath_flags="-Wl,-rpath,$prefix/lib"
    ;;
  MINGW* | MSYS* | CYGWIN*)
    library_files="bin/libmonero-c.dll lib/libmonero-c.dll.a"
    exe_suffix=".exe"
    rpath_flags=""
    ;;
  *)
    echo "this checks macOS and Windows, and Linux is checked by build-linux.yml" >&2
    exit 2
    ;;
esac

cmake --install "$build" --prefix "$(native "$prefix")" || { echo "FAIL  cmake --install failed"; exit 1; }

# the files that the rules install: the library, the headers of headers.txt under include/monero_c/, the files of find_package() and pkg-config, and
# the license of monero-c and the notices. The static library is not installed
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
{
  for file in $library_files; do echo "$file"; done
  tr -d '\r' < "$root/packaging/common/headers.txt" | while read -r header; do echo "include/monero_c/$header"; done
  echo lib/cmake/monero_c/monero_cConfig.cmake
  echo lib/cmake/monero_c/monero_cConfigVersion.cmake
  echo lib/cmake/monero_c/monero_cTargets.cmake
  echo lib/pkgconfig/monero_c.pc
  echo share/doc/monero_c/LICENSE
  echo share/doc/monero_c/THIRD-PARTY-NOTICES.md
} | LC_ALL=C sort > "$work/expected.txt"
# the exported targets have a file for each configuration, such as monero_cTargets-release.cmake
(cd "$prefix" && find . -type f | sed 's#^\./##' | grep -v '^lib/cmake/monero_c/monero_cTargets-.*\.cmake$' | LC_ALL=C sort) > "$work/installed.txt"
if ! diff "$work/expected.txt" "$work/installed.txt" > "$work/diff.txt"; then
  fail "the installed files are not the expected ones (< expected, > installed)"
  cat "$work/diff.txt"
fi
ls "$prefix"/lib/cmake/monero_c/monero_cTargets-*.cmake > /dev/null 2>&1 || fail "no monero_cTargets-<configuration>.cmake"
echo "installed:"
(cd "$prefix" && find . -type f | sed 's#^\./##' | LC_ALL=C sort)

# a program that finds the package with CMake. A DLL is found through PATH, and the import library is what is linked
cmake -S "$here/test" -B "$work/consumer" -DCMAKE_PREFIX_PATH="$(native "$prefix")" || fail "find_package(monero_c) did not configure"
cmake --build "$work/consumer" || fail "the consumer of find_package() did not build"
if ! PATH="$prefix/bin:$PATH" "$work/consumer/consumer$exe_suffix" "$abi"; then
  fail "the program of find_package() does not run, or has another ABI version than $abi"
fi

# and one that takes its flags from pkg-config
if command -v pkg-config > /dev/null; then
  cc=$(command -v cc || command -v gcc)
  pkg_config_flags=$(PKG_CONFIG_PATH="$(native "$prefix/lib/pkgconfig")" pkg-config --cflags --libs monero_c) || fail "pkg-config does not find monero_c"
  echo "pkg-config: $pkg_config_flags"
  # the flags are words of their own, and a path with a space is the rule on Windows, so the shell is left to split them as pkg-config printed them
  # shellcheck disable=SC2086
  if "$cc" "$here/test/main.c" $pkg_config_flags $rpath_flags -o "$work/consumer-pc$exe_suffix"; then
    PATH="$prefix/bin:$PATH" "$work/consumer-pc$exe_suffix" "$abi" || fail "the program of pkg-config does not run, or has another ABI version than $abi"
  else
    fail "the program of pkg-config does not build"
  fi
else
  fail "there is no pkg-config on this system"
fi

[ "$failures" -eq 0 ] || { echo "$failures check(s) failed"; exit 1; }
echo "the install is as expected"
