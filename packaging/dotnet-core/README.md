# Monero.Native

The native runtime package of the [monero-c](https://github.com/libmonero/monero-c) .NET binding. It holds the monero-c C library for each supported platform, with a shared libusb on Linux and Windows, and no managed assembly. Load it with `DllImport("monero-c")`, and .NET picks the library of the current runtime identifier from `runtimes/<rid>/native/`. On iOS the library is static and the app links it.

This is an alpha version. The C API can still change between versions.

## Supported platforms

| Runtime identifier | Tested on | Needs |
| --- | --- | --- |
| `linux-x64` | Debian 12, Ubuntu 22.04 and 24.04 | glibc 2.34 and libstdc++ 3.4.30 (GCC 12) or newer |
| `linux-arm64` | Debian 12, Ubuntu 22.04 and 24.04 | glibc 2.34 and libstdc++ 3.4.30 (GCC 12) or newer |
| `linux-arm` | Not run on a device: the C unit tests run in qemu-user (Debian 12 armhf) | glibc 2.34 and libstdc++ 3.4.30 (GCC 12) or newer, on ARMv7-A with hardware floating point (Debian armhf, Raspberry Pi OS 32-bit on a Pi 2 or newer). libusb is a shared library next to the library |
| `linux-musl-x64`, `linux-musl-arm64` | Alpine 3.22 (the C unit tests and the managed tests) | musl 1.2 and the C++ library of GCC (`apk add libstdc++`). libusb is a shared library next to the library, as on glibc |
| `win-x64` | GitHub `windows-latest` | Windows 8 or newer, the DLL imports the `api-ms-win-core-synch-l1-2-0` API set |
| `osx-arm64` | macOS 15 | macOS 11.0 or newer |
| `android-arm64`, `android-x64` | Not run: the library is built and its exports are checked | Android 9 (API 28) or newer. No libusb |
| `ios-arm64`, `iossimulator-arm64`, `iossimulator-x64` | Not run: the library is built, and a program is linked with it | iOS 13.0 or newer. A static library, see below |

Not supported: Linux distributions with an older glibc (Ubuntu 20.04 and Debian 11 have 2.31), 32-bit x86, 32-bit ARM with musl or without hardware floating point (ARMv6, Raspberry Pi OS on a Pi 1 or Zero), and Windows ARM64.

### Android

The libraries are `runtimes/android-arm64/native/libmonero-c.so` and `runtimes/android-x64/native/libmonero-c.so`, the ones of the Android archive. .NET for Android puts the library of the runtime identifier of the app in its `lib/<abi>/` folder, and `DllImport("monero-c")` finds it as on Linux. The library has no libusb and no Trezor support.

### iOS

An app of iOS can't load a library from a file, so the libraries of iOS are static archives, `runtimes/<rid>/native/libmonero-c.a`, which have monero-cpp, monero-project and their dependencies inside. The package has a `build/Monero.Native.targets` that gives the archive of the runtime identifier of the build to .NET for iOS as a `NativeReference`, with `-lc++ -liconv`. Because the functions are in the app, `DllImport("monero-c")` has to be resolved to the program itself:

```csharp
NativeLibrary.SetDllImportResolver(typeof(Native).Assembly, (name, assembly, path) =>
    name == "monero-c" ? NativeLibrary.GetMainProgramHandle() : IntPtr.Zero);
```

An app that links its own OpenSSL, Boost or libsodium gets duplicate symbols, because the archive has its own. There is no CA file in the system of iOS, so a connection to an `https` daemon with `sslVerify` on needs the path of one in `SSL_CERT_FILE`. The `.targets` file and this resolver were not tried in an app: the build of the package only checks that the archives are in it.

## Notes for callers

* Strings are UTF-8. On Windows, `CharSet.Ansi` uses the system code page, so declare string parameters as `UnmanagedType.LPUTF8Str`.
* A C `bool` is one byte. Declare `bool` parameters and return values with `UnmanagedType.U1`, because the default `bool` of the marshaller is four bytes.
* A string or buffer that a function returns in an `out_*` parameter must be released with `monero_utils_free()`, not with `Marshal.FreeHGlobal()` or `Marshal.FreeCoTaskMem()`. Declare such a parameter as `IntPtr`: a `string` output of `DllImport` or `LibraryImport` is freed by the marshaller with `FreeCoTaskMem()`, which is not the allocator of the library on Windows.
* The seed, the private keys and the tx key that a wallet returns are released with `monero_utils_free_secret()`, which overwrites the string before it frees it. Read them into a managed string only if you have to, since the string stays in memory until the garbage collector reuses it.
* Call `monero_utils_get_abi_version()` after loading the library and compare the major and minor versions with the ones your code was written for. While the major version is 0, a different minor version can break callers. The patch version never changes the ABI.
* ABI 0.4.0 changes several JSON result shapes; see the [changelog](../../CHANGELOG.md) and update JSON parsers before upgrading from 0.3.x.
* `monero_last_error()` returns the error of the calling thread, and `monero_last_error_code()` the kind of it (`MONERO_ERROR_INVALID_ARGUMENT` is 2, `MONERO_ERROR_OUT_OF_MEMORY` 3, `MONERO_ERROR_RPC` 4, `MONERO_ERROR_IO` 5, and 1 for any other failure, a network error included), and `monero_last_error_rpc_code()` the code of an RPC error, which is the JSON-RPC code that the server sent or the HTTP status, and 0 for the other kinds. Read them right after the failing call, before any `await`, because the continuation can run on another thread. Treat a code that you don't know as 1.
* A struct of callbacks starts with `uint32_t StructSize`, which you set to the size of your struct (`Marshal.SizeOf<T>()`), and `UserData` follows it. Without it the listener is not created.
* A callback is a function pointer. Get it with `Marshal.GetFunctionPointerForDelegate()` from a delegate declared with `[UnmanagedFunctionPointer(CallingConvention.Cdecl)]`, and keep the delegate referenced until the listener is freed. Callbacks run on threads of monero-c, and an exception that leaves one ends the process. The `percent_done` of a sync goes from 0 to 1.
* A wallet callback runs on a thread of monero_c that the listener owns, with no lock of the wallet held, one callback at a time and in order. It can call the wallet: a call that needs what a running sync holds, such as `monero_wallet_get_balance()`, waits until the sync is done, and the sync does not wait for the callback. `monero_wallet_sync()`, `monero_wallet_scan_txs()`, `monero_wallet_rescan_blockchain()` and `monero_wallet_close()` return after the callbacks they caused have returned, and a callback that does not return holds them, and `monero_wallet_listener_free()` too. A sync progress or a balance that waits is replaced by the newer one, and an output is never dropped.
* Keep one native listener per wallet and fan out to the listeners of your own in C#. Add it to the wallet once, when the first of them arrives, don't remove it, and free it after `monero_wallet_close()` has returned, which waits for the callbacks in flight, and before `monero_wallet_free()`. Adding or removing a listener of yours is then a change of a list in C#, so the races of adding and removing a native listener from two threads don't reach you.
* The txs, transfers and outputs of a wallet, and the txs of the daemon, come in blocks, `{"blocks":[...]}`, with each tx in its block and each transfer and output in its tx. The txs that no block holds yet are in one block without a height. Calls that return one tx set return the set object itself, with its `unsignedTxHex` if the wallet is view-only; `monero_wallet_sweep_unlocked()` returns `{"txSets":[...]}` because it can create multiple sets. Parse block results as `blocks` and direct tx-set results as a set; only `sweep_unlocked()` has the `txSets` wrapper. The txs come in the order of the blocks, so sort the result of a query by hashes by the hashes that you asked for.
* The output of a wallet listener is in the same shape: the output in its tx, and the tx in its block, with the height, the hash, the unlock time, the extra, the miner flag and the locked flag, so the parser of the results reads it too. A received output is in the `outputs` of the tx, and a spent one in its `inputs`.
* A call can succeed with a NULL output when there is no result, for example a tx that the daemon doesn't have. The docs of the function say so, and the pointer has to be checked before the string is read. A block that the daemon doesn't have is an error, not a NULL.
* An optional parameter is a pointer, and NULL means none. For a `ref ulong` parameter, pass `ref Unsafe.NullRef<ulong>()`.
* To wait for a block from a task that can be cancelled, call `monero_wallet_wait_for_next_block_timeout()` or `monero_daemon_wait_for_next_block_header_timeout()` with a short timeout, such as a second, in a loop that checks the cancellation token. `monero_wallet_wait_for_next_block()` and `monero_daemon_wait_for_next_block_header()` keep a thread until a block comes. A timeout is a success with `out_timed_out` true, and the wallet has to be syncing in the background for a block to be seen.
* Don't use one handle from two threads at once. A finalizer can call `monero_wallet_free()` on a wallet that still syncs. To save a wallet, call `monero_wallet_close(wallet, true)` before freeing it. To cancel a long call, such as a sync, call `monero_wallet_request_shutdown()` from another thread, which is the only function that may run while a call of the wallet is in flight, wait for that call to return, and then close and free the wallet.
* A JSON argument can't nest deeper than 64 levels, a mnemonic can't be longer than 4096 bytes, and `monero_daemon_get_blocks_by_range()` takes at most 100000 blocks.
* On Linux, including musl, and macOS the library sets `SSL_CERT_FILE` and `SSL_CERT_DIR` in your process when it is loaded, to the CA certificates of the system, if neither is set and OpenSSL doesn't find them by itself. A connection to an `https` daemon with `sslVerify` on needs them.

## Licenses

monero-c is MIT licensed. The package includes the licenses of the native code it contains in `licenses/`, listed in `THIRD-PARTY-NOTICES.md`. On Linux (glibc and musl) and Windows, libusb is LGPL-2.1 and ships as a separate shared library next to `monero_c`, with its source archive in `licenses/source/`. The libraries of macOS, Android and iOS link no libusb.

See the [.NET build guide](https://github.com/libmonero/monero-c/blob/main/docs/dotnet.md) to build the package.
