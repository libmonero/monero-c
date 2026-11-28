# Wallet: keys and proofs

Key images, payment and reserve proofs, signed messages.

## Key images

::: monero_wallet_export_key_images
    out_json: [Key image export result](data-model/wallet-results.md#key-image-export-result)

::: monero_wallet_import_key_images
    key_images_json: array of [Key image](data-model/daemon-transactions.md#key-image)
    out_json: [Key image import result](data-model/wallet-results.md#key-image-import-result)

::: monero_wallet_get_new_key_images_from_last_import
    illustrative: out_json
    out_json: array of [Key image](data-model/daemon-transactions.md#key-image)

## Proofs and signatures

::: monero_wallet_check_tx_key
    out_json: [Tx check](data-model/wallet-results.md#tx-check)

::: monero_wallet_check_tx_proof
    out_json: [Tx check](data-model/wallet-results.md#tx-check)

::: monero_wallet_check_reserve_proof
    out_json: [Reserve check](data-model/wallet-results.md#reserve-check)

::: monero_wallet_verify_message
    out_json: [Message signature result](data-model/wallet-results.md#message-signature-result)
