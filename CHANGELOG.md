# Changelog

## Unreleased

### Fixed

* A wallet at a path with characters other than ASCII, such as the folder of a user with an accented name, works on Windows. It was written, but
  not found: it could not be opened, `monero_wallet_exists()` returned false, and **creating a wallet at the same path again wrote over its keys**.
  The releases up to 0.4.0-alpha.1 have the old behavior: with them, keep wallets at ASCII paths.
* The Windows library no longer reads the configuration of OpenSSL from `..\etc\ssl` of the folder of `libmonero_c.dll`. For a program in a folder right
  under `C:\` that is `C:\etc\ssl`, which any user of the computer can create, and a configuration there makes the program load a DLL. It reads
  `C:\Program Files\Common Files\SSL`, which only an administrator writes. The release 0.4.0-alpha.1 has the old behavior.
* The files of a full wallet are never readable for the group and the others, not even for the time between their creation and the `chmod` that came
  after it. The calls that write them (creation, `monero_wallet_save()`, `monero_wallet_close()` with save, `monero_wallet_change_password()` and
  `monero_wallet_move_to()`) run with a umask of 077, and put back the one that was there when the last of them returns. The umask belongs to the process,
  so a file that another thread of the program makes meanwhile gets the same permissions. The `chmod` stays, for the files that were already there.
* `monero_utils_json_to_binary()` and `monero_utils_binary_to_json()` fail for an input that is not valid, as their documentation says. They returned
  `MONERO_OK` with an empty result.
* A listener of the wallet of a server gets the confirmation of a transaction that confirmed and unlocked between two polls.
* Sorting the outputs of a wallet no longer fails for two outputs of before RingCT with the same index, which are indices of their own for each amount.
* Adding and removing the same daemon listener from two threads no longer leaves it registered but untracked. `monero_daemon_remove_listener()` could unregister it, an add from another thread could register it again meanwhile, and `monero_daemon_listener_free()` then didn't unregister it, so the daemon called back into freed memory. An add during a removal now registers the listener again, and the removal returns after the callbacks in progress have finished.
* The same for a wallet listener: adding and removing it from two threads, with `monero_wallet_add_listener()`, `monero_wallet_remove_listener()` and `monero_wallet_remove_listeners()`, could leave it in the wallet and untracked, so that `monero_wallet_listener_free()` didn't unregister it and a sync called into freed memory, and a second wallet accepted it. The handle now says what the wallet has. An add during a removal registers the listener again, and the removal keeps the events of a listener that was added again.
* The documentation of the packages said that the Linux libraries need libstdc++ 3.4.29 (GCC 11). Since 0.4.0-alpha.1, which builds with
  `_GLIBCXX_ASSERTIONS`, they need 3.4.30 (GCC 12), so Red Hat Enterprise Linux 9 and the systems built from it, with GCC 11, can't load them. The `.deb`
  said `libstdc++6 (>= 12)` already.
* The Prefab package of the Android archive could not be used: Gradle stopped the native build of every app that linked it, with "Library is a shared library
  with a statically linked STL and cannot be used with any library using the STL", so `find_package(monero_c)` failed. Its metadata says `"stl": "none"`
  now, as the documentation of Prefab asks for a library whose C++ library is not part of its interface. The archive was not checked in an app before, and
  the one of 0.4.0-alpha.1 has the old metadata. An app that only loads the libraries with `System.loadLibrary("monero_c")` is not affected.

### Changed

* **Breaking:** there is no library for macOS on Intel. Homebrew no longer makes bottles for Intel, so the Intel runner built formulae from source and its jobs
  were slow and failed. The archive `mac-x86_64`, the Dart target, the NuGet runtime `osx-x64` and the JAR folder `darwin-x86-64` are gone, and the XCFramework
  has no macOS slice (see below). The iOS simulator slice still has x86_64 and arm64, built on an Apple silicon runner. Build the library
  from source for an Intel Mac, as the README says.
* **Breaking:** the library is `libmonero-c`, with a hyphen, as the Debian and RPM packages already were: `libmonero-c.so` (soname `libmonero-c.so.0.4`),
  `libmonero-c.dylib`, `libmonero-c.dll`, `libmonero-c.a` and `libmonero-c.framework`. The CMake targets (`monero_c`, `monero_c::monero_c`), `find_package(monero_c)`,
  `monero_c.pc`, the header folder `monero_c/` and the Prefab module keep their names. A program links it with `-lmonero-c`, and `pkg-config --libs monero_c`
  says so. The name to load follows the file: `DllImport("monero-c")` in .NET, `System.loadLibrary("monero-c")` on Android and `Native.load("monero-c", ...)` with
  JNA. The Windows DLL of the NuGet package and of the JAR is `monero-c.dll`. The entries of this changelog about the older releases keep the old name.
* The macOS library links no libusb. It used none of it, since monero-project is built without Trezor there, but it loaded `libusb-1.0.0.dylib` from its
  own folder (`@loader_path`). Flutter makes a framework of each dylib of a code asset, so that file was not where the library looked. The macOS archives, the JAR and the NuGet package have `libmonero_c.dylib` only, and the
  macOS and Android archives have no libusb source archive. Linux still links libusb and ships it next to the library.
* **Breaking:** the XCFramework has slices for iOS only: a static `libmonero_c.a` for the device (arm64) and one for the simulator (arm64 and x86_64). It has no
  macOS slice any more, because `xcodebuild` does not make an XCFramework of a dynamic library and static ones. A Mac program uses the `mac-arm64` archive or the
  NuGet package. The iOS libraries have monero-cpp, monero-project and the dependencies inside, and are built without Trezor and Ledger. `monero_native` does not support iOS yet.
* The NuGet package has the libraries of Android and iOS: `android-arm64` and `android-x64` (the `.so` of the Android archive), and `ios-arm64`, `iossimulator-arm64`
  and `iossimulator-x64`, static archives that the package gives to .NET for iOS with a `NativeReference` (`build/Monero.Native.targets`). None of them has run in
  an app yet, and the iOS ones need `DllImport("monero_c")` to be resolved to the program itself: see the README of the package.
* The NuGet package has the libraries for musl, the C library of Alpine Linux (`linux-musl-x64` and `linux-musl-arm64`, built on Alpine 3.22 by
  `packaging/musl/build.sh`), and for 32-bit ARM with hardware floating point (`linux-arm`: ARMv7-A, Debian armhf and Raspberry Pi OS 32-bit on a Pi 2 or newer, cross-compiled
  by `packaging/armhf/build.sh`). Each has libusb next to it, as the glibc ones. The musl libraries are tested with the C unit tests and the managed tests on Alpine, the
  ARM32 one with the C unit tests in qemu-user, as no runner of GitHub runs 32-bit ARM code. They are not in the archives of the release, the Dart package or the JAR yet.
* The release has the `.rpm` packages for Fedora and AlmaLinux 10, next to the `.deb` ones. A prerelease has a `-` in the file name where the package has
  a `~`, because GitHub changes that character. They need libstdc++ 3.4.30, so they don't install on Red Hat Enterprise Linux 9.
* The library of Linux has a version in its soname: `libmonero_c.so.0.4` for the ABI 0.4, which is the major version once there is one and `0.<minor>`
  before, as `find_package()` matches it. `cmake --install` puts the real file `libmonero_c.so.0.4.0` and the symlinks in the prefix. A program that
  links the library asks for the soname. `-DMONERO_C_VERSIONED_SONAME=OFF` leaves it out. The archives of the release, the NuGet package, the Dart package and the
  JAR have the library as `libmonero_c.so`, which they load by its name or by its path, and the Android library has no version in its name.
* The `.deb` and the `.rpm` are two packages each: the runtime package, `libmonero-c0.4` for Debian, named after the soname, and `monero-c` for Fedora, has the
  library and the licenses, and the development package, `libmonero-c-dev` and `monero-c-devel`, has the headers, `libmonero_c.so`, the CMake files
  and `monero_c.pc`, and needs the runtime package of the same version. The CI installs the `.deb` packages on Debian 12 and Ubuntu 22.04 and 24.04, as it
  does with the `.rpm` ones on Fedora and AlmaLinux. The file names of the release changed: `libmonero-c0.4_<version>_amd64.deb`, `libmonero-c-dev_<version>_amd64.deb`
  and the same for `arm64`, `monero-c-<version>-1.x86_64.rpm` and `monero-c-devel-<version>-1.x86_64.rpm`, and the same for `aarch64`.
* `monero_wallet_open()` takes the permission of the group and the others away from the wallet file and its `.keys` file when they have it and belong to
  the user that opens the wallet, so a wallet that was made with a looser umask, or by another program, is for its owner after the first open. A mode
  0644 becomes 0600, and the owner bits stay as they are. The open doesn't fail if the mode can't be changed, and a wallet that doesn't open is left as it was.
* The release also has `monero-c-<version>.tar.gz`, the source with its submodules, which is what builds from source: the "Source code" archives that
  GitHub adds to a release have none of them.
* Full wallets have account tags: `monero_wallet_tag_accounts()`, `monero_wallet_untag_accounts()`, `monero_wallet_get_account_tags()` and
  `monero_wallet_set_account_tag_label()` work on them, and so does `monero_wallet_get_subaddress()`. `monero_wallet_get_accounts()` of a full wallet
  filters by `tag`, which it ignored, and fails for a tag that no account has.
* A query of transactions with `minHeight` also has the unconfirmed ones. `maxHeight` leaves them out, as before.
* The libraries are built with OpenSSL 3.5.10 on Linux and Android, and with unbound 1.26.2 on Linux, Android and macOS, for the security fixes that
  came after OpenSSL 3.5.7 and unbound 1.22.0.
* expat 2.11.0 on Linux and Android, and libsodium 1.0.22 on Android.
* The macOS and Windows libraries are built with OpenSSL 3.5.10 too, instead of the one of Homebrew and of MSYS2, which on Intel Macs and on Windows was
  on 3.6, a branch that is no longer supported. The macOS libraries look for the certificates in `/etc/ssl` and not in the directory of Homebrew.
  `SSL_CERT_FILE` and `SSL_CERT_DIR` choose others, as before.
* `libmonero_c.dll` exports the functions of the C ABI and nothing else. It also had 1,099 symbols of Boost.Serialization.

### Added

The functions that monero-python and monero-java have in the interface of their wallet and that the ABI did not, found by comparing the headers with
monero-cpp, monero-java, monero-python and monero-ts. A program that is built with these headers needs a library that has them.

* `monero_wallet_get_new_key_images_from_last_import()`, the key images of the outputs that the wallet imported last, as a JSON array. They are the
  ones that `monero_wallet_export_key_images()` exports with `all` false, which is what monero-java asks the server for.
* `monero_wallet_get_tx()`, one transaction of the wallet by its hash, in its block as `monero_wallet_get_txs()` returns it, and NULL for a hash that the
  wallet doesn't have.
* `monero_wallet_describe_unsigned_tx_set()` and `monero_wallet_describe_multisig_tx_set()`, which describe a transaction set that has only its hex, with
  no JSON to build.
* `monero_wallet_set_account_label()`, the label of an account, which is the label of its primary address.

## 0.4.0-alpha.1 (2026-11-11)

The fourth alpha of the C ABI, version 0.4.0. No function, struct or enum changed, so a program built with the headers of 0.3.x runs as it is, but
the JSON of ten calls has the shape that the bridge of monero-java gives, and a program that reads it has to change. `monero_utils_get_abi_version()`
returns 0.4.0, and a binding should ask for 0.4.x.

### Breaking changes

* **Lists in objects.** `monero_wallet_get_accounts()`, `monero_wallet_get_subaddresses()` and `monero_wallet_get_address_book_entries()` return
  `{"accounts":[...]}`, `{"subaddresses":[...]}` and `{"entries":[...]}`, and no longer a plain array. The other lists (the key images, the notes, the
  hashes, the seed languages) are arrays as they were.
* **Tx sets.** `monero_wallet_create_tx()`, `monero_wallet_create_txs()`, `monero_wallet_sweep_output()`, `monero_wallet_sweep_dust()`,
  `monero_wallet_sign_txs()` and `monero_wallet_describe_tx_set()` return their tx set, the object with `txs` and the hex, and no longer
  `{"txSets":[{...}]}`. `monero_wallet_sweep_unlocked()` still returns `{"txSets":[...]}`, because it can make more than one set.
  `monero_wallet_sweep_dust()` returns `{}` when there is no dust, where it returned `{"txSets":[]}`. What they return still goes as it is into
  `monero_wallet_relay_tx_json()`, `monero_wallet_relay_txs_json()` and `monero_wallet_describe_tx_set()`, which take both forms.
* **Outputs of the daemon.** `monero_daemon_get_outputs()` returns `{"blocks":[...]}`, with each output in the `outputs` of its tx and each tx in the
  block of its height, and no longer an array of outputs. A tx has its `hash` and its `isLocked` flag, and a block its `height`. The blocks come in
  the order that they first appear in the outputs, so match the outputs by `amount` and `index`.

### Added

* `monero_wallet_get_txs()`, `monero_wallet_get_transfers()` and `monero_wallet_get_outputs()` take the query as monero-java sends it, rooted at a
  block, such as `{"txs":[{"isConfirmed":true,"transferQuery":{"isIncoming":true}}]}`, as well as the flat forms. A JSON with `txs` was read as a
  flat query, and it matched everything.

### Fixed

* `monero_daemon_get_outputs()` releases the models of its result once it has serialized them, as the other calls of the daemon do. They were left
  in cycles of shared pointers.

### Security and release artifacts

* On POSIX systems, full-wallet files and their `.keys` files are restricted to owner read/write (`0600`) after creation, save, password change and
  move. Calls report an error if the permissions cannot be set; opening an existing wallet alone does not change its permissions.
* `monero_wallet_create()` wipes monero-c's temporary configuration JSON, parsed values and config copies after use. It does not overwrite the
  caller's input buffer or erase secrets retained by the wallet.
* Linux and Android builds enable compiler hardening flags where supported. CI checks Linux artifacts for stack canaries, FORTIFY, full RELRO and
  a non-executable stack. Linux ELF libraries export only `monero_*` symbols; Linux and macOS release libraries are stripped.
* Release assets carry GitHub build provenance attestations; see [SECURITY.md](./SECURITY.md) for verification.

## 0.3.0-alpha.1 (2026-11-10)

The third alpha of the C ABI, version 0.3.0. It adds the functions that monero-cpp had and the ABI did not, and it changes the signature of five
functions: a program built with the headers of 0.2.x has to be rebuilt. `monero_utils_get_abi_version()` returns 0.3.0, and a binding should ask
for 0.3.x. The JSON is the one of 0.2.x.

### Breaking changes

* **`monero_daemon_connect()`** takes `zmq_uri` after `proxy_uri`, the ZMQ endpoint of the daemon (NULL for none).
* **Accounts of any wallet.** `monero_wallet_get_accounts()` takes `tag` (NULL for all the accounts) and `skip_balances`, and
  `monero_wallet_get_account()` and `monero_wallet_get_subaddresses()` take `skip_balances`. The wallet of a server (`monero_wallet_rpc_*`) and a
  full wallet use the same functions, so `monero_wallet_rpc_get_accounts()`, `monero_wallet_rpc_get_account()` and
  `monero_wallet_rpc_get_subaddresses()` are removed.

### Added

* `monero_last_error_rpc_code()`, the JSON-RPC code of the last failure of the thread when it is a `MONERO_ERROR_RPC` (the HTTP status if the server did not answer with a JSON-RPC error, -1 if there is no code), and 0 for any other.
* `monero_wallet_get_keys_file_buffer()`, `monero_wallet_get_cache_file_buffer()` and `monero_wallet_open_data()`, to export a full wallet as the
  bytes of its keys file and its cache file, and to open it from them with no file.
* `monero_utils_get_default_ringdb_path()`, the default directory of the ring database for a network.
* `monero_wallet_get_listeners()`, the listeners that are registered in a wallet.
* `monero_daemon_is_connected()`, which asks the daemon whether it answers.

### Changed

* monero-cpp is updated to its master. A wallet of a regtest chain of 1000 blocks or more no longer skips the hashes below the checkpoint of
  mainnet when it syncs from a start height: wallet2 asks the daemon whether the checkpoint is on the chain before it uses it, so
  `monero_wallet_sync()` from a start height fetches the blocks from that height on any chain.
* `monero_wallet_get_multisig_info()` of a wallet that is not multisig gives `isReady` false and a threshold and a number of participants of 0, and no
  longer the bytes that were on the stack.
* The docs of `monero_wallet_get_daemon_height()`, `monero_wallet_get_daemon_max_peer_height()` and `monero_wallet_is_daemon_synced()` say that wallet2 keeps
  the heights of the daemon for 30 seconds, so they can be 30 seconds late.
* The docs of `monero_last_error_code()` and `MONERO_ERROR_IO` say what the code does: a daemon that doesn't answer, a file that doesn't exist, a
  mnemonic that isn't valid and a closed wallet are `MONERO_ERROR_GENERIC`, because monero-cpp throws its plain exception for them, and
  `MONERO_ERROR_IO` is for the error of the system on a file or a socket. The header said that a network failure was `MONERO_ERROR_IO`.

### Fixed

* `monero_wallet_remove_listeners()` and the calls that wait for the callbacks of a wallet (`monero_wallet_sync()`, `monero_wallet_close()`) no longer
  read a wallet listener that another thread frees meanwhile with `monero_wallet_listener_free()`. They found the listeners by the address that
  monero-cpp gave and read them after the free. A listener handle now holds its state with a shared pointer, and the calls keep it alive while they use it.

## 0.2.2-alpha.1 (2026-11-09)

Fixes of the wallet that monero-kotlin found with its tests, and the corrected docs of the ABI. The library, the headers and the C ABI are those of
0.2.1-alpha.1, and `monero_utils_get_abi_version()` returns 0.2.2: the patch version follows the release, and no function, struct or enum changed. A
binding that asks for 0.2.x keeps working.

### Fixed

* `monero_wallet_scan_txs()` and `monero_wallet_rescan_blockchain()` return after the callbacks they caused have returned, as `monero_wallet_sync()`
  and `monero_wallet_close()` do. A rescan notifies the outputs that the wallet finds again, and no block or progress.
* The JSON that a wallet listener gets for an output keeps the `extra` and the `isMinerTx` of its transaction, which monero-cpp has for an output
  that the wallet receives or spends. The transaction of an output that unlocks still has neither its version nor its extra.
* `monero_wallet_start_mining()` gives the defaults of its docs to the wallet of a server too: one thread for NULL or 0, no mining in the
  background and none on battery. monero-wallet-rpc refused to start without a thread.

### Changed

* The docs of the C ABI: the docstrings that did not match the code are fixed, they open with an imperative verb, and they say what the functions
  do with NULL and with the outputs of a failed call. The enums and the version macros are documented, and `monero_wallet_rescan_blockchain()`
  says that it keeps the tx keys and the tx notes, and loses the destinations of the transactions that the wallet sent.

## 0.2.1-alpha.1 (2026-11-01)

The first release with the packages for Android, the JVM, Dart, CMake and Linux, and Apple, besides the NuGet package. The library, the headers and
the C ABI are those of 0.2.0-alpha.1, and `monero_utils_get_abi_version()` returns 0.2.1: the patch version follows the release, and no function, struct
or enum changed. A binding that asks for 0.2.x keeps working.

### Added

* `monero-native-android`, an Android archive (AAR) with `libmonero_c.so` for `arm64-v8a` and `x86_64`, the headers as a Prefab package and the
  licenses, built by `packaging/android`. The release has it with its POM, and the archives `monero-c-<version>-android-arm64` and
  `-android-x86_64` with the library, the headers and the licenses. See [packaging/android](packaging/android/README.md).
* `monero-native-jvm`, a JAR with `libmonero_c` and libusb for Linux (x86-64, ARM64), macOS (Intel, Apple silicon) and Windows, in folders named as
  the resource prefix of JNA, and the licenses. It has no classes. The release has it with its POM, and the CI loads the library from it
  and reads the ABI version. See [packaging/jvm](packaging/jvm/README.md).
* `monero_native`, a Dart package with a build hook that bundles `libmonero_c` for Linux, macOS, Windows and Android. The hook downloads the archive
  of the release of its version and checks its SHA-256 against the `checksums.txt` of the package. The release has the package as
  `monero_native-<version>.tar.gz`, ready for `dart pub publish`. See [packaging/dart](packaging/dart/README.md).
* Install rules for CMake: `cmake --install` puts the shared library, the headers, `find_package(monero_c)` (the target `monero_c::monero_c`) and
  `monero_c.pc` in a prefix, and CPack makes a `.deb` or an `.rpm`. The release has the `.deb` for x86-64 and ARM64. `MONERO_C_INSTALL=OFF`
  leaves the rules out. See [packaging/cmake](packaging/cmake/README.md).
* `MoneroC.xcframework`, the macOS libraries as one universal XCFramework with the headers, a module map for `import MoneroC` and libusb next to
  the library, zipped for a Swift `binaryTarget`. The CI builds a C and a Swift program against it. There is no iOS slice. See
  [packaging/apple](packaging/apple/README.md).

## 0.2.0-alpha.1 (2026-10-31)

The second alpha of the C ABI, version 0.2.0, and of `Monero.Native`. It changes the ABI: a program built with the headers of 0.1.0 has to be
rebuilt, and the callbacks of a wallet are delivered in another way. `monero_utils_get_abi_version()` tells which version a library has, and a
binding should ask for 0.2.x. The JSON is the one of 0.1.0-alpha.1.

### Breaking changes

* **`struct_size`.** `monero_wallet_listener_callbacks` and `monero_daemon_listener_callbacks` start with `uint32_t struct_size`, which the
  program sets to the `sizeof` of its struct. `monero_wallet_listener_create()` and `monero_daemon_listener_create()` copy only that many
  bytes, and fail with `MONERO_ERROR_INVALID_ARGUMENT` if it is 0 or doesn't reach `user_data`. A later version can add callbacks at the end
  of the struct and a program built with these headers keeps working: a callback that its struct doesn't have is NULL.
* **Callbacks of a wallet.** The notifications of a wallet go into a queue of the listener, and a thread of the listener calls the callbacks one
  at a time and in order, with no lock of the wallet held. A callback can call the wallet: `monero_wallet_get_balance()` and the other calls
  that need what a sync holds wait until the sync is done, and the sync doesn't wait for the callback. Until now such a call never returned.
  `monero_wallet_sync()` and `monero_wallet_close()` return after the callbacks they caused, no callback of a listener starts after
  `monero_wallet_remove_listener()` returns, and a callback can remove or free its own listener. A sync progress and a balance that wait are
  replaced by the newer one, more than 100000 waiting new blocks drop the oldest, and an output is never dropped. The listeners of the daemon
  are as they were.

### Added

* `monero_last_error_code()` returns the kind of the last failure of the thread: none, generic, invalid argument, out of memory, RPC or I/O. It
  comes from the type of the exception. The checks of monero-c and the `validate_` functions are invalid arguments, with the same messages.
  What monero-cpp throws as a plain error, a network failure included, is generic.
* `monero_utils_free_secret()` overwrites a string and frees it. Use it for the seed, the private keys and the tx key. Those getters wipe
  the copy that monero-cpp returned, and the passwords, seeds and keys that monero-c copies from its arguments are wiped when the call ends.
* `monero_wallet_wait_for_next_block_timeout()` and `monero_daemon_wait_for_next_block_header_timeout()` wait for a block for at most a number
  of milliseconds, from 1 to 2147483647. A timeout is a success with `out_timed_out` set, so a task that can be cancelled waits again.
* `MONERO_C_STATIC`, to define before the headers when a program links `libmonero_c.a` on Windows, where they declare the functions as
  imported from a DLL otherwise. The target `monero_c-static` of CMake defines it. `monero_c_static_unit_tests` links the archive.

The functions go from 291 to 295.

### Changed

* monero-cpp is updated: monero-project v0.18.5.4, and the notes of the txs are written with the cache of the wallet.
* The macOS libraries are built with `openssl@3` and with unbound 1.22.0 built from source, as on Linux, because the unbound of Homebrew is
  built with OpenSSL 4, which Boost 1.85 does not build with.
* `native/Monero.Native.csproj` doesn't build the library while an IDE loads the project. Rider and Visual Studio run a design-time build to
  sync a solution, and that build started the native build, which takes hours. A Build Solution still builds it.

### Known limits

* **Threads.** Don't use one wallet handle from two threads at once. Adding, removing and freeing the same listener from two threads can race,
  so a binding keeps one native listener per wallet. See [Thread Safety](docs/thread-safety.md).
* **Cancelling.** `monero_wallet_wait_for_next_block()` and `monero_daemon_wait_for_next_block_header()` can't be stopped, so use the
  functions with a timeout.
* **Errors.** A network failure and most of the validation errors of monero-cpp are `MONERO_ERROR_GENERIC`, since monero-cpp throws one
  type for them. There is no code for "not supported".
* **Secrets.** The JSON text and the parse tree of `monero_wallet_create()`, and the copies that monero-cpp and wallet2 keep, are not wiped.
* **Nodes.** A node that answers with JSON nested thousands of levels deep can crash the client, because monero-cpp parses the answers with a
  recursive parser. Connect to nodes that you trust.
* **Memory.** `monero_wallet_open()` with a wrong password leaks about 200 KB, a query of txs that filters some out leaks about 190 KB
  for 100 txs, and `monero_wallet_get_outputs()` with an `inputQuery` in its `txQuery` leaks about 1.5 KB. All three are in monero-cpp.
* **Transactions.** The ring size of the config is ignored, and the ring is always 16. The multisig test goes as far as the exchange of keys,
  and doesn't sign a multisig tx.
* **Wallets.** A wallet that `monero_wallet_create()` connected to a daemon doesn't see, for tens of seconds, the blocks that the daemon
  gets after that. `monero_wallet_get_multisig_info()` returns whatever the memory had in the threshold and the number of participants of a
  wallet that is not multisig.
* **Platforms.** Linux needs glibc 2.34 or newer. There is no musl, iOS or Linux ARM32, and the Android build is not in the package. On
  Windows, the DLL exports about 1,100 symbols of Boost besides the C ABI, the paths of wallets with characters that are not ASCII are
  not tested, and the build uses the MSYS2 libraries at the version that the repository has the day it builds.

The open items are in [`TODO.md`](TODO.md).

## 0.1.0-alpha.1 (2026-10-16)

The first alpha of the C ABI, version 0.1.0, and of `Monero.Native`, the NuGet package that carries the library for .NET. It is a
prerelease: the C API and the JSON can still change between versions, and `monero_utils_get_abi_version()` tells which one a program has.

### What it has

* 291 functions for the daemon, the full wallet, the wallet that only has the keys, the wallet RPC client, the RPC connections, multisig,
  and the utilities. The headers and the [API documentation](https://libmonero.github.io/monero-c/) describe each one.
* Results with their context, as the bridge of monero-java has them: the txs, the transfers and the outputs come in `{"blocks":[...]}`,
  the calls that make txs return `{"txSets":[...]}`, and the listeners get the output in its tx and its block. See [Results with context](docs/results.md).
* `Monero.Native 0.1.0-alpha.1` for `linux-x64`, `linux-arm64`, `win-x64`, `osx-x64` and `osx-arm64`, with the third-party notices. The
  platforms and what each needs are in [the README of the package](packaging/dotnet-core/README.md).
* Unit tests on every platform, integration tests on a regtest node and a `monero-wallet-rpc` server on Linux x64, the C# tests on
  Ubuntu 22.04 and 24.04, Debian 12 (x86_64 and arm64), Windows and macOS (arm64 and x86_64), and the sanitizers on Linux. Some of the
  unit tests only look for crashes and leaks: every function is called with a NULL in each pointer, with the largest numbers and with long
  texts, the functions that read JSON, hex or binary get mutations of valid inputs, and the functions run from several threads.

### Known limits

* **Threads.** Don't use one wallet handle from two threads at once. Adding, removing and freeing the same listener from two threads can race,
  so a binding keeps one native listener per wallet. A wallet callback runs under the lock of the wallet, so `monero_wallet_get_balance()`,
  `monero_wallet_get_unlocked_balance()`, `monero_wallet_get_txs()`, `monero_wallet_get_outputs()` and `monero_wallet_get_accounts()` called
  from it never return. See [Thread Safety](docs/thread-safety.md).
* **Cancelling.** `monero_wallet_wait_for_next_block()` can't be stopped until a block comes.
* **Errors.** A failure is `MONERO_ERROR` and a message, with no code, and the callback structs have no size field. Both will change the ABI before 1.0.
* **Secrets.** The seed and the keys that the library copies are not wiped from its memory when they are released.
* **Nodes.** A node that answers with JSON nested thousands of levels deep can crash the client, because monero-cpp parses the answers with a
  recursive parser. Connect to nodes that you trust.
* **Memory.** `monero_wallet_open()` with a wrong password leaks about 200 KB, a query of txs that filters some out leaks about 190 KB
  for 100 txs, and `monero_wallet_get_outputs()` with an `inputQuery` in its `txQuery` leaks about 1.5 KB. All three are in monero-cpp.
* **Transactions.** The ring size of the config is ignored, and the ring is always 16. The multisig test goes as far as the exchange of keys,
  and doesn't sign a multisig tx.
* **Wallets.** A wallet that `monero_wallet_create()` connected to a daemon doesn't see, for tens of seconds, the blocks that the daemon
  gets after that. `monero_wallet_get_multisig_info()` returns whatever the memory had in the threshold and the number of participants of a
  wallet that is not multisig.
* **Platforms.** Linux needs glibc 2.34 or newer. There is no musl, Android, iOS or Linux ARM32. On Windows, the paths of wallets with
  characters that are not ASCII are not tested, and the Windows build uses the MSYS2 libraries at the version that the repository has the
  day it builds.

The open items are in [`TODO.md`](TODO.md).
