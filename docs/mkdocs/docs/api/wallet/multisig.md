# Wallet: multisig

The key exchange and the signatures of a multisig wallet.

## Key exchange

::: monero_wallet_get_multisig_info
    out_json: [Multisig info](data-model/wallet-results.md#multisig-info)

::: monero_wallet_exchange_multisig_keys
    out_json: [Multisig init result](data-model/wallet-results.md#multisig-init-result)

## Signing

::: monero_wallet_describe_multisig_tx_set
    out_json: [Tx set](data-model/wallet-transactions.md#tx-set)

::: monero_wallet_sign_multisig_tx_hex
    out_json: [Multisig sign result](data-model/wallet-results.md#multisig-sign-result)

::: monero_wallet_submit_multisig_tx_hex
    out_json: array of tx hashes
