# Wallet: transactions

[Data model](index.md). Why the results have these shapes is in the [design document of the JSON](https://github.com/libmonero/monero-c/blob/main/docs/json-shapes.md).

## Blocks of wallet txs

`monero_wallet_get_txs()`, `monero_wallet_get_tx()`, `monero_wallet_get_transfers()` and `monero_wallet_get_outputs()` return the same shape:

| Field | Type | Description |
| --- | --- | --- |
| `blocks` | array | **always**. Each block has `height`, `timestamp` and `txs` (an array of [wallet tx](#wallet-tx)). A wallet doesn't know the hash of a block |

- The txs that are in no block, in the pool or not relayed, are in one block that has no `height` and no `timestamp`.
- A query with no match gives `{"blocks":[]}`. `get_tx()` gives `NULL` for a hash that the wallet doesn't have.
- The txs are in the order of the blocks, not in the order of the hashes of a query.
- A tx has the transfers (`get_txs()`, `get_transfers()`) or the outputs (`get_outputs()`) of the result. `get_txs()` adds the outputs with `includeOutputs` or an `outputQuery`.

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_txs.out_json.hashes.json"
```

## Wallet tx

The fields of a [tx](daemon-transactions.md#tx), and:

| Field | Type | Description |
| --- | --- | --- |
| `isIncoming` | boolean | the wallet receives funds from it |
| `isOutgoing` | boolean | the wallet sends funds with it |
| `incomingTransfers` | [Incoming transfer](#incoming-transfer)[] | what the wallet receives |
| `outgoingTransfer` | [Outgoing transfer](#outgoing-transfer) | what the wallet sends |
| `inputs` | [Wallet output](#wallet-output)[] | outputs that the tx spends |
| `outputs` | [Wallet output](#wallet-output)[] | outputs that the tx makes |
| `note` | string | note of the wallet |
| `inputSum`, `outputSum` | integer | sum of the inputs and of the outputs |
| `changeAmount` | integer | change |
| `changeAddress` | string | address of the change |
| `numDummyOutputs` | integer | outputs of amount `0` that were added |
| `extraHex` | string | the extra field in hex |

The last six are the fields of a tx that was described.

## Transfer

| Field | Type | Description |
| --- | --- | --- |
| `amount` | integer | amount, without the fee |
| `accountIndex` | integer | account |

### Incoming transfer

The fields of a [transfer](#transfer), and:

| Field | Type | Description |
| --- | --- | --- |
| `subaddressIndex` | integer | subaddress that receives |
| `address` | string | its address |
| `numSuggestedConfirmations` | integer | confirmations to wait for before the funds are used |

### Outgoing transfer

The fields of a [transfer](#transfer), and:

| Field | Type | Description |
| --- | --- | --- |
| `subaddressIndices` | integer[] | subaddresses that send |
| `addresses` | string[] | their addresses. A wallet of a server leaves it out |
| `destinations` | [Destination](wallet-inputs.md#destination)[] | where the funds go. Only known to the wallet that made the tx |

## Wallet output

The fields of an [output](daemon-transactions.md#output), and:

| Field | Type | Description |
| --- | --- | --- |
| `accountIndex` | integer | account |
| `subaddressIndex` | integer | subaddress |
| `isSpent` | boolean | it is spent |
| `isFrozen` | boolean | it is frozen, so it isn't spent |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_outputs.out_json.subaddress.json"
```

## Tx set

The calls that make, sign or describe txs return a set:

| Field | Type | Description |
| --- | --- | --- |
| `txs` | [Wallet tx](#wallet-tx)[] | the txs of the set |
| `unsignedTxHex` | string | made by a view-only wallet, to sign with `monero_wallet_sign_txs()` |
| `signedTxHex` | string | signed, to send with `monero_wallet_submit_txs()` |
| `multisigTxHex` | string | of a multisig wallet, to sign with `monero_wallet_sign_multisig_tx_hex()` |

- `monero_wallet_sweep_unlocked()` can make more than one set, so it returns `{"txSets":[...]}`.
- `monero_wallet_sweep_dust()` returns `{}` when there is no dust.
- Which fields the `txs` have depends on the call:

| Call | The txs have |
| --- | --- |
| creations and sweeps | `hash`, `fee`, `ringSize`, `weight`, `key`, `fullHex`, `metadata`, `inputs` (the key images only), `outgoingTransfer` and the state flags |
| `sign_txs()` | `hash`, `key`, `fullHex`, `isOutgoing` |
| `describe_*()` | `fee`, `ringSize`, `inputs`, `inputSum`, `outputSum`, `changeAmount`, `changeAddress`, `numDummyOutputs`, `extraHex` and the `destinations` of the `outgoingTransfer`. No `hash` |

A view-only wallet doesn't know the key images of its inputs, unless it has imported them, so they can be placeholders.

```json
--8<-- "docs/mkdocs/examples/monero_wallet_create_tx.out_json.view-only.json"
```

## Listener payloads

`on_output_received` and `on_output_spent` get one output in its tx and its block, as `{"blocks":[...]}`. A received output is in the `outputs` of the tx and a spent one in its `inputs`. A tx that is in no block yet is in a block with no `height`.

These are copies with fewer fields than the results:

| Where | Fields |
| --- | --- |
| block | `height` |
| received tx | `hash`, `version`, `unlockTime`, `extra`, `isMinerTx`, `isConfirmed`, `isLocked` |
| spent tx | `hash`, `unlockTime`, `isLocked`, and some of the fields above |
| output | `amount`, `accountIndex`, `subaddressIndex` (a spent one can lack it) |

The input of a spent notification is not always a real output. When the wallet sends a tx, or sees that its lock changed, there is one input whose `amount` is what was sent plus the fee. A sync that finds a spent output gives its own amount.

```json
--8<-- "docs/mkdocs/examples/monero_wallet_on_output_received_fn.output_json.json"
```
