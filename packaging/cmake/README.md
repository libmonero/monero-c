# CMake, pkg-config and Linux packages

The install rules of monero-c, for C and C++ programs that use the shared library from an install, and the settings of CPack for `.deb` and `.rpm` packages.

`cmake --install` puts these in the prefix:

| Path | What |
| --- | --- |
| `lib/libmonero-c.so.<version>`, with the symlinks `libmonero-c.so.<soversion>` and `libmonero-c.so` (`lib/libmonero-c.dylib` on macOS; `bin/libmonero-c.dll` and its import library `lib/libmonero-c.dll.a` on Windows) | The shared library |
| `include/monero_c/` | The public headers, listed in [`headers.txt`](../common/headers.txt) |
| `lib/cmake/monero_c/` | `find_package(monero_c)` |
| `lib/pkgconfig/monero_c.pc` | `pkg-config monero_c` |
| `share/doc/monero_c/` | `LICENSE`, `THIRD-PARTY-NOTICES.md` and the license texts of `MONERO_C_LICENSES_DIR`, if it is set |

The paths follow `GNUInstallDirs`, so on Debian a prefix of `/usr` gives `lib/<multiarch>/`. The static library is not installed: it holds only the objects of monero-c, and a program that links it needs the archives of monero-cpp, monero-project and the other dependencies too.

The rules are on by default and `-DMONERO_C_INSTALL=OFF` leaves them out.

The rules have two components, which the packages below follow: `runtime` has the library with its soname and the licenses, and `development` has the headers, the name of the library without a version, `find_package()` and pkg-config. `cmake --install --component runtime` installs only what a program needs to run.

## The soname

The library of Linux has the soname `libmonero-c.so.<soversion>`, from the ABI version of `monero_utils_get_abi_version()`, in the way that `find_package()` matches it: the major version once there is one, and `0.<minor>` while the major version is 0, when a different minor version can break a program. The ABI 0.4.0 gives `libmonero-c.so.0.4`, the real file is `libmonero-c.so.0.4.0`, and `libmonero-c.so` is a symlink, which a program finds at build time. A program that links the library asks for the soname, so it loads only the library that it was built with.

Android, macOS and Windows have no versioned name. `-DMONERO_C_VERSIONED_SONAME=OFF` leaves it out on Linux too, which a build needs when its files are copied and run by the name `libmonero-c.so`: the executables that it links ask for the soname, which a copy of the file does not have. The CI does it for the builds that it stages for its tests, and it links the library again with the soname for the packages. The archives of the release, the NuGet package, the Dart package and the JAR have the library without it, and load it by its name or by its path.

## Use

```sh
cmake -S . -B build -DMONERO_C_STATIC_DEPENDENCIES=ON ...   # as in the README of the repository
cmake --build build
cmake --install build --prefix /opt/monero-c
```

With CMake:

```cmake
find_package(monero_c 0.2 REQUIRED)
target_link_libraries(app PRIVATE monero_c::monero_c)
```

The version of the package is the ABI version of `monero_utils_get_abi_version()`. The release is 0.x, so `find_package(monero_c 0.2)` accepts 0.2.x and refuses 0.3. A program that adds the repository with `add_subdirectory()` links the same name, `monero_c::monero_c`.

With pkg-config, which finds the prefix from the place of the `.pc` file, so an install can be moved:

```sh
cc app.c $(pkg-config --cflags --libs monero_c)
```

Include the header as `#include "monero_c.h"`. The headers include each other by their path under `include/monero_c/`, which is why the include path is that folder.

[`test/`](test) is a program that does both. The build of each system installs the library and runs it: Linux in `build-linux.yml`, with the paths of the packages, and macOS and Windows with [`check-install.sh`](check-install.sh), which also compares the installed files with the list that the rules should install. On Windows a program finds the DLL through `PATH`, and on macOS the executable has an rpath to the folder of the library.

## Packages

Configure with the prefix and the library directory of the system, build, then run CPack in the build folder:

```sh
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr ...
cmake --build build
(cd build && cpack -G DEB)   # libmonero-c<soversion>_<version>_<arch>.deb and libmonero-c-dev_<version>_<arch>.deb
(cd build && cpack -G RPM)   # monero-c-<version>-1.<arch>.rpm and monero-c-devel-<version>-1.<arch>.rpm
```

Each kind has two packages. The runtime package has the library and the licenses, and the development package has the headers, `libmonero-c.so`, the CMake files and `monero_c.pc`, and needs the runtime package of the same version. Debian names the runtime package after the soname, as its policy says (`libmonero-c0.4`), so that the packages of two sonames can be installed together. Fedora names it `monero-c` and the other `monero-c-devel`. Use a build that has the soname, which is the default: a library without it has no `libmonero-c.so` for the development package to point at.

A version with a prerelease, such as `0.2.0-alpha.1`, is `0.2.0~alpha.1` in the package, which sorts it before `0.2.0`. A build with `MONERO_C_STATIC_DEPENDENCIES` links libusb as a shared library and the rest statically, so the `.deb` says that it depends on `libc6`, `libstdc++6`, `libgcc-s1` and `libusb-1.0-0`; another build gets the dependencies from the libraries that it links. Pass `-DMONERO_C_LICENSES_DIR=<folder>` with the license texts of the statically linked dependencies, as the CI does, to put them in the package.

CI makes the `.deb` packages for x86-64 and ARM64 on Debian 12 and adds them to the draft release, and installs them on Debian 12, Ubuntu 22.04 and Ubuntu 24.04, on both, with [`check-deb.sh`](check-deb.sh): the runtime package is named after the soname, the development package needs it, a program finds the library with CMake and with pkg-config and asks for the soname, `dpkg -V` finds nothing changed, and removing the runtime package takes the development package with it. It makes the `.rpm` there too, with `rpmbuild` of Debian and `-DCMAKE_INSTALL_LIBDIR=lib64`, which is where Fedora and the systems of Red Hat look for 64-bit libraries, and installs it on Fedora 44 and on AlmaLinux 10, on x86-64 and on ARM64, with [`check-rpm.sh`](check-rpm.sh): the same checks, and the runtime package brings libusb. The release has both kinds, named with a `-` where the package has the `~`, because GitHub changes that character in a file name (`monero-c-0.5.0-alpha.1-1.x86_64.rpm`). The `.rpm` needs libstdc++ 3.4.30 (GCC 12), so it does not install on Red Hat Enterprise Linux 9 and what is built from it, which have GCC 11.

## Limits

* The soname changes with every minor version of the ABI while the major version is 0, and so does the name of the runtime package of Debian, because a different minor version can break a program. A distribution can ship the library for other packages from 1.0, when the soname is the major version.
* The runtime package has the licenses of the dependencies that the library links, and the development package has none, so install the first with it.
