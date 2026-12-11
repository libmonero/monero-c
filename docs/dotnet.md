# .NET bindings

The solution includes C# unit and integration tests and the native ABI sources for browsing in Rider. The native NuGet package is built from [`monero.pkgproj`](../packaging/dotnet-core/monero.pkgproj).

## Build and test

Install the dependencies of [Building monero-c from source](../README.md#building-monero-c-from-source) and build shared libusb 1.0.27. The script builds monero-project, monero-cpp and then monero-c, in `build-dotnet`. Stage the native library and libusb under `runtimes/<rid>/native/`, then pack and test:

```sh
BUILD_DIR=build-dotnet ./bin/build_libmonero_c.sh -DBUILD_TESTS=ON -DMONERO_C_STATIC_DEPENDENCIES=ON -DMONERO_C_LIBUSB_SHARED_LIBRARY=/usr/local/lib/libusb-1.0.so
mkdir -p packaging/dotnet-core/runtimes/linux-x64/native packaging/dotnet-core/packages
cp build-dotnet/libmonero-c.so /usr/local/lib/libusb-1.0.so.0 packaging/dotnet-core/runtimes/linux-x64/native/
dotnet pack packaging/dotnet-core/monero.pkgproj --configuration Release
MONERO_C_BUILD_DIR="$PWD/build-dotnet" dotnet test monero-c.sln --configuration Release -p:MoneroCSkipNative=true
```

`-p:MoneroCSkipNative=true` keeps the solution from building the library again in `build/`, and `MONERO_C_BUILD_DIR` is where the C tests that it lists are.

The test projects refer to `Monero.Native` only if `packaging/dotnet-core/packages` has it, so that a clean checkout can be restored without it, as the automatic dependency submission of GitHub does. Building them without the package fails with the command that makes it.

Unit tests need no daemon. The integration test loads the package and calls `monero_utils_get_ring_size()`. NuGet keeps a package by id and version in `~/.nuget/packages`, so after rebuilding the library under the same version, delete `~/.nuget/packages/monero.native/<version>` before `dotnet test`, or the tests run on the old library.

## Package contents

CI packages `linux-x64`, `linux-arm64`, `linux-arm`, `linux-musl-x64`, `linux-musl-arm64`, `win-x64`, `osx-arm64`, `android-arm64`, `android-x64`, `ios-arm64`, `iossimulator-arm64` and `iossimulator-x64`, and runs the managed tests on that package on Ubuntu 22.04, Ubuntu 24.04, Debian 12 and Alpine (x64 and arm64), Windows x64 and macOS on Apple silicon. The runtime identifiers of Android and iOS are not run, and neither is `linux-arm`, which has no runner: its C unit tests run in qemu-user in the build. The [package README](../packaging/dotnet-core/README.md) lists the minimum version of each platform. Dependencies are linked statically except libusb on Linux, which is bundled as a shared library with its LGPL license and source archive. The Windows and macOS builds disable Trezor support, so `monero-c.dll` and `libmonero-c.dylib` do not import libusb, and the macOS package has no libusb at all. libusb is built with `--disable-udev`, so it does not need `libudev`.

For native CMake support in Rider, open the repository's [`CMakeLists.txt`](../CMakeLists.txt).

## Publish a release

[`RELEASING.md`](../RELEASING.md) describes it: the version in [`Version.props`](../packaging/dotnet-core/Version.props), the tag, the draft GitHub release that CI makes with the package, and the push of the package to GitHub Packages when the draft is published (the push to nuget.org is off for now). No API key is created or stored.

## Install from GitHub Packages

Publishing a draft release also pushes `Monero.Native` to the GitHub Packages registry of the `libmonero` organization (see [`publish-nuget.yml`](../.github/workflows/publish-nuget.yml)). GitHub Packages asks for a login even for public packages, so create a personal access token (classic) with the `read:packages` scope, add the source once and install the package:

```sh
dotnet nuget add source https://nuget.pkg.github.com/libmonero/index.json \
  --name github-libmonero \
  --username <github-user> \
  --password <token> \
  --store-password-in-clear-text

dotnet add package Monero.Native --version <version>
```

`--store-password-in-clear-text` is needed on Linux and macOS, where NuGet cannot encrypt the password.
