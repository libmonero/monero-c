# Daemon: transactions and outputs

[Data model](index.md)

## Blocks of txs

`monero_daemon_get_tx()`, `monero_daemon_get_txs()` and `monero_daemon_get_tx_pool()` return the txs inside their blocks:

| Field | Type | Description |
| --- | --- | --- |
| `blocks` | array | **always**. Each block has `height`, `timestamp` and `txs` (an array of [Tx](#tx)) |

The txs of the pool are in one block that has no `height` and no `timestamp`. The txs are in the order of the blocks, not in the order of the request.

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_txs.out_json.json"
```

## Tx

A transaction as the daemon knows it. A wallet adds its own fields, see [wallet tx](wallet-transactions.md#wallet-tx).

| Field | Type | Description |
| --- | --- | --- |
| `hash` | string | hash of the tx |
| `version` | integer | version of the tx format |
| `fee` | integer | fee of the miner |
| `size` | integer | size in bytes. Pool txs have it |
| `weight` | integer | weight in bytes, which the fee is computed from |
| `ringSize` | integer | members of each ring |
| `unlockTime` | integer | if not `0`, the height or the time that the outputs unlock at |
| `paymentId` | string | payment id |
| `extra` | integer[] | the extra field, as bytes |
| `inputs` | [Output](#output)[] | the outputs that the tx spends, with their key image and the ring |
| `outputs` | [Output](#output)[] | the outputs that the tx makes |
| `outputIndices` | integer[] | global index of each output, in order |
| `fullHex` | string | the whole tx as a blob |
| `prunedHex` | string | the pruned blob, when asked with `prune` |
| `prunableHex` | string | the prunable part of the blob |
| `prunableHash` | string | hash of the prunable part |
| `rctSignatures` | string | RingCT signatures |
| `rctSigPrunable` | string | prunable part of the RingCT signatures |
| `signatures` | string[] | ring signatures |
| `isMinerTx` | boolean | it is a miner (coinbase) tx |
| `isConfirmed` | boolean | it is in a block |
| `inTxPool` | boolean | it is in the pool |
| `isLocked` | boolean | its outputs can't be spent yet |
| `numConfirmations` | integer | confirmations |
| `relay` | boolean | the tx is to be relayed |
| `isRelayed` | boolean | the tx was relayed |
| `isFailed` | boolean | the tx failed |
| `isDoubleSpendSeen` | boolean | a double spend of an input was seen |
| `isKeptByBlock` | boolean | the pool keeps it because a block had it |
| `receivedTimestamp` | integer | when the node received it. Pool txs |
| `lastRelayedTimestamp` | integer | when it was relayed last |
| `lastFailedHeight`, `lastFailedHash` | integer, string | block that the validation failed at last |
| `maxUsedBlockHeight`, `maxUsedBlockHash` | integer, string | most recent block with an output that the tx uses |
| `metadata` | string | what `relay_tx` needs. Txs that a wallet made |
| `key` | string | tx key. Txs that a wallet made |
| `commonTxSets` | string | data that a set of txs shares |

## Output

| Field | Type | Description |
| --- | --- | --- |
| `amount` | integer | amount. `0` for a RingCT output that the daemon can't read |
| `index` | integer | global index among the outputs of its amount |
| `stealthPublicKey` | string | one-time public key |
| `mask` | string | mask of the amount commitment |
| `keyImage` | [Key image](#key-image) | key image. The inputs have it |
| `ringOutputIndices` | integer[] | ring of an input, as monerod writes it: the first index and then the offsets from the one before |

## Key image

| Field | Type | Description |
| --- | --- | --- |
| `hex` | string | the key image |
| `signature` | string | signature that proves it, in the exports of a wallet |

A list of them, as `monero_wallet_import_key_images()` takes it:

```json
--8<-- "docs/mkdocs/examples/monero_wallet_import_key_images.key_images_json.json"
```

## Blocks of outputs

The input `outputs_json` of `monero_daemon_get_outputs()` is an array that identifies each output:

| Field | Type | Description |
| --- | --- | --- |
| `amount` | integer | amount, `0` for RingCT |
| `index` | integer | global index |

The result has each output in the `outputs` of its tx, and the tx in its block. A tx here has only `hash`, `isLocked` and `outputs`, and a block only `height` and `txs`. Match the outputs to the request by `amount` and `index`, since they come in the order of the blocks.

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_outputs.out_json.json"
```

## Submit tx result

| Field | Type | Description |
| --- | --- | --- |
| `isGood` | boolean | the daemon accepted the tx |
| `isRelayed` | boolean | the daemon relayed it |
| `reason` | string | why it was rejected, or `"Not relayed"` |
| `isDoubleSpend` | boolean | an input is spent already |
| `isFeeTooLow` | boolean | the fee is too low |
| `isMixinTooLow` | boolean | the ring is too small |
| `isOverspend` | boolean | it spends more than it has |
| `isTooBig` | boolean | the tx is too big |
| `isTxExtraTooBig` | boolean | the extra field is too big |
| `isNonZeroUnlockTime` | boolean | it has an unlock time, which the pool doesn't take |
| `hasInvalidInput` | boolean | an input is invalid |
| `hasInvalidOutput` | boolean | an output is invalid |
| `hasTooFewOutputs` | boolean | it has too few outputs |
| `sanityCheckFailed` | boolean | the sanity check failed |
| `credits`, `topBlockHash` | integer, string | RPC payment data |

## Tx pool stats

With an empty pool, some of the fields are left out.

| Field | Type | Description |
| --- | --- | --- |
| `numTxs` | integer | txs in the pool |
| `numNotRelayed` | integer | txs that were not relayed |
| `numFailing` | integer | txs that fail |
| `numDoubleSpends` | integer | txs with a double spend |
| `num10m` | integer | txs that are in the pool for more than 10 minutes |
| `feeTotal` | integer | fees of all the txs |
| `bytesMin`, `bytesMed`, `bytesMax` | integer | smallest, median and biggest weight |
| `bytesTotal` | integer | weight of all the txs |
| `oldestTimestamp` | integer | time of the oldest tx |
| `histo98pc` | integer | age in seconds that 98% of the txs are younger than |
| `histo` | object | **always**. The buckets of the age histogram of monerod, from the bytes of a bucket (the key) to its number of txs. Two buckets with the same bytes show as one, so don't count the txs with it |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_tx_pool_stats.out_json.json"
```

## Fee estimate

| Field | Type | Description |
| --- | --- | --- |
| `fee` | integer | fee per byte of weight |
| `fees` | integer[] | fee per byte for the priorities slow, normal, fast and fastest |
| `quantizationMask` | integer | a fee is rounded up to a multiple of this |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_fee_estimate.out_json.json"
```

## Miner tx sum

| Field | Type | Description |
| --- | --- | --- |
| `emissionSumLow`, `emissionSumHigh` | integer | new coins of the range (128 bits) |
| `feeSumLow`, `feeSumHigh` | integer | fees of the range (128 bits) |

## Output histogram entry

| Field | Type | Description |
| --- | --- | --- |
| `amount` | integer | amount of the outputs |
| `numInstances` | integer | number of outputs |
| `unlockedInstances` | integer | outputs that are unlocked |
| `recentInstances` | integer | recent outputs |

## Output distribution entry

| Field | Type | Description |
| --- | --- | --- |
| `amount` | integer | amount of the outputs |
| `startHeight` | integer | height of the first element of `distribution`. It can be higher than the requested one |
| `base` | integer | outputs of the amount before `startHeight` |
| `distribution` | integer[] | outputs of each block from `startHeight`, or the running total if it was asked as cumulative |
