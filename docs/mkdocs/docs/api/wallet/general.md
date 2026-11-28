# Wallet: creation and sync

Creating a wallet, syncing it and its daemon.

## Creation

::: monero_wallet_create
    note: The examples create a random wallet, restore one from its seed, and restore a view-only one from its keys. They are on regtest (`networkType` 3).
    config_json: [Wallet config](data-model/wallet-inputs.md#wallet-config)

## Sync and daemon

::: monero_wallet_sync
    out_json: [Sync result](data-model/wallet-results.md#sync-result)

::: monero_wallet_get_daemon_connection
    out_json: [RPC connection](data-model/connection.md#rpc-connection)

::: monero_wallet_get_version
    out_json: [Version](data-model/connection.md#version)

::: monero_wallet_get_seed_languages
    out_json: array of strings
