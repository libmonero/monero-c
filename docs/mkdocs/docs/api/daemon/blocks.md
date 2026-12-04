# Daemon: blocks

Headers, blocks and alternative chains.

## Headers

::: monero_daemon_get_last_block_header
    out_json: [Block header](data-model/daemon-blocks.md#block-header)

::: monero_daemon_get_block_header_by_hash
    out_json: [Block header](data-model/daemon-blocks.md#block-header)

::: monero_daemon_get_block_header_by_height
    out_json: [Block header](data-model/daemon-blocks.md#block-header)

::: monero_daemon_get_block_headers_by_range
    out_json: array of [Block header](data-model/daemon-blocks.md#block-header)

## New blocks

::: monero_daemon_on_block_header_fn
    header_json: [Block header](data-model/daemon-blocks.md#block-header)

::: monero_daemon_wait_for_next_block_header
    out_json: [Block header](data-model/daemon-blocks.md#block-header)

::: monero_daemon_wait_for_next_block_header_timeout
    examples-of: monero_daemon_wait_for_next_block_header
    out_json: [Block header](data-model/daemon-blocks.md#block-header)

## Blocks

::: monero_daemon_get_block_by_hash
    out_json: [Block](data-model/daemon-blocks.md#block)

::: monero_daemon_get_block_by_height
    out_json: [Block](data-model/daemon-blocks.md#block)

::: monero_daemon_get_blocks_by_height
    out_json: array of [Block](data-model/daemon-blocks.md#block)

::: monero_daemon_get_blocks_by_range
    out_json: array of [Block](data-model/daemon-blocks.md#block)

::: monero_daemon_get_blocks_by_range_chunked
    out_json: array of [Block](data-model/daemon-blocks.md#block)

::: monero_daemon_get_blocks_by_hash
    out_json: [Blocks by hash result](data-model/daemon-blocks.md#blocks-by-hash-result)

::: monero_daemon_get_block_hashes
    out_json: [Block hashes result](data-model/daemon-blocks.md#block-hashes-result)

## Alternative chains

::: monero_daemon_get_alt_chains
    out_json: array of [Alternative chain](data-model/daemon-blocks.md#alternative-chain)

::: monero_daemon_get_alt_block_hashes
    out_json: array of strings
