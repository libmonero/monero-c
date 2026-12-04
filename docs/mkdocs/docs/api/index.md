# API Reference

The functions of monero-c that take or return JSON, by object. Each one has its signature and its documentation from the header, the [data model](../data-model/index.md) of each JSON, and an indented example of it. The other functions, which take and return C values, are in the [C API reference](https://libmonero.github.io/monero-c/doxygen/).

| Page | Functions |
| --- | --- |
| [Connection](connection.md) | the RPC connection and raw requests |
| [Daemon: node](daemon/node.md) | version, state, sync, updates |
| [Daemon: network](daemon/network.md) | peers and bans |
| [Daemon: blocks](daemon/blocks.md) | headers, blocks, alternative chains |
| [Daemon: transactions](daemon/transactions.md) | txs, pool, fees, outputs |
| [Daemon: mining](daemon/mining.md) | mining, block templates, merged mining |
| [Wallet: creation and sync](wallet/general.md) | wallet configs, sync, daemon connection |
| [Wallet: accounts and addresses](wallet/accounts.md) | accounts, subaddresses, address book |
| [Wallet: transactions and outputs](wallet/transactions.md) | queries and listeners |
| [Wallet: sending](wallet/sending.md) | create, sweep, relay, sign offline |
| [Wallet: keys and proofs](wallet/proofs.md) | key images, proofs, signatures |
| [Wallet: multisig](wallet/multisig.md) | key exchange and signing |
| [Wallet: RPC server](wallet/rpc.md) | wallets on monero-wallet-rpc |
| [Utilities](utils.md) | addresses, payment URIs, binary data |

## Reading the examples

- The examples were captured from private regtest nodes. Long hex strings and addresses are cut and end with `...`, and long lists show their first elements, so an example is not a value to send as it is.
- Passwords, seeds and paths are placeholders.
- A field with no value is left out, so a result can have more or fewer fields than its example. The [data model](../data-model/index.md#conventions) has the rules.

## Errors and memory

A call that can fail returns `MONERO_OK` or `MONERO_ERROR`, and `monero_last_error()` gives the message. After a failure, the outputs of JSON are `NULL`. A string that a function returns is freed with `monero_utils_free()`, see [Memory Ownership](../guides/memory-ownership.md).

```c
char* json = NULL;
if (monero_daemon_get_info(daemon, &json) == MONERO_OK) {
  puts(json);
  monero_utils_free(json);
} else {
  fprintf(stderr, "%s\n", monero_last_error());
}
```

The JSON that a function returns is on one line, with no indentation.
