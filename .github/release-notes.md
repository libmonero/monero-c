## Which file to download

| For | File |
| --- | --- |
| The native library of a platform | `monero-c-<version>-<platform>.tar.gz` (`.zip` for Windows), with `<platform>` one of `linux-x86_64`, `linux-arm64`, `mac-x86_64`, `mac-arm64`, `windows`, `android-arm64`, `android-x86_64`: the library, libusb where it has one, the public headers and the licenses |
| .NET | `Monero.Native.<version>.nupkg`, also on nuget.org and GitHub Packages |
| Android | `monero-native-android-<version>.aar` |
| The JVM | `monero-native-jvm-<version>.jar` |
| Dart | `monero_native-<version>.tar.gz` |
| Swift | `MoneroC-<version>.xcframework.zip` |
| Debian and Ubuntu | `monero-c_<version>_amd64.deb`, `monero-c_<version>_arm64.deb` |
| The source | `monero-c-<version>.tar.gz`, with its submodules (the "Source code" archives of GitHub have none of them) |

## Verify a download

```bash
sha256sum -c --ignore-missing SHA256SUMS.txt
gh attestation verify <file> --repo libmonero/monero-c
```

The first checks the file against the list published with the release, the second that it was built by the release workflow of this repository.
