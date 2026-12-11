# MoneroC.xcframework

The libraries of monero-c as an XCFramework, for Swift and C programs on iOS. It has a static `libmonero-c.a` for iOS devices and one for the iOS simulator, the headers, and a module map that makes `import MoneroC` work in Swift. There is no slice for macOS: an XCFramework can not have a dynamic library next to static ones. A Mac program uses `libmonero-c.dylib` of the archive `monero-c-<version>-mac-arm64.tar.gz` of the release, or the NuGet package.

This is an alpha version. The C API can still change between versions.

## Contents

The zip `MoneroC-<version>.xcframework.zip` has `MoneroC.xcframework/`:

| Path | What |
| --- | --- |
| `ios-arm64/libmonero-c.a` | The static library for iOS devices (arm64). iOS 13.0 or newer |
| `ios-arm64_x86_64-simulator/libmonero-c.a` | The static library for the iOS simulator, on Apple silicon and on Intel in one file. iOS 13.0 or newer |
| `ios-*/Headers/` | The public headers and `module.modulemap` (module `MoneroC`) |
| `LICENSE`, `THIRD-PARTY-NOTICES.md`, `licenses/` | The licenses. The library links no libusb, so there is no source archive of it |

The iOS libraries have monero-cpp, monero-project and the dependencies in the archive, because an app that links a static library has no other way to get them. The module map names the system libraries that they need, `c++` and `iconv`, and Xcode links them when the app imports `MoneroC`. They are built without Trezor and Ledger, which need HID and USB that an iOS app does not have, and without libusb. Mac Catalyst and visionOS have no slice.

## Use

In a Swift package, add the zip as a binary target. The checksum is the SHA-256 of the zip, which `SHA256SUMS.txt` of the release lists, and `swift package compute-checksum` gives the same:

```swift
.binaryTarget(
    name: "MoneroC",
    url: "https://github.com/libmonero/monero-c/releases/download/v<version>/MoneroC-<version>.xcframework.zip",
    checksum: "<sha256 of the zip>"
)
```

```swift
import MoneroC

var major: UInt32 = 0, minor: UInt32 = 0, patch: UInt32 = 0
if monero_utils_get_abi_version(&major, &minor, &patch) == MONERO_OK {
    print("monero_c \(major).\(minor).\(patch)")
}
```

Call `monero_utils_get_abi_version()` after the program starts and compare the major and minor versions with the ones your code was written for. While the major version is 0, a different minor version can break callers.

A program that is not a Swift package links the library in the folder of the slice: `-I <slice>/Headers -L <slice> -lmonero-c`. The check of the CI links [`smoke/smoke.swift`](smoke/smoke.swift) against each slice.

## Limits

* The libraries are signed ad hoc, not with a Developer ID, and they are not notarized.
* The static library of iOS has its own OpenSSL, Boost and the other dependencies, and exports all of their symbols. An app that links another copy of one of them, such as OpenSSL, can get a duplicate symbol at link time.
* iOS has no file with the certificates of the system. To connect to a daemon with TLS and `sslVerify` on, give the library a PEM file with `SSL_CERT_FILE` before the first connection.
* The iOS libraries are built and linked in CI, and nothing runs on an iOS device or simulator there yet.

## Notes for callers

* Strings are UTF-8. A string or buffer that a function returns in an `out_*` parameter is released with `monero_utils_free()`, and the seed, the private keys and the tx key with `monero_utils_free_secret()`.
* `monero_last_error()`, `monero_last_error_code()` and `monero_last_error_rpc_code()` are of the calling thread. Read them right after the failing call, before an `await`, because the continuation can run on another thread.
* Callbacks run on threads of monero-c. An exception or a Swift error that leaves a callback ends the process.
* Don't use one handle from two threads at once, and keep one native listener per wallet. See [Thread Safety](../../docs/thread-safety.md) and the headers.
* The library sets `SSL_CERT_FILE` and `SSL_CERT_DIR` in your process when it is loaded, to the CA certificates of the system, if neither is set and OpenSSL doesn't find them by itself.

## Build

CI makes the zip from the iOS builds, and the release workflow adds it to the draft release. On a Mac, with the builds staged as the workflow does:

```sh
packaging/apple/build-xcframework.sh <version> packaging/apple/packages <iOS arm64 folder> <iOS simulator arm64 folder> <iOS simulator x86_64 folder>
packaging/apple/check-xcframework.sh packaging/apple/packages/MoneroC-<version>.xcframework.zip
```

The version is the one of [`Version.props`](../dotnet-core/Version.props). The licenses must be in `packaging/common/licenses/`: the CI takes them from the Linux build.

## Licenses

monero-c is MIT licensed. The XCFramework includes the licenses of the native code it contains, listed in `THIRD-PARTY-NOTICES.md`.
