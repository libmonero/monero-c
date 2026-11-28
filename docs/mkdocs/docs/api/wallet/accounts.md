# Wallet: accounts and addresses

Accounts, subaddresses, the address book and integrated addresses.

## Accounts

::: monero_wallet_get_accounts
    out_json: `{"accounts":[...]}` of [Account](data-model/wallet-accounts.md#account)

::: monero_wallet_get_account
    out_json: [Account](data-model/wallet-accounts.md#account)

::: monero_wallet_create_account
    out_json: [Account](data-model/wallet-accounts.md#account)

::: monero_wallet_get_account_tags
    note: Only a wallet of a server has tags. The example is from one.
    out_json: array of [Account tag](data-model/wallet-accounts.md#account-tag)

## Subaddresses

::: monero_wallet_get_subaddresses
    out_json: `{"subaddresses":[...]}` of [Subaddress](data-model/wallet-accounts.md#subaddress)

::: monero_wallet_get_subaddress
    note: A full wallet does not implement it. The example is from a wallet of a server.
    out_json: [Subaddress](data-model/wallet-accounts.md#subaddress)

::: monero_wallet_create_subaddress
    out_json: [Subaddress](data-model/wallet-accounts.md#subaddress)

::: monero_wallet_get_address_index
    out_json: [Subaddress](data-model/wallet-accounts.md#subaddress)

## Integrated addresses

::: monero_wallet_get_integrated_address
    out_json: [Integrated address](data-model/wallet-accounts.md#integrated-address)

::: monero_wallet_decode_integrated_address
    out_json: [Integrated address](data-model/wallet-accounts.md#integrated-address)

## Address book

::: monero_wallet_get_address_book_entries
    out_json: `{"entries":[...]}` of [Address book entry](data-model/wallet-accounts.md#address-book-entry)
