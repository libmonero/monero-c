# Wallet: results

[Data model](index.md)

## Sync result

| Field | Type | Description |
| --- | --- | --- |
| `numBlocksFetched` | integer | **always**. Blocks that the sync fetched |
| `receivedMoney` | boolean | **always**. Whether the wallet received funds |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_sync.out_json.json"
```

## Key image export result

| Field | Type | Description |
| --- | --- | --- |
| `offset` | integer | position of the first key image among the outputs of the wallet. Pass it to `monero_wallet_import_key_images()` |
| `keyImages` | [Key image](daemon-transactions.md#key-image)[] | the key images, each with `hex` and `signature` |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_export_key_images.out_json.json"
```

## Key image import result

| Field | Type | Description |
| --- | --- | --- |
| `height` | integer | height of the last key image, `0` if unknown |
| `spentAmount` | integer | amount that is spent |
| `unspentAmount` | integer | amount that is not spent |

## Tx check

`monero_wallet_check_tx_key()` and `monero_wallet_check_tx_proof()`.

| Field | Type | Description |
| --- | --- | --- |
| `isGood` | boolean | **always**. The key or the proof is valid |
| `receivedAmount` | integer | amount that the address received |
| `numConfirmations` | integer | confirmations of the tx |
| `inTxPool` | boolean | the tx is in the pool |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_check_tx_key.out_json.json"
```

## Reserve check

| Field | Type | Description |
| --- | --- | --- |
| `isGood` | boolean | **always**. The proof is valid |
| `totalAmount` | integer | amount that is proved |
| `unconfirmedSpentAmount` | integer | part of it that is spent by txs that are not confirmed |

## Message signature result

| Field | Type | Description |
| --- | --- | --- |
| `isGood` | boolean | **always**. The signature is valid |
| `isOld` | boolean | **always**. It has the old format |
| `signatureType` | string | **always**. `"spend"` or `"view"`, the key that signed |
| `version` | integer | **always**. Version of the signature |

When `isGood` is `false`, don't read the other fields.

```json
--8<-- "docs/mkdocs/examples/monero_wallet_verify_message.out_json.json"
```

## Multisig info

| Field | Type | Description |
| --- | --- | --- |
| `isMultisig` | boolean | **always**. The wallet is multisig |
| `isReady` | boolean | **always**. The key exchange is done |
| `threshold` | integer | **always**. Signers that a tx needs, `0` if the wallet is not multisig |
| `numParticipants` | integer | **always**. Participants, `0` if the wallet is not multisig |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_multisig_info.out_json.json"
```

## Multisig init result

| Field | Type | Description |
| --- | --- | --- |
| `address` | string | address of the multisig wallet, when the exchange is done |
| `multisigHex` | string | data to give to the other participants for the next round |

## Multisig sign result

| Field | Type | Description |
| --- | --- | --- |
| `signedMultisigTxHex` | string | the signed tx, to sign again or to submit |
| `txHashes` | string[] | hashes of the txs |
