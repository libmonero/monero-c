#!/usr/bin/env bash
# Builds libmonero-c.so for musl, the C library of Alpine Linux, and checks it. It runs in a container of Alpine with the repository in the current
# folder, as root, and leaves the library and the libusb that goes with it in dist/:
#
#   docker run --rm -v "$PWD:/work" -w /work alpine:3.22 sh -c 'apk add --no-cache bash && JOBS=1 bash packaging/musl/build.sh'
#
# build-containers.yml does that for x86-64 and ARM64. The steps are the ones of build-linux.yml: the dependencies that the library links are built
# from source, as static archives, and libusb as a shared library, which is LGPL and ships next to the library. The libraries that Debian takes from
# apt (libsodium and libzmq) are built here too, because Alpine has no static libzmq. What differs from glibc: OpenSSL is built without async (musl
# has no ucontext), the flags have no FORTIFY_SOURCE (musl ignores it), and the library needs libstdc++ and libgcc_s of the system, as the one of glibc.
#
# JOBS is the number of jobs of make, 1 by default. The libraries are installed in /usr/local, and boost in boost-install/, which a CI cache keeps
# between runs.
#
# With no argument the script runs all the stages, in this order: packages openssl expat unbound libusb hidapi libsodium zeromq boost monero-project monero-cpp monero-c ccache checks tests dist.
# With the names of stages it runs those, as build-containers.yml does, in a container that it keeps, to show a step for each one: the
# libraries stay in the container and the boost cache in boost-install/, so the stages have to run in the order above.
# the folder of ccache is put in the PATH inside the subshell of each dependency, and not in the rest of the script
# shellcheck disable=SC2030,SC2031
set -euo pipefail

JOBS=${JOBS:-1}
work=$(pwd)

cpu=$(uname -m)
case "$cpu" in
  x86_64) march=x86-64; hardening="-fcf-protection=full"; musl_arch=x86_64 ;;
  aarch64) march=armv8-a; hardening=""; musl_arch=aarch64 ;;
  *) echo "no build for $cpu"; exit 1 ;;
esac

# the flags of build-linux.yml, without FORTIFY_SOURCE
export CFLAGS="-O2 -fstack-protector-strong -fstack-clash-protection $hardening"
export CXXFLAGS="$CFLAGS -D_GLIBCXX_ASSERTIONS"
# every project gets ccache as the compiler launcher, and the one of monero-project is turned off so that it is not wrapped twice
cmake_ccache=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
export CCACHE_DIR=${CCACHE_DIR:-$work/.ccache}
export CCACHE_MAXSIZE=1G
export CCACHE_COMPRESS=1
# ccache wraps gcc and g++, which the links in this folder stand for. The steps of the dependencies put the folder in the PATH, and the ones of
# CMake have ccache as the compiler launcher
ccache_path=/usr/lib/ccache/bin

# downloads a file and checks its SHA-256
fetch() {
  local url=$1 sum=$2 file
  file=$(basename "$url")
  wget --tries=5 --waitretry=5 --timeout=30 "$url"
  echo "$sum  $file" | sha256sum -c
}

build_dir=$(mktemp -d)
# the files of the container are root's, and the runner has to read, upload and delete them, also when the build fails
cleanup() {
  rm -rf "$build_dir"
  if [ -n "${HOST_UID:-}" ]; then chown -R "$HOST_UID:${HOST_GID:-$HOST_UID}" "$work"; fi
}
trap cleanup EXIT

# the stages, which build-containers.yml runs one at a time in a container that it keeps, to show a step for each; with no argument all of them run
all=0
group() { if [ "$all" = 1 ]; then echo "::group::$1"; fi; }
endgroup() { if [ "$all" = 1 ]; then echo "::endgroup::"; fi; }

stage_packages() {
  # the system and the packages, from the container. The libraries that this script builds are not in the list
  apk add --no-cache build-base cmake linux-headers git bash wget curl perl file python3 pkgconf ccache autoconf automake libtool gperf bison flex tar bzip2 protobuf-dev \
    libunwind-dev libunwind-static xz-dev xz-static readline-dev readline-static libevent-dev libevent-static nettle-dev eudev-dev
  apk info -v libunwind-static xz-static readline-static libevent-static | sed 's/^/apk library: /'
  ccache --zero-stats
}

stage_openssl() {
  group "OpenSSL 3.5.10 (static)"
  cd "$build_dir"
  fetch https://github.com/openssl/openssl/releases/download/openssl-3.5.10/openssl-3.5.10.tar.gz 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
  tar xzf openssl-3.5.10.tar.gz
  (cd openssl-3.5.10 && export PATH=$ccache_path:$PATH && ./config --prefix=/usr/local --openssldir=/etc/ssl --libdir=lib no-shared no-tests no-async -fPIC && make -j"$JOBS" && make install_sw)
  cp openssl-3.5.10/LICENSE.txt "$build_dir/openssl-Apache-2.0.txt"
  endgroup
}

stage_expat() {
  group "expat 2.11.0 (static)"
  cd "$build_dir"
  fetch https://github.com/libexpat/libexpat/releases/download/R_2_11_0/expat-2.11.0.tar.bz2 e4fad0deffe151dbb4ba23226211a4c607765bebfbe02772db3644a928482777
  tar -xf expat-2.11.0.tar.bz2
  (cd expat-2.11.0 && export PATH=$ccache_path:$PATH && ./configure --enable-static --disable-shared --with-pic && make -j"$JOBS" && make install)
  endgroup
}

stage_unbound() {
  group "unbound 1.26.2 (static)"
  cd "$build_dir"
  fetch https://www.nlnetlabs.nl/downloads/unbound/unbound-1.26.2.tar.gz d8ee7aa6bbb3ff1be7d9e57637d0d0ec2f18273a8efff1a0afe2c665858b96f7
  tar xzf unbound-1.26.2.tar.gz
  (cd unbound-1.26.2 && export PATH=$ccache_path:$PATH && ./configure --with-libexpat=/usr/local --with-ssl=/usr/local --enable-static --disable-shared --with-pic && make -j"$JOBS" && make install)
  endgroup
}

stage_libusb() {
  group "libusb 1.0.27 (shared)"
  cd "$build_dir"
  fetch https://github.com/libusb/libusb/releases/download/v1.0.27/libusb-1.0.27.tar.bz2 ffaa41d741a8a3bee244ac8e54a72ea05bf2879663c098c82fc5757853441575
  tar -xf libusb-1.0.27.tar.bz2
  (cd libusb-1.0.27 && export PATH=$ccache_path:$PATH && ./configure --disable-static --enable-shared --disable-udev --with-pic && make -j"$JOBS" && make install)
  test -s /usr/local/lib/libusb-1.0.so.0
  endgroup
}

stage_hidapi() {
  group "hidapi 0.14.0 (static)"
  cd "$build_dir"
  fetch https://github.com/libusb/hidapi/archive/refs/tags/hidapi-0.14.0.tar.gz a5714234abe6e1f53647dd8cba7d69f65f71c558b7896ed218864ffcf405bcbd
  tar xzf hidapi-0.14.0.tar.gz
  (cd hidapi-hidapi-0.14.0 \
    && cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="$CFLAGS" -DCMAKE_CXX_FLAGS="$CXXFLAGS" -DBUILD_SHARED_LIBS=OFF -DHIDAPI_WITH_HIDRAW=OFF \
         -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5 . \
    && cmake --build build -j"$JOBS" && cmake --install build)
  endgroup
}

stage_libsodium() {
  group "libsodium 1.0.22 (static)"
  cd "$build_dir"
  fetch https://github.com/jedisct1/libsodium/releases/download/1.0.22-RELEASE/libsodium-1.0.22.tar.gz adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349
  tar xzf libsodium-1.0.22.tar.gz
  (cd libsodium-1.0.22 && export PATH=$ccache_path:$PATH && ./configure --enable-static --disable-shared --with-pic && make -j"$JOBS" && make install)
  endgroup
}

stage_zeromq() {
  group "zeromq 4.3.5 (static)"
  cd "$build_dir"
  fetch https://github.com/zeromq/libzmq/releases/download/v4.3.5/zeromq-4.3.5.tar.gz 6653ef5910f17954861fe72332e68b03ca6e4d9c7160eb3a8de5a5a913bfab43
  tar xzf zeromq-4.3.5.tar.gz
  (cd zeromq-4.3.5 \
    && cmake -B build "${cmake_ccache[@]}" -DCMAKE_C_FLAGS="$CFLAGS" -DCMAKE_CXX_FLAGS="$CXXFLAGS" -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
         -DCMAKE_INSTALL_PREFIX=/usr/local -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DZMQ_BUILD_TESTS=OFF -DWITH_LIBSODIUM=OFF -DWITH_LIBBSD=OFF -DWITH_DOCS=OFF \
         -DWITH_PERF_TOOL=OFF -DENABLE_DRAFTS=OFF -DENABLE_CPACK=OFF \
    && cmake --build build -j"$JOBS" && cmake --install build)
  endgroup
}

stage_boost() {
  # Boost is the same on every run, and ccache only helps with its compilation, so it is installed in a folder of its own, which the CI keeps, and then
  # copied to /usr/local
  group "boost 1.85.0 (static)"
  cd "$build_dir"
  if [ ! -s "$work/boost-install/lib/libboost_system.a" ]; then
    fetch https://archives.boost.io/release/1.85.0/source/boost_1_85_0.tar.bz2 7009fe1faa1697476bdc7027703a2badb84e849b7b0baad5086b087b971f8617
    tar xf boost_1_85_0.tar.bz2
    (cd boost_1_85_0 \
      && ./bootstrap.sh --with-libraries=chrono,date_time,filesystem,locale,program_options,regex,serialization,system,thread \
      && PATH=$ccache_path:$PATH ./b2 -j"$JOBS" --prefix="$work/boost-install" cxxflags="-fPIC $CXXFLAGS" cflags="-fPIC $CFLAGS" link=static runtime-link=shared boost.locale.icu=off install \
      && mkdir -p "$work/boost-install/share/doc/boost" && cp LICENSE_1_0.txt "$work/boost-install/share/doc/boost/")
  fi
  cp -R "$work/boost-install/." /usr/local/
  endgroup
}

stage_monero_project() {
  group "monero-project"
  cd "$work"
  # libp2p, which cryptonote_protocol links and nothing in the wallet uses, is left out: the objects of cryptonote_protocol
  # first and then its library, without the targets that it depends on
  (cd external/monero-cpp/external/monero-project && mkdir -p build/release && cd build/release \
    && cmake -DSTATIC=ON -DBUILD_64=ON -DARCH="$march" -DCMAKE_BUILD_TYPE=Release -DUSE_DEVICE_TREZOR=OFF -DSTACK_TRACE=OFF "${cmake_ccache[@]}" -DUSE_CCACHE=OFF ../../ \
    && make -j"$JOBS" wallet obj_cryptonote_protocol && make cryptonote_protocol/fast)
  endgroup
}

stage_monero_cpp() {
  group "monero-cpp"
  cd "$work"
  (cd external/monero-cpp && git apply "$work/packaging/musl/monero-cpp-protobuf.patch" && mkdir -p build && cd build \
    && cmake -DBUILD_LIBRARY=ON -DBUILD_SAMPLE=OFF -DBUILD_SCRATCHPAD=OFF -DBUILD_TESTS=OFF -DBOOST_ROOT=/usr/local -DBoost_NO_SYSTEM_PATHS=ON "${cmake_ccache[@]}" .. \
    && cmake --build . --target monero-cpp-static -j"$JOBS")
  endgroup
}

stage_monero_c() {
  group "monero-c"
  cd "$work"
  # the files of the build are copied and run by the name libmonero-c.so, so it has no version in its soname, as the other builds of the CI
  git apply "$work/packaging/musl/monero-c-protobuf.patch"
  mkdir -p build
  (cd build \
    && cmake -DBUILD_TESTS=ON -DMONERO_C_VERSIONED_SONAME=OFF -DMONERO_C_STATIC_DEPENDENCIES=ON -DMONERO_C_LIBUSB_SHARED_LIBRARY:FILEPATH=/usr/local/lib/libusb-1.0.so \
         -DBOOST_ROOT=/usr/local -DBoost_NO_SYSTEM_PATHS=ON "${cmake_ccache[@]}" .. \
    && grep -Fxq 'MONERO_C_LIBUSB_SHARED_LIBRARY:FILEPATH=/usr/local/lib/libusb-1.0.so' CMakeCache.txt \
    && cmake --build . -j"$JOBS")
  endgroup
}

stage_ccache() {
  ccache --show-stats
}

stage_checks() {
  group "checks"
  cd "$work"
  library=build/libmonero-c.so
  # the machine of the library, and what it needs from the system: the C library of musl, the C++ library and the shared libusb
  readelf -h "$library" | grep -E 'Machine:'
  readelf -d "$library" | grep -E 'NEEDED|SONAME'
  unexpected=$(readelf -d "$library" | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p' \
    | grep -Ev "^(libc\\.musl-$musl_arch\\.so\\.1|libstdc\\+\\+\\.so\\.6|libgcc_s\\.so\\.1|libusb-1\\.0\\.so\\.0)\$" || true)
  if [ -n "$unexpected" ]; then echo "the library needs what the system may not have: $unexpected"; exit 1; fi
  cmake -DLIBRARY="$library" -DEXPECTED=tests/c/abi/monero_c.symbols -P tests/c/abi/check_symbols.cmake
  # musl has no FORTIFY_SOURCE, which the check counts on glibc
  MIN_FORTIFY_IMPORTS=0 tests/c/abi/check_elf_hardening.sh "$library"
  endgroup
}

stage_tests() {
  # the C unit tests, which need no daemon, run here because the container is musl
  group "unit tests"
  cd "$work"
  for test in utils daemon wallet wallet_keys wallet_offline wallet_multisig rpc_connection abi arguments fuzz threads cpp; do
    "build/tests/c/unit/monero_c_${test}_unit_tests"
  done
  endgroup
}

stage_dist() {
  mkdir -p dist
  cp build/libmonero-c.so dist/
  cp -L /usr/local/lib/libusb-1.0.so.0 dist/
}

stages=("$@")
if [ "${#stages[@]}" -eq 0 ]; then
  all=1
  stages=(packages openssl expat unbound libusb hidapi libsodium zeromq boost monero-project monero-cpp monero-c ccache checks tests dist)
fi
for stage in "${stages[@]}"; do
  declare -F "stage_${stage//-/_}" > /dev/null || { echo "no stage $stage: ${stages[*]}" >&2; exit 2; }
done
for stage in "${stages[@]}"; do
  "stage_${stage//-/_}"
done
