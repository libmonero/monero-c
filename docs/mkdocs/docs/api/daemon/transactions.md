# Daemon: transactions

Transactions, the pool, fees and outputs.

## Transactions

::: monero_daemon_get_tx
    out_json: [Blocks of txs](data-model/daemon-transactions.md#blocks-of-txs)

::: monero_daemon_get_txs
    out_json: [Blocks of txs](data-model/daemon-transactions.md#blocks-of-txs)

::: monero_daemon_get_tx_hexes
    out_json: array of strings

::: monero_daemon_submit_tx_hex
    note: The example sends a tx without relaying it.
    out_json: [Submit tx result](data-model/daemon-transactions.md#submit-tx-result)

## Tx pool

::: monero_daemon_get_tx_pool
    out_json: [Blocks of txs](data-model/daemon-transactions.md#blocks-of-txs)

::: monero_daemon_get_tx_pool_hashes
    out_json: array of strings

::: monero_daemon_get_tx_pool_stats
    out_json: [Tx pool stats](data-model/daemon-transactions.md#tx-pool-stats)

::: monero_daemon_get_tx_pool_backlog
    no-example: out_json
    note: monero-cpp does not implement it, so the call fails.
    out_json: never given

## Fees and emission

::: monero_daemon_get_fee_estimate
    out_json: [Fee estimate](data-model/daemon-transactions.md#fee-estimate)

::: monero_daemon_get_miner_tx_sum
    out_json: [Miner tx sum](data-model/daemon-transactions.md#miner-tx-sum)

## Outputs

::: monero_daemon_get_outputs
    outputs_json: array that identifies each output, see [blocks of outputs](data-model/daemon-transactions.md#blocks-of-outputs)
    out_json: [Blocks of outputs](data-model/daemon-transactions.md#blocks-of-outputs)

::: monero_daemon_get_output_histogram
    out_json: array of [Histogram entry](data-model/daemon-transactions.md#output-histogram-entry)

::: monero_daemon_get_output_distribution
    out_json: array of [Distribution entry](data-model/daemon-transactions.md#output-distribution-entry)
