# Wallet: configs and queries

[Data model](index.md)

## Wallet config

The input of `monero_wallet_create()` (a full wallet) and `monero_wallet_rpc_create_wallet()` (a wallet on a server). A field that is `null` is ignored.

| Field | Type | Full wallet | Wallet of a server |
| --- | --- | --- | --- |
| `networkType` | integer | required. `0` mainnet, `1` testnet, `2` stagenet, `3` regtest | must be left out |
| `path` | string | wallet file. Without it the wallet stays in memory | name of the wallet on the server |
| `password` | string | encrypts the files | password of the wallet |
| `seed` | string | mnemonic to restore. The multisig data in hex with `isMultisig` | mnemonic to restore |
| `seedOffset` | string | offset of the seed | the same |
| `primaryAddress` | string | address to restore from keys | the same |
| `privateViewKey` | string | view key | the same |
| `privateSpendKey` | string | spend key. Left out for a view-only wallet | the same |
| `restoreHeight` | integer | first block to scan, `0` by default | the same |
| `language` | string | seed language, English by default | the same |
| `server` | [RPC connection](connection.md#rpc-connection) | daemon of the wallet | daemon of the wallet |
| `isTrustedDaemon` | boolean | trust the daemon. Unset trusts a local address only | the same |
| `accountLookahead`, `subaddressLookahead` | integer | accounts and subaddresses of each to scan. Both or none | not supported |
| `isMultisig` | boolean | restore a multisig wallet | |
| `saveCurrent` | boolean | | save the wallet that is open. It can't be `false` for a random wallet |

A config with a `seed` restores from the seed, one with keys restores from the keys, and one with neither creates a random wallet. A seed and keys together fail.

```json
--8<-- "docs/mkdocs/examples/monero_wallet_create.config_json.seed.json"
```

## Tx config

The input of the calls that make transactions and of the payment URIs. `monero_wallet_parse_payment_uri()` and `monero_utils_parse_payment_uri()` return it.

| Field | Type | Description |
| --- | --- | --- |
| `destinations` | [Destination](#destination)[] | where the funds go. A top-level `address` and `amount` are **not** read |
| `accountIndex` | integer | account to spend from |
| `subaddressIndices` | integer[] | subaddresses to spend from, all if empty |
| `priority` | integer | `0` default, `1` unimportant, `2` normal, `3` elevated |
| `relay` | boolean | relay the tx, `false` if unset |
| `paymentId` | string | payment id |
| `canSplit` | boolean | the amount can go in more than one tx, `true` if unset in `create_txs()` |
| `subtractFeeFrom` | integer[] | indices of the destinations that pay the fee |
| `belowAmount` | integer | only sweep the outputs below this amount |
| `keyImage` | string | key image of the output to sweep |
| `note` | string | message of a payment URI |
| `recipientName` | string | name of the recipient of a payment URI |
| `sweepEachSubaddress` | boolean | has no effect: monero-cpp sweeps the subaddresses of an account together |
| `ringSize` | integer | has no effect |
| `fee` | integer | has no effect |

What each call needs:

| Call | Required | Also read | Rules |
| --- | --- | --- | --- |
| `monero_wallet_create_tx()` | `destinations` with `address` and `amount`, `accountIndex` | `subaddressIndices`, `priority`, `relay`, `paymentId`, `subtractFeeFrom` | fails with `canSplit: true`, and if the tx is too large |
| `monero_wallet_create_txs()` | the same | the same, and `canSplit` | with `canSplit: false` it fails if one tx is not enough. `subtractFeeFrom` doesn't work with `canSplit: true` |
| `monero_wallet_sweep_unlocked()` | one destination with `address` and no `amount` | `accountIndex`, `subaddressIndices`, `belowAmount`, `priority`, `relay`, `paymentId` | `subaddressIndices` needs `accountIndex`. No `keyImage`, no `subtractFeeFrom` |
| `monero_wallet_sweep_output()` | `keyImage`, one destination with `address` | `accountIndex`, `priority`, `relay`, `paymentId` | no `subtractFeeFrom` |
| `monero_wallet_get_payment_uri()`, `monero_utils_get_payment_uri()` | one destination with `address` and `amount` | `paymentId`, `note`, `recipientName` | |

The table is what a full wallet does. A wallet of a server also fails on a field that doesn't fit the call, such as `belowAmount` or `sweepEachSubaddress` in `create_txs()`.

```json
--8<-- "docs/mkdocs/examples/monero_wallet_create_tx.config_json.json"
```

## Destination

| Field | Type | Description |
| --- | --- | --- |
| `address` | string | address |
| `amount` | integer | amount |

## Queries

A query is an object with the filters. A result matches every filter that the query has, and a query with no filter, or `NULL`, matches everything. The fields that are not in these tables don't filter, even if the model that they filter has them.

### Tx query

The input of `monero_wallet_get_txs()`.

| Field | Type | Matches the txs that |
| --- | --- | --- |
| `hash` | string | have this hash |
| `hashes` | string[] | have one of these hashes |
| `paymentId` | string | have this payment id |
| `paymentIds` | string[] | have one of these payment ids |
| `hasPaymentId` | boolean | have a payment id, or none |
| `height` | integer | are in this block |
| `minHeight`, `maxHeight` | integer | are in a block of this range, both ends included. `minHeight` alone keeps the unconfirmed txs |
| `isConfirmed` | boolean | are in a block |
| `inTxPool` | boolean | are in the pool |
| `isLocked` | boolean | are locked |
| `isMinerTx` | boolean | are miner txs |
| `isFailed` | boolean | failed |
| `relay` | boolean | are to be relayed |
| `isIncoming` | boolean | have incoming transfers, or none |
| `isOutgoing` | boolean | have an outgoing transfer, or none |
| `transferQuery` | [Transfer query](#transfer-query) | have a transfer that matches |
| `inputQuery` | [Output query](#output-query) | have an input that matches |
| `outputQuery` | [Output query](#output-query) | have an output that matches |
| `includeOutputs` | boolean | not a filter: put the outputs of the txs in the result |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_txs.query_json.filters.json"
```

### Transfer query

The input of `monero_wallet_get_transfers()`, and the `transferQuery` of a tx query.

| Field | Type | Matches the transfers that |
| --- | --- | --- |
| `isIncoming` | boolean | are incoming (`true`) or outgoing (`false`) |
| `accountIndex` | integer | are of this account |
| `amount` | integer | have exactly this amount |
| `subaddressIndex` | integer | involve this subaddress |
| `subaddressIndices` | integer[] | involve one of these subaddresses |
| `address` | string | involve this address of the wallet |
| `addresses` | string[] | involve one of these addresses of the wallet |
| `hasDestinations` | boolean | have destinations, or none. An incoming transfer never matches a query that sets it |
| `txQuery` | [Tx query](#tx-query) | are in a tx that matches |

### Output query

The input of `monero_wallet_get_outputs()`, and the `inputQuery` and `outputQuery` of a tx query.

| Field | Type | Matches the outputs that |
| --- | --- | --- |
| `accountIndex` | integer | are of this account |
| `subaddressIndex` | integer | are of this subaddress |
| `subaddressIndices` | integer[] | are of one of these subaddresses |
| `amount` | integer | have exactly this amount |
| `minAmount`, `maxAmount` | integer | have an amount of this range, both ends included |
| `isSpent` | boolean | are spent |
| `isFrozen` | boolean | are frozen |
| `keyImage` | [Key image](daemon-transactions.md#key-image) | have this key image |
| `txQuery` | [Tx query](#tx-query) | are in a tx that matches |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_outputs.query_json.unlocked.json"
```

### Queries rooted at a block

The three queries are also read in the form of monero-java, `{"txs":[the tx query]}`, where the query of a transfer or of an output is the `transferQuery` or the `outputQuery` of the tx query:

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_txs.query_json.block.json"
```

It holds one tx query.

## Relaying and describing

These inputs take what a [creation](wallet-transactions.md#tx-set) returns, as it is.

| Input | What it needs |
| --- | --- |
| `monero_wallet_relay_tx_json()` | one tx with its `metadata`, or a tx set (or `{"txSets":[...]}`) that holds exactly one |
| `monero_wallet_relay_txs_json()` | an array of txs with their `metadata`, or a tx set, or `{"txSets":[...]}` |
| `monero_wallet_describe_tx_set()` | a tx set with its `unsignedTxHex` or `multisigTxHex`, or `{"txSets":[...]}` with one set |
| `monero_wallet_import_key_images()` | an array of [key images](daemon-transactions.md#key-image) with `hex` and `signature` |
