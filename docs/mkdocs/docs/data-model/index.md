# Data model

The JSON that the functions of monero_c take and return, field by field. The [API reference](../api/index.md) has each function with its examples. Each object is a model of monero-cpp, written with the names of monero-java.

| Page | Objects |
| --- | --- |
| [Connection](connection.md) | RPC connection, SSL options, version |
| [Daemon: blocks and chain](daemon-blocks.md) | block headers, blocks, block hashes, alternative chains, mining |
| [Daemon: transactions and outputs](daemon-transactions.md) | transactions, outputs, key images, submit results, tx pool, fees, output statistics |
| [Daemon: node and network](daemon-network.md) | node info, sync, hard fork, peers, bans, pruning, updates |
| [Wallet: configs and queries](wallet-inputs.md) | wallet config, tx config, the queries of txs, transfers and outputs |
| [Wallet: accounts and addresses](wallet-accounts.md) | accounts, subaddresses, address book, integrated addresses, tags |
| [Wallet: transactions](wallet-transactions.md) | txs, transfers, outputs, tx sets, listener payloads |
| [Wallet: results](wallet-results.md) | sync, key images, proofs, signatures, multisig |

## Conventions

- **A field with no value is left out.** It is not written as `null`, `0` or `""`. Treat every field as optional unless its table says **always**. A field that is there with `false` or `0` is a value, which is not the same as a missing one.
- **An empty list inside an object is left out** too, such as the `txs` of a block that has none. The lists that a function returns by themselves are there when empty: `[]`, `{"blocks":[]}`.
- **Integers can be 64 bits.** Amounts are in atomic units (1 XMR = 1000000000000), and balances go beyond 2^53, so a parser that reads every number as a double loses digits. In JavaScript, and in Dart compiled to JavaScript, use a parser that keeps big integers.
- **128-bit values** are two fields, `...Low` and `...High`, with the lower and the upper 64 bits.
- **Hashes, keys and blobs** are hexadecimal strings. **Timestamps** are Unix time in seconds.
- **Fields that a function doesn't read** are ignored in an input, whether they are unknown or only have no effect on that call.
- The tables list what a field can hold. Which fields are there depends on the call, on the node and on the wallet: a wallet of a server and a full wallet can leave out different ones.
- Strings and arrays that a function returns are freed with `monero_utils_free()`, see [memory ownership](../guides/memory-ownership.md).

## Enums

| Field | Values |
| --- | --- |
| `networkType` | `0` mainnet, `1` testnet, `2` stagenet. A wallet config also takes `3` for regtest |
| `priority` | `0` default, `1` unimportant, `2` normal, `3` elevated |
| `addressType` of a peer | `0` invalid, `1` IPv4, `2` IPv6, `3` Tor, `4` I2P |
| `signatureType` | the strings `"spend"` and `"view"` |

## What each function returns

### Daemon

| Functions (`monero_daemon_...`) | JSON |
| --- | --- |
| `get_rpc_connection` | [RPC connection](connection.md#rpc-connection) |
| `get_version` | [Version](connection.md#version) |
| `get_info` | [Daemon info](daemon-network.md#daemon-info) |
| `get_sync_info` | [Sync info](daemon-network.md#sync-info) |
| `get_network_stats` | [Network stats](daemon-network.md#network-stats) |
| `get_hard_fork_info` | [Hard fork info](daemon-network.md#hard-fork-info) |
| `get_peers`, `get_known_peers`, `get_public_peers` | array of [Peer](daemon-network.md#peer) |
| `get_peer_bans` | array of [Ban](daemon-network.md#ban) |
| `get_peer_ban` | [Ban](daemon-network.md#ban) |
| `prune_blockchain` | [Prune result](daemon-network.md#prune-result) |
| `check_for_update` | [Update check result](daemon-network.md#update-results) |
| `download_update` | [Update download result](daemon-network.md#update-results) |
| `get_last_block_header`, `get_block_header_by_hash`, `get_block_header_by_height`, `wait_for_next_block_header`, `wait_for_next_block_header_timeout`, the `on_block_header` callback | [Block header](daemon-blocks.md#block-header) |
| `get_block_headers_by_range` | array of [Block header](daemon-blocks.md#block-header) |
| `get_block_by_hash`, `get_block_by_height` | [Block](daemon-blocks.md#block) |
| `get_blocks_by_height`, `get_blocks_by_range`, `get_blocks_by_range_chunked` | array of [Block](daemon-blocks.md#block) |
| `get_blocks_by_hash` | [Blocks by hash result](daemon-blocks.md#blocks-by-hash-result) |
| `get_block_hashes` | [Block hashes result](daemon-blocks.md#block-hashes-result) |
| `get_alt_chains` | array of [Alternative chain](daemon-blocks.md#alternative-chain) |
| `get_alt_block_hashes` | array of strings |
| `get_block_template` | [Block template](daemon-blocks.md#block-template) |
| `get_miner_data` | [Miner data](daemon-blocks.md#miner-data) |
| `add_auxiliary_pow` | [Auxiliary PoW result](daemon-blocks.md#auxiliary-pow) |
| `get_mining_status` | [Mining status](daemon-blocks.md#mining-status) |
| `generate_blocks` | [Generate blocks result](daemon-blocks.md#generate-blocks-result) |
| `get_tx`, `get_txs`, `get_tx_pool` | [Blocks of txs](daemon-transactions.md#blocks-of-txs) |
| `get_tx_hexes`, `get_tx_pool_hashes` | array of strings |
| `get_tx_pool_backlog` | always fails, monero-cpp doesn't implement it |
| `get_tx_pool_stats` | [Tx pool stats](daemon-transactions.md#tx-pool-stats) |
| `submit_tx_hex` | [Submit tx result](daemon-transactions.md#submit-tx-result) |
| `get_fee_estimate` | [Fee estimate](daemon-transactions.md#fee-estimate) |
| `get_miner_tx_sum` | [Miner tx sum](daemon-transactions.md#miner-tx-sum) |
| `get_outputs` | [Blocks of outputs](daemon-transactions.md#blocks-of-outputs) |
| `get_output_histogram` | array of [Histogram entry](daemon-transactions.md#output-histogram-entry) |
| `get_output_distribution` | array of [Distribution entry](daemon-transactions.md#output-distribution-entry) |

### Wallet

| Functions (`monero_wallet_...`) | JSON |
| --- | --- |
| `get_txs`, `get_tx`, `get_transfers`, `get_outputs` | [Blocks of wallet txs](wallet-transactions.md#blocks-of-wallet-txs) |
| the `on_output_received` and `on_output_spent` callbacks | [Listener payloads](wallet-transactions.md#listener-payloads) |
| `create_tx`, `create_txs`, `sweep_output`, `sweep_dust`, `sign_txs`, `describe_tx_set`, `describe_unsigned_tx_set`, `describe_multisig_tx_set` | [Tx set](wallet-transactions.md#tx-set) |
| `sweep_unlocked` | [Tx sets](wallet-transactions.md#tx-set) |
| `relay_txs`, `relay_txs_json`, `submit_txs`, `submit_multisig_tx_hex` | array of tx hashes |
| `get_account`, `create_account` | [Account](wallet-accounts.md#account) |
| `get_accounts` | `{"accounts":[...]}` of [Account](wallet-accounts.md#account) |
| `get_subaddress`, `create_subaddress`, `get_address_index` | [Subaddress](wallet-accounts.md#subaddress) |
| `get_subaddresses` | `{"subaddresses":[...]}` of [Subaddress](wallet-accounts.md#subaddress) |
| `rpc_get_balances` | the balances of a [Subaddress](wallet-accounts.md#subaddress), or the string `null` |
| `get_address_book_entries` | `{"entries":[...]}` of [Address book entry](wallet-accounts.md#address-book-entry) |
| `get_account_tags` | array of [Account tag](wallet-accounts.md#account-tag) |
| `get_integrated_address`, `decode_integrated_address` | [Integrated address](wallet-accounts.md#integrated-address) |
| `parse_payment_uri` | [Tx config](wallet-inputs.md#tx-config) |
| `sync` | [Sync result](wallet-results.md#sync-result) |
| `export_key_images` | [Key image export result](wallet-results.md#key-image-export-result) |
| `import_key_images` | [Key image import result](wallet-results.md#key-image-import-result) |
| `get_new_key_images_from_last_import` | array of [Key image](daemon-transactions.md#key-image) |
| `check_tx_key`, `check_tx_proof` | [Tx check](wallet-results.md#tx-check) |
| `check_reserve_proof` | [Reserve check](wallet-results.md#reserve-check) |
| `verify_message` | [Message signature result](wallet-results.md#message-signature-result) |
| `get_multisig_info` | [Multisig info](wallet-results.md#multisig-info) |
| `exchange_multisig_keys` | [Multisig init result](wallet-results.md#multisig-init-result) |
| `sign_multisig_tx_hex` | [Multisig sign result](wallet-results.md#multisig-sign-result) |
| `get_daemon_connection`, `rpc_get_connection` | [RPC connection](connection.md#rpc-connection) |
| `get_version` | [Version](connection.md#version) |
| `get_seed_languages`, `rpc_get_seed_languages`, `get_tx_notes` | array of strings |

### Utils and connection

| Function | JSON |
| --- | --- |
| `monero_utils_get_integrated_address` | [Integrated address](wallet-accounts.md#integrated-address) |
| `monero_utils_parse_payment_uri` | [Tx config](wallet-inputs.md#tx-config) |
| `monero_utils_binary_to_json`, `monero_utils_binary_blocks_to_json`, `monero_utils_binary_blocks_fast_to_json` | the response of monerod as it is, with the names of its RPC |
| `monero_rpc_connection_serialize` | [RPC connection](connection.md#rpc-connection) |
| `monero_rpc_connection_send_json_request`, `monero_rpc_connection_send_path_request` | the response of the server as it is |
