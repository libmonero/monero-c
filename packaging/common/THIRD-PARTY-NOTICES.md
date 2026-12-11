# Third-party notices

The monero-c packages (`Monero.Native` and the packages for the other
languages) contain native code from this project and its dependencies.
The license texts listed below are included in each package at the indicated
paths. The applicable set of linked components can differ by platform and
build configuration.

| Component | License | License text |
| --- | --- | --- |
| monero-c | MIT | `LICENSE` at the package root |
| monero-cpp | MIT | `licenses/monero-cpp-MIT.txt` |
| Monero Project | BSD-3-Clause, with MIT-licensed portions | `licenses/monero-project-BSD-3-Clause.txt` |
| Monero epee | BSD-3-Clause | `licenses/epee-BSD-3-Clause.txt` |
| RandomX | BSD-3-Clause | `licenses/randomx-BSD-3-Clause.txt` |
| LMDB | OLDAP-2.8 | `licenses/lmdb-OLDAP-2.8.txt` |
| RapidJSON | MIT | `licenses/rapidjson-MIT.txt` |
| Easylogging++ | MIT | `licenses/easyloggingpp-MIT.txt` |
| QR Code generator by Project Nayuki | MIT | `licenses/qrcodegen-MIT.txt` |
| OpenAES | BSD-3-Clause | `licenses/openaes-BSD-3-Clause.txt` |
| Boost | BSL-1.0 | `licenses/boost-BSL-1.0.txt` |
| OpenSSL | Apache-2.0 | `licenses/openssl-Apache-2.0.txt` |
| Expat | MIT | `licenses/expat-MIT.txt` |
| Unbound | BSD-3-Clause | `licenses/unbound-BSD-3-Clause.txt` |
| libsodium | ISC | `licenses/libsodium-ISC.txt` |
| Protocol Buffers | BSD-3-Clause | `licenses/protobuf-BSD-3-Clause.txt` |
| HIDAPI (BSD-style license selected) | BSD-3-Clause | `licenses/hidapi-BSD-3-Clause.txt` |
| libusb | LGPL-2.1-or-later | `licenses/libusb-LGPL-2.1.txt` |
| libevent, macOS only | BSD-3-Clause | `licenses/libevent-BSD-3-Clause.txt` |
| nghttp2, macOS only | MIT | `licenses/nghttp2-MIT.txt` |
| winpthreads (mingw-w64), Windows only | MIT and BSD-3-Clause (Lockless Inc.) | `licenses/winpthreads-COPYING.txt` |
| mingw-w64 C runtime, Windows only, linked statically | Several permissive licenses, and LGPL-2.1-or-later for headers imported from Wine. The file lists them | `licenses/mingw-w64-runtime-COPYING.txt` |
| LLVM C++ runtime (libc++, libc++abi, libunwind) of the Android NDK, Android only, linked statically | Apache-2.0 with LLVM Exceptions | `licenses/llvm-project-Apache-2.0-LLVM-exception.txt`, taken from `NOTICE.toolchain` of NDK r30 |
| GCC runtime libraries (libgcc, libstdc++), Windows only, linked statically | GPL-3.0-or-later with the GCC Runtime Library Exception 3.1 | `licenses/gcc-runtime-GPL-3.0.txt` and `licenses/gcc-runtime-COPYING.RUNTIME.txt` |

The build disables Trezor support (`USE_DEVICE_TREZOR=OFF`), so the LGPL-3.0
Trezor common code is not intended to be part of these binaries.

## LGPL component distribution

The packages carry a separately packaged shared libusb runtime for the Linux
and Windows libraries, next to `libmonero-c`, so the native loader can locate
it from the package directory. The macOS and Android libraries link no libusb,
because their builds disable Trezor support and the libraries use none of it,
and a package of only those platforms has no libusb source archive.
A package with the Linux or Windows libraries also includes the exact
`libusb-1.0.27` source archive at `licenses/source/libusb-1.0.27.tar.bz2` and
the corresponding LGPL license text. The CI checks that every Linux and
Windows RID has the shared runtime, that libusb is dynamically linked on
Linux, and that the macOS libraries link none. Recipients can replace the
shared library with a compatible modified build.

This inventory is based on the checked-in CMake link configuration and CI
dependency sources. The package workflow stages these license texts from the
Linux x64 build, verifies the libusb runtime assets for every RID, and runs
`check-notices.sh`, which looks in the libraries of every RID for the function
names of each component and fails when a component that is linked has no
license text, or has no notice at all, like ZeroMQ. Unbound uses its own
event loop on Windows, so libevent is linked on macOS only, and ZeroMQ is not
linked on any RID. Review the complete dependency closure and distribution
obligations before publication; this file is not legal advice.
