# Wallet: transactions and outputs

What the wallet received and sent. The queries are described in [configs and queries](../../data-model/wallet-inputs.md#queries).

## Queries

::: monero_wallet_get_txs
    note: The examples query by hashes, by filters, and in the form that is rooted at a block. A tab of the input goes with the tab of the same name of the output.
    query_json: [Tx query](data-model/wallet-inputs.md#tx-query)
    out_json: [Blocks of wallet txs](data-model/wallet-transactions.md#blocks-of-wallet-txs)

::: monero_wallet_get_tx
    out_json: [Blocks of wallet txs](data-model/wallet-transactions.md#blocks-of-wallet-txs)

::: monero_wallet_get_transfers
    query_json: [Transfer query](data-model/wallet-inputs.md#transfer-query)
    out_json: [Blocks of wallet txs](data-model/wallet-transactions.md#blocks-of-wallet-txs)

::: monero_wallet_get_outputs
    query_json: [Output query](data-model/wallet-inputs.md#output-query)
    out_json: [Blocks of wallet txs](data-model/wallet-transactions.md#blocks-of-wallet-txs)

::: monero_wallet_get_tx_notes
    out_json: array of strings

## Listener

::: monero_wallet_on_output_received_fn
    output_json: [Listener payloads](data-model/wallet-transactions.md#listener-payloads)

::: monero_wallet_on_output_spent_fn
    output_json: [Listener payloads](data-model/wallet-transactions.md#listener-payloads)
