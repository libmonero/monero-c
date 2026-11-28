# Daemon: blocks and chain

[Data model](index.md)

## Block header

| Field | Type | Description |
| --- | --- | --- |
| `height` | integer | number of blocks before this one |
| `hash` | string | hash of the block |
| `prevHash` | string | hash of the block before |
| `timestamp` | integer | time of the block |
| `size` | integer | the same as `weight`, kept for old callers |
| `weight` | integer | weight of the block, in bytes |
| `longTermWeight` | integer | long term weight, from the median of the previous 100000 blocks |
| `depth` | integer | number of blocks after this one |
| `difficultyLow`, `difficultyHigh` | integer | difficulty of the block (128 bits) |
| `cumulativeDifficultyLow`, `cumulativeDifficultyHigh` | integer | difficulty of the chain up to this block (128 bits) |
| `majorVersion` | integer | major version of the protocol at this height |
| `minorVersion` | integer | minor version, the vote of the miner |
| `nonce` | integer | nonce of the proof of work |
| `minerTxHash` | string | hash of the miner (coinbase) tx |
| `numTxs` | integer | number of txs, without the miner tx |
| `reward` | integer | reward of the miner, the new coins and the fees |
| `powHash` | string | proof of work hash |
| `orphanStatus` | boolean | the block is not in the main chain |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_block_header_by_height.out_json.json"
```

## Block

The fields of a [block header](#block-header), and:

| Field | Type | Description |
| --- | --- | --- |
| `hex` | string | the block as a blob |
| `txHashes` | string[] | hashes of the txs, without the miner tx |
| `minerTx` | [Tx](daemon-transactions.md#tx) | the miner tx. It has no `hash` of its own, see `minerTxHash` |
| `txs` | [Tx](daemon-transactions.md#tx)[] | the txs, without the miner tx |

The calls don't give the same fields:

| Calls | Fields |
| --- | --- |
| `get_block_by_hash()`, `get_block_by_height()` | the whole header, `hex`, `txHashes` and `minerTx`. No `txs` |
| `get_blocks_by_height()`, `get_blocks_by_range()`, `get_blocks_by_range_chunked()` | `height`, `timestamp`, `hash`, `prevHash`, `majorVersion`, `minorVersion`, `nonce`, `numTxs`, `minerTx`, `txHashes` and `txs`. The other fields of the header, `minerTxHash` among them, are not there: ask for the header |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_blocks_by_range.out_json.json"
```

## Blocks by hash result

| Field | Type | Description |
| --- | --- | --- |
| `blocks` | [Block](#block)[] | the blocks |
| `currentHeight` | integer | height of the daemon |

## Block hashes result

| Field | Type | Description |
| --- | --- | --- |
| `hashes` | string[] | the hashes, from the last block that the request and the daemon have in common |
| `startHeight` | integer | height of the first hash |
| `currentHeight` | integer | height of the daemon |

## Alternative chain

| Field | Type | Description |
| --- | --- | --- |
| `blockHashes` | string[] | hashes of the blocks that are not in the main chain |
| `height` | integer | height of the first block that differs |
| `length` | integer | number of blocks after the split |
| `difficultyLow`, `difficultyHigh` | integer | cumulative difficulty of the chain (128 bits) |
| `mainChainParentBlockHash` | string | last block that it shares with the main chain |

## Block template

| Field | Type | Description |
| --- | --- | --- |
| `blockTemplateBlob` | string | the block to mine |
| `blockHashingBlob` | string | the blob to find a nonce for |
| `height` | integer | height of the block |
| `prevHash` | string | hash of the block before |
| `seedHash` | string | seed of RandomX |
| `seedHeight` | integer | height of the block of the seed |
| `nextSeedHash` | string | the next seed, `""` if it doesn't change soon |
| `difficultyLow`, `difficultyHigh` | integer | difficulty (128 bits) |
| `expectedReward` | integer | reward of the miner if the block is mined |
| `reservedOffset` | integer | offset in `blockTemplateBlob` of the bytes asked with `reserve_size` |

## Miner data

| Field | Type | Description |
| --- | --- | --- |
| `height` | integer | height of the next block |
| `prevHash` | string | hash of the top block |
| `seedHash` | string | seed of RandomX |
| `difficulty` | string | difficulty of the next block, in hex such as `"0x1f4"` |
| `majorVersion` | integer | major version of the next block |
| `medianWeight` | integer | median weight, used for the penalty |
| `alreadyGeneratedCoins` | integer | coins emitted so far |
| `txPoolBacklog` | [Tx](daemon-transactions.md#tx)[] | txs of the pool that the block can take, with their `hash`, `fee` and `weight` |

## Auxiliary PoW

The input `aux_pow_json` of `monero_daemon_add_auxiliary_pow()` is an array of:

| Field | Type | Description |
| --- | --- | --- |
| `id` | string | id of the auxiliary chain |
| `hash` | string | proof of work hash of its block |

The result:

| Field | Type | Description |
| --- | --- | --- |
| `blockTemplateBlob` | string | the new block template |
| `blockHashingBlob` | string | the new blob to hash |
| `merkleRoot` | string | Merkle root of the auxiliary blocks |
| `merkleTreeDepth` | integer | depth of the Merkle tree |
| `auxPow` | array | the entries as `{"id","hash"}`, possibly in another order |

## Mining status

| Field | Type | Description |
| --- | --- | --- |
| `isActive` | boolean | the daemon is mining |
| `speed` | integer | hashes per second |
| `numThreads` | integer | number of mining threads |
| `address` | string | address that the daemon mines to. Only while mining |
| `isBackground` | boolean | mining in the background. Only while mining |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_mining_status.out_json.mining.json"
```

## Generate blocks result

| Field | Type | Description |
| --- | --- | --- |
| `blockHashes` | string[] | hashes of the new blocks |
| `height` | integer | height of the last new block |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_generate_blocks.out_json.json"
```
