# Installation

Each release has the libraries of monero-c, and the packages that hold them for a language or a system:

| Package | For | How to use it |
| --- | --- | --- |
| `Monero.Native` (NuGet) | .NET | [.NET bindings](https://github.com/libmonero/monero-c/blob/main/docs/dotnet.md) |
| `monero-native-jvm` | JVM | [JVM package](https://github.com/libmonero/monero-c/blob/main/packaging/jvm/README.md) |
| `monero-native-android` | Android | [Android package](https://github.com/libmonero/monero-c/blob/main/packaging/android/README.md) |
| `monero_native` | Dart | [Dart package](https://github.com/libmonero/monero-c/blob/main/packaging/dart/README.md) |
| `MoneroC.xcframework` | Swift and C on macOS | [Apple package](https://github.com/libmonero/monero-c/blob/main/packaging/apple/README.md) |
| CMake, pkg-config and `.deb` | C and C++ | [CMake and Linux packages](https://github.com/libmonero/monero-c/blob/main/packaging/cmake/README.md) |

The releases are on [GitHub](https://github.com/libmonero/monero-c/releases), and each package is one of their files. None is on a public registry such as nuget.org or Maven Central for now. `Monero.Native` is also on the GitHub Packages of the organization, which asks for a login: [.NET bindings](https://github.com/libmonero/monero-c/blob/main/docs/dotnet.md#install-from-github-packages) says how to add it from there. There is no `.rpm` among the files, and CPack makes one from a build.

[SECURITY.md](https://github.com/libmonero/monero-c/blob/main/SECURITY.md) says how to verify a download. To build the library yourself, see [Build from Source](build.md).
