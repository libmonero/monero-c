# Wallet: sending

Creating, sweeping, signing and relaying transactions. Each call that makes txs returns a [tx set](../../data-model/wallet-transactions.md#tx-set).

## Create

::: monero_wallet_create_tx
    note: The examples are of a full wallet, of a view-only wallet, whose set has the `unsignedTxHex`, and of a multisig wallet, whose set has the `multisigTxHex`.
    config_json: [Tx config](data-model/wallet-inputs.md#tx-config)
    out_json: [Tx set](data-model/wallet-transactions.md#tx-set)

::: monero_wallet_create_txs
    config_json: [Tx config](data-model/wallet-inputs.md#tx-config)
    out_json: [Tx set](data-model/wallet-transactions.md#tx-set)

## Sweep

::: monero_wallet_sweep_unlocked
    config_json: [Tx config](data-model/wallet-inputs.md#tx-config)
    out_json: `{"txSets":[...]}` of [Tx set](data-model/wallet-transactions.md#tx-set)

::: monero_wallet_sweep_output
    config_json: [Tx config](data-model/wallet-inputs.md#tx-config)
    out_json: [Tx set](data-model/wallet-transactions.md#tx-set)

::: monero_wallet_sweep_dust
    note: The example is of a wallet that has no dust.
    out_json: [Tx set](data-model/wallet-transactions.md#tx-set)

## Relay

::: monero_wallet_relay_tx_json
    tx_json: a tx with its `metadata`, see [relaying and describing](data-model/wallet-inputs.md#relaying-and-describing)

::: monero_wallet_relay_txs
    out_json: array of tx hashes

::: monero_wallet_relay_txs_json
    txs_json: txs with their `metadata`, see [relaying and describing](data-model/wallet-inputs.md#relaying-and-describing)
    out_json: array of tx hashes

## Offline signing

::: monero_wallet_describe_tx_set
    tx_set_json: [Tx set](data-model/wallet-transactions.md#tx-set)
    out_json: [Tx set](data-model/wallet-transactions.md#tx-set)

::: monero_wallet_describe_unsigned_tx_set
    out_json: [Tx set](data-model/wallet-transactions.md#tx-set)

::: monero_wallet_sign_txs
    out_json: [Tx set](data-model/wallet-transactions.md#tx-set)

::: monero_wallet_submit_txs
    out_json: array of tx hashes

## Payment URIs

::: monero_wallet_get_payment_uri
    config_json: [Tx config](data-model/wallet-inputs.md#tx-config)

::: monero_wallet_parse_payment_uri
    out_json: [Tx config](data-model/wallet-inputs.md#tx-config)
