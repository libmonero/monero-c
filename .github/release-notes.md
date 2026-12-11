## Which file to download

| For | File |
| --- | --- |
| The native library of a platform | `monero-c-<version>-<platform>.tar.gz` (`.zip` for Windows), with `<platform>` one of `linux-x86_64`, `linux-arm64`, `mac-arm64`, `windows`, `android-arm64`, `android-x86_64`: the library, libusb where it has one, the public headers and the licenses |
| .NET | `Monero.Native.<version>.nupkg`, also on GitHub Packages |
| Android | `monero-native-android-<version>.aar` |
| The JVM | `monero-native-jvm-<version>.jar` |
| Dart | `monero_native-<version>.tar.gz` |
| Swift | `MoneroC-<version>.xcframework.zip` |
| Debian and Ubuntu | `libmonero-c<soversion>_<version>_<arch>.deb` and `libmonero-c-dev_<version>_<arch>.deb` for `amd64` and `arm64`: the library, and what a program needs to be built with it. Install both to build, the first to run |
| Fedora and AlmaLinux 10 | `monero-c-<version>-1.<arch>.rpm` and `monero-c-devel-<version>-1.<arch>.rpm` for `x86_64` and `aarch64`: the library, and what a program needs to be built with it. Red Hat Enterprise Linux 9 and what is built from it have a libstdc++ that is too old |
| The source | `monero-c-<version>.tar.gz`, with its submodules (the "Source code" archives of GitHub have none of them) |

## Verify a download

```bash
sha256sum -c --ignore-missing SHA256SUMS.txt
gh attestation verify <file> --repo libmonero/monero-c
```

The first checks the file against the list published with the release, the second that it was built by the release workflow of this repository.
