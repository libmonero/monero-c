# Wallet: light

The wallet that syncs from a light wallet server, which holds the chain for it. The config and the connection are the ones of the wallet, and the server is the one of the connection.

## Creation

::: monero_wallet_light_create
    note: The examples create a random wallet, restore one from its seed, and restore a view-only one from its keys. They are on regtest (`networkType` 3).
    examples-of: monero_wallet_create
    config_json: [Wallet config](data-model/wallet-inputs.md#wallet-config)

::: monero_wallet_light_open
    note: Opens a wallet that exists on disk. The examples are the ones of the creation, on an existing file.
    examples-of: monero_wallet_create
    config_json: [Wallet config](data-model/wallet-inputs.md#wallet-config)

## On the server

::: monero_wallet_light_wallet_exists
    note: True when the server has the address of the wallet, which the creation and the opening register.
    examples-of: monero_wallet_create
    config_json: [Wallet config](data-model/wallet-inputs.md#wallet-config)
