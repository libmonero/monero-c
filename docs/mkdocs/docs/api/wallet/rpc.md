# Wallet: RPC server

The functions of a wallet on a monero-wallet-rpc server. It has the same handle as the other wallets, so the other functions work on it too.

## Wallet on a server

::: monero_wallet_rpc_create_wallet
    note: The examples create a random wallet and restore one from its seed.
    config_json: [Wallet config](data-model/wallet-inputs.md#wallet-config)

::: monero_wallet_rpc_get_balances
    out_json: [Balances of a subaddress](data-model/wallet-accounts.md#subaddress)

::: monero_wallet_rpc_get_seed_languages
    out_json: array of strings

## Connections

::: monero_wallet_rpc_get_connection
    out_json: [RPC connection](data-model/connection.md#rpc-connection)

::: monero_wallet_rpc_set_daemon_connection
    connection_json: [RPC connection](data-model/connection.md#rpc-connection)
    ssl_options_json: [SSL options](data-model/connection.md#ssl-options)
