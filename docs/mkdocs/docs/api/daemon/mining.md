# Daemon: mining

Mining on the node, and what a pool needs.

## Mining

::: monero_daemon_get_mining_status
    note: The examples are of a daemon that does not mine, and of one that does.
    out_json: [Mining status](data-model/daemon-blocks.md#mining-status)

::: monero_daemon_generate_blocks
    out_json: [Generate blocks result](data-model/daemon-blocks.md#generate-blocks-result)

## Pools and merged mining

::: monero_daemon_get_block_template
    out_json: [Block template](data-model/daemon-blocks.md#block-template)

::: monero_daemon_get_miner_data
    out_json: [Miner data](data-model/daemon-blocks.md#miner-data)

::: monero_daemon_add_auxiliary_pow
    aux_pow_json: [Auxiliary PoW](data-model/daemon-blocks.md#auxiliary-pow)
    out_json: [Auxiliary PoW result](data-model/daemon-blocks.md#auxiliary-pow)
