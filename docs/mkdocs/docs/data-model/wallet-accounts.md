# Wallet: accounts and addresses

[Data model](index.md)

## Account

| Field | Type | Description |
| --- | --- | --- |
| `index` | integer | index of the account |
| `primaryAddress` | string | address of its subaddress `0` |
| `balance` | integer | balance, with the locked funds |
| `unlockedBalance` | integer | balance that can be spent |
| `tag` | string | tag of the account. Wallets of a server |
| `subaddresses` | [Subaddress](#subaddress)[] | subaddresses, when they are asked for |

`monero_wallet_get_accounts()` returns `{"accounts":[...]}`.

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_accounts.out_json.json"
```

## Subaddress

| Field | Type | Description |
| --- | --- | --- |
| `accountIndex` | integer | account of the subaddress |
| `index` | integer | index in the account |
| `address` | string | address |
| `label` | string | label |
| `balance` | integer | balance, with the locked funds |
| `unlockedBalance` | integer | balance that can be spent |
| `numUnspentOutputs` | integer | outputs that are not spent |
| `numBlocksToUnlock` | integer | blocks until all the balance unlocks, `0` if it is unlocked |
| `isUsed` | boolean | it received funds |

Some calls give a few of these fields:

- `monero_wallet_get_address_index()` gives `accountIndex` and `index`.
- `monero_wallet_rpc_get_balances()` gives `balance` and `unlockedBalance`.
- `skip_balances` leaves the balances out on a wallet of a server.

`monero_wallet_get_subaddresses()` returns `{"subaddresses":[...]}`.

## Address book entry

| Field | Type | Description |
| --- | --- | --- |
| `index` | integer | index of the entry |
| `address` | string | address |
| `description` | string | description |
| `paymentId` | string | payment id |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_address_book_entries.out_json.json"
```

## Integrated address

| Field | Type | Description |
| --- | --- | --- |
| `standardAddress` | string | **always**. The address without the payment id |
| `paymentId` | string | **always**. The payment id |
| `integratedAddress` | string | **always**. The address with the payment id |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_integrated_address.out_json.json"
```

## Account tag

| Field | Type | Description |
| --- | --- | --- |
| `tag` | string | tag |
| `label` | string | label of the tag |
| `accountIndices` | integer[] | accounts that have the tag |

```json
--8<-- "docs/mkdocs/examples/monero_wallet_get_account_tags.out_json.json"
```
