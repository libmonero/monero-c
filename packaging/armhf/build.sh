#!/usr/bin/env bash
# Builds libmonero-c.so for 32-bit ARM with hardware floating point (armhf: ARMv7-A, as Debian armhf, Raspberry Pi OS 32-bit and the RID linux-arm of
# .NET) and checks it. It cross-compiles in a container of Debian 12 on x86-64 with the repository in the current folder, as root, and leaves the
# library and the libusb that goes with it in dist/:
#
#   docker run --rm -v "$PWD:/work" -w /work debian:12 env JOBS=1 bash packaging/armhf/build.sh
#
# build-containers.yml does that. The steps are the ones of build-linux.yml, with the compiler of arm-linux-gnueabihf and the dependencies installed in its
# sysroot: the ones that the library links are built from source, as static archives, and libusb as a shared library, which is LGPL and ships next to
# the library. The libraries that Debian takes from apt (libsodium, libzmq and the others) are the armhf ones of its multiarch. The C unit tests, which
# need no daemon, run with qemu-user, because the runners of GitHub (x86-64, and ARM64 cores that have no 32-bit mode) cannot run the code natively.
#
# JOBS is the number of jobs of make, 1 by default. The libraries are installed in the sysroot of the cross compiler, and boost in boost-install/,
# which a CI cache keeps between runs.
#
# With no argument the script runs all the stages, in this order: packages openssl expat unbound libusb hidapi boost monero-project monero-cpp monero-c ccache checks tests dist.
# With the names of stages it runs those, as build-containers.yml does, in a container that it keeps, to show a step for each one: the
# libraries stay in the container and the boost cache in boost-install/, so the stages have to run in the order above.
# the folder of ccache is put in the PATH inside the subshell of each dependency, and not in the rest of the script
# shellcheck disable=SC2030,SC2031
set -euo pipefail

JOBS=${JOBS:-1}
work=$(pwd)
triplet=arm-linux-gnueabihf
# the sysroot of the cross compiler of Debian: its gcc looks for headers in include/ and for libraries in lib/ without a flag, and CMake looks in it.
# qemu-user does not use it (no -L): the sysroot has the loader and the libc of libc6-armhf-cross, and the armhf libraries of apt need the ones of
# libc6:armhf, which the cache of ld.so finds. A loader and a libc of two versions of glibc crash in pthread_create, so qemu-user runs the loader of
# libc6:armhf (/lib/ld-linux-armhf.so.3), and the libusb that the sysroot holds is given by LD_LIBRARY_PATH
sysroot=/usr/$triplet

# the flags of build-linux.yml. The stack clash protection is not in the compiler for this architecture, and the library has none of the branch
# protection of x86 and ARM64
export CFLAGS="-O2 -fstack-protector-strong -D_FORTIFY_SOURCE=2"
export CXXFLAGS="$CFLAGS -D_GLIBCXX_ASSERTIONS"
# every project gets ccache as the compiler launcher, and the one of monero-project is turned off so that it is not wrapped twice
cmake_ccache=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
export CCACHE_DIR=${CCACHE_DIR:-$work/.ccache}
export CCACHE_MAXSIZE=1G
export CCACHE_COMPRESS=1
# ccache wraps the compilers that the links in this folder stand for, the ones of the cross compiler too. The steps of the dependencies put the folder
# in the PATH, and the ones of CMake have ccache as the compiler launcher
ccache_path=/usr/lib/ccache
# what pkg-config finds is the armhf libraries of the sysroot and of the multiarch of Debian, and not the ones of the build machine
export PKG_CONFIG_LIBDIR=$sysroot/lib/pkgconfig:/usr/lib/$triplet/pkgconfig:/usr/share/pkgconfig

# downloads a file and checks its SHA-256
fetch() {
  local url=$1 sum=$2 file
  file=$(basename "$url")
  wget --tries=5 --waitretry=5 --timeout=30 --retry-on-http-error=500,502,503,504 "$url"
  echo "$sum  $file" | sha256sum -c
}

build_dir=$(mktemp -d)
# the files of the container are root's, and the runner has to read, upload and delete them, also when the build fails
cleanup() {
  rm -rf "$build_dir"
  if [ -n "${HOST_UID:-}" ]; then chown -R "$HOST_UID:${HOST_GID:-$HOST_UID}" "$work"; fi
}
trap cleanup EXIT

# the file of CMake for every project that is built for the target
toolchain=/opt/armhf.cmake
cat > "$toolchain" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER $triplet-gcc)
set(CMAKE_CXX_COMPILER $triplet-g++)
set(CMAKE_C_FLAGS_INIT "-mfpu=vfpv3-d16")
set(CMAKE_CXX_FLAGS_INIT "-mfpu=vfpv3-d16")
set(CMAKE_FIND_ROOT_PATH $sysroot)
set(CMAKE_PREFIX_PATH $sysroot)
# programs, as protoc, are the ones of the build machine, and libraries and headers are the ones of the target
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)
# the programs that the build runs, as the tests, run in qemu-user, with the libusb of dist/
set(CMAKE_CROSSCOMPILING_EMULATOR /usr/bin/qemu-arm-static;-E;LD_LIBRARY_PATH=$work/dist)
EOF

# the stages, which build-containers.yml runs one at a time in a container that it keeps, to show a step for each; with no argument all of them run
all=0
group() { if [ "$all" = 1 ]; then echo "::group::$1"; fi; }
endgroup() { if [ "$all" = 1 ]; then echo "::endgroup::"; fi; }

stage_packages() {
  export DEBIAN_FRONTEND=noninteractive
  dpkg --add-architecture armhf
  for attempt in 1 2 3; do
    timeout 300 apt-get update && break
    [ "$attempt" -lt 3 ] || { echo "apt update failed three times"; exit 1; }
    sleep 20
  done
  for attempt in 1 2 3; do
    timeout 900 apt-get install -y --no-install-recommends \
      build-essential crossbuild-essential-armhf cmake pkg-config file perl wget curl git ca-certificates ccache autoconf libtool gperf bison flex python3 \
      bzip2 xz-utils protobuf-compiler qemu-user-static \
      libzmq3-dev:armhf libsodium-dev:armhf libunwind-dev:armhf liblzma-dev:armhf libreadline-dev:armhf libpgm-dev:armhf libprotobuf-dev:armhf \
      nettle-dev:armhf libevent-dev:armhf libudev-dev:armhf libc6:armhf libstdc++6:armhf libgcc-s1:armhf && break
    [ "$attempt" -lt 3 ] || { echo "apt failed three times"; exit 1; }
    echo "apt failed, a new try in 20 seconds"; sleep 20
  done
  # record versions of the distro libraries that get statically linked into the shipped binary
  dpkg -s libsodium-dev:armhf libprotobuf-dev:armhf libzmq3-dev:armhf | grep -E '^(Package|Version)' | sed 's/^/apt library: /'
  "$triplet-gcc" --version | head -1
  update-ccache-symlinks
  ccache --zero-stats
}

stage_openssl() {
  group "OpenSSL 3.5.10 (static)"
  cd "$build_dir"
  fetch https://github.com/openssl/openssl/releases/download/openssl-3.5.10/openssl-3.5.10.tar.gz 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
  tar xzf openssl-3.5.10.tar.gz
  (cd openssl-3.5.10 && export PATH=$ccache_path:$PATH && ./Configure linux-armv4 --cross-compile-prefix="$triplet-" --prefix="$sysroot" --openssldir=/etc/ssl --libdir=lib no-shared no-tests -fPIC \
    && make -j"$JOBS" && make install_sw)
  cp openssl-3.5.10/LICENSE.txt "$build_dir/openssl-Apache-2.0.txt"
  endgroup
}

stage_expat() {
  group "expat 2.11.0 (static)"
  cd "$build_dir"
  fetch https://github.com/libexpat/libexpat/releases/download/R_2_11_0/expat-2.11.0.tar.bz2 e4fad0deffe151dbb4ba23226211a4c607765bebfbe02772db3644a928482777
  tar -xf expat-2.11.0.tar.bz2
  (cd expat-2.11.0 && export PATH=$ccache_path:$PATH && ./configure --host="$triplet" --prefix="$sysroot" --enable-static --disable-shared --with-pic && make -j"$JOBS" && make install)
  endgroup
}

stage_unbound() {
  group "unbound 1.26.2 (static)"
  cd "$build_dir"
  fetch https://www.nlnetlabs.nl/downloads/unbound/unbound-1.26.2.tar.gz d8ee7aa6bbb3ff1be7d9e57637d0d0ec2f18273a8efff1a0afe2c665858b96f7
  tar xzf unbound-1.26.2.tar.gz
  # arc4random and arc4random_uniform are in glibc 2.36, and the ones that unbound finds there would make the library need it, so it builds its own, as in
  # build-linux.yml. malloc and realloc are the ones of glibc, which return a pointer for a size of 0, and a build for another machine cannot run the test
  (cd unbound-1.26.2 && export PATH=$ccache_path:$PATH && ./configure --host="$triplet" --prefix="$sysroot" --with-libexpat="$sysroot" --with-ssl="$sysroot" --enable-static --disable-shared --with-pic \
    ac_cv_func_arc4random=no ac_cv_func_arc4random_uniform=no ac_cv_func_malloc_0_nonnull=yes ac_cv_func_realloc_0_nonnull=yes \
    && make -j"$JOBS" && make install)
  endgroup
}

stage_libusb() {
  group "libusb 1.0.27 (shared)"
  cd "$build_dir"
  fetch https://github.com/libusb/libusb/releases/download/v1.0.27/libusb-1.0.27.tar.bz2 ffaa41d741a8a3bee244ac8e54a72ea05bf2879663c098c82fc5757853441575
  tar -xf libusb-1.0.27.tar.bz2
  (cd libusb-1.0.27 && export PATH=$ccache_path:$PATH && ./configure --host="$triplet" --prefix="$sysroot" --disable-static --enable-shared --disable-udev --with-pic && make -j"$JOBS" && make install)
  test -s "$sysroot/lib/libusb-1.0.so.0"
  endgroup
}

stage_hidapi() {
  group "hidapi 0.14.0 (static)"
  cd "$build_dir"
  fetch https://github.com/libusb/hidapi/archive/refs/tags/hidapi-0.14.0.tar.gz a5714234abe6e1f53647dd8cba7d69f65f71c558b7896ed218864ffcf405bcbd
  tar xzf hidapi-0.14.0.tar.gz
  (cd hidapi-hidapi-0.14.0 \
    && cmake -B build -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_INSTALL_PREFIX="$sysroot" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="$CFLAGS" -DCMAKE_CXX_FLAGS="$CXXFLAGS" \
         -DBUILD_SHARED_LIBS=OFF -DHIDAPI_WITH_HIDRAW=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5 . \
    && cmake --build build -j"$JOBS" && cmake --install build)
  endgroup
}

stage_boost() {
  # Boost is the same on every run, and ccache only helps with its compilation, so it is installed in a folder of its own, which the CI keeps, and then
  # copied to the sysroot. b2 is built by the compiler of this machine, and the libraries by the one of the target
  group "boost 1.85.0 (static)"
  cd "$build_dir"
  if [ ! -s "$work/boost-install/lib/libboost_system.a" ]; then
    fetch https://archives.boost.io/release/1.85.0/source/boost_1_85_0.tar.bz2 7009fe1faa1697476bdc7027703a2badb84e849b7b0baad5086b087b971f8617
    tar xf boost_1_85_0.tar.bz2
    (cd boost_1_85_0 \
      && ./bootstrap.sh --with-libraries=chrono,date_time,filesystem,locale,program_options,regex,serialization,system,thread \
      && echo "using gcc : arm : $triplet-g++ ;" > user-config.jam \
      && PATH=$ccache_path:$PATH ./b2 -j"$JOBS" --user-config=user-config.jam toolset=gcc-arm target-os=linux architecture=arm address-model=32 abi=aapcs binary-format=elf \
           --prefix="$work/boost-install" cxxflags="-fPIC $CXXFLAGS" cflags="-fPIC $CFLAGS" link=static runtime-link=shared boost.locale.icu=off install \
      && mkdir -p "$work/boost-install/share/doc/boost" && cp LICENSE_1_0.txt "$work/boost-install/share/doc/boost/")
  fi
  cp -R "$work/boost-install/." "$sysroot/"
  endgroup
}

stage_monero_project() {
  group "monero-project"
  cd "$work"
  # libp2p, which cryptonote_protocol links and nothing in the wallet uses, is left out: the objects of cryptonote_protocol
  # first and then its library, without the targets that it depends on
  (cd external/monero-cpp/external/monero-project && mkdir -p build/release && cd build/release \
    && cmake -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DSTATIC=ON -DBUILD_64=OFF -DARCH=armv7-a -DCMAKE_BUILD_TYPE=Release -DUSE_DEVICE_TREZOR=OFF \
         "${cmake_ccache[@]}" -DUSE_CCACHE=OFF ../../ \
    && make -j"$JOBS" wallet obj_cryptonote_protocol && make cryptonote_protocol/fast)
  endgroup
}

stage_monero_cpp() {
  group "monero-cpp"
  cd "$work"
  (cd external/monero-cpp && mkdir -p build && cd build \
    && cmake -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DBUILD_LIBRARY=ON -DBUILD_SAMPLE=OFF -DBUILD_SCRATCHPAD=OFF -DBUILD_TESTS=OFF -DBOOST_ROOT="$sysroot" \
         -DBoost_NO_SYSTEM_PATHS=ON "${cmake_ccache[@]}" .. \
    && cmake --build . --target monero-cpp-static -j"$JOBS")
  endgroup
}

stage_monero_c() {
  group "monero-c"
  cd "$work"
  # the files of the build are copied and run by the name libmonero-c.so, so it has no version in its soname, as the other builds of the CI
  mkdir -p build
  (cd build \
    && cmake -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DBUILD_TESTS=ON -DMONERO_C_VERSIONED_SONAME=OFF -DMONERO_C_STATIC_DEPENDENCIES=ON \
         -DMONERO_C_LIBUSB_SHARED_LIBRARY:FILEPATH="$sysroot/lib/libusb-1.0.so" -DBOOST_ROOT="$sysroot" -DBoost_NO_SYSTEM_PATHS=ON "${cmake_ccache[@]}" .. \
    && grep -Fxq "MONERO_C_LIBUSB_SHARED_LIBRARY:FILEPATH=$sysroot/lib/libusb-1.0.so" CMakeCache.txt \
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
  # the machine of the library, and what it needs from the system: glibc, the C++ library and the shared libusb
  readelf -h "$library" | grep -E 'Machine:.*ARM'
  readelf -A "$library" | grep -E 'Tag_CPU_arch|Tag_ABI_VFP_args|Tag_FP_arch'
  readelf -d "$library" | grep -E 'NEEDED|SONAME'
  unexpected=$(readelf -d "$library" | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p' \
    | grep -Ev '^(libc\.so\.6|libm\.so\.6|libstdc\+\+\.so\.6|libgcc_s\.so\.1|ld-linux-armhf\.so\.3|libusb-1\.0\.so\.0)$' || true)
  if [ -n "$unexpected" ]; then echo "the library needs what the system may not have: $unexpected"; exit 1; fi
  # the floor of glibc is the one of the other Linux builds
  floor=$("$triplet-objdump" -T "$library" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)
  echo "glibc floor: $floor"
  test "$(printf '%s\n%s\n' GLIBC_2.34 "$floor" | sort -V | tail -1)" = GLIBC_2.34 || { echo "the glibc floor of the library is $floor, above GLIBC_2.34"; exit 1; }
  cmake -DLIBRARY="$library" -DNM="$triplet-nm" -DEXPECTED=tests/c/abi/monero_c.symbols -P tests/c/abi/check_symbols.cmake
  OBJDUMP="$triplet-objdump" tests/c/abi/check_elf_hardening.sh "$library"
  endgroup
}

stage_tests() {
  # the C unit tests, which need no daemon, run in qemu-user, without -L (see the sysroot above), and find the libusb in dist/
  group "unit tests"
  cd "$work"
  mkdir -p dist
  cp -L "$sysroot/lib/libusb-1.0.so.0" dist/
  for test in utils daemon wallet wallet_keys wallet_offline wallet_multisig rpc_connection abi arguments fuzz threads cpp; do
    echo "monero_c_${test}_unit_tests"
    timeout 1800 qemu-arm-static -E LD_LIBRARY_PATH="$work/dist" "build/tests/c/unit/monero_c_${test}_unit_tests"
  done
  endgroup
}

stage_dist() {
  cp build/libmonero-c.so dist/
}

stages=("$@")
if [ "${#stages[@]}" -eq 0 ]; then
  all=1
  stages=(packages openssl expat unbound libusb hidapi boost monero-project monero-cpp monero-c ccache checks tests dist)
fi
for stage in "${stages[@]}"; do
  declare -F "stage_${stage//-/_}" > /dev/null || { echo "no stage $stage: ${stages[*]}" >&2; exit 2; }
done
for stage in "${stages[@]}"; do
  "stage_${stage//-/_}"
done
