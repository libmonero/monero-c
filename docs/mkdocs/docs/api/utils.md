# Utilities

Functions that need no daemon and no wallet.

## Addresses and payment URIs

::: monero_utils_get_integrated_address
    out_json: [Integrated address](data-model/wallet-accounts.md#integrated-address)

::: monero_utils_get_payment_uri
    tx_config_json: [Tx config](data-model/wallet-inputs.md#tx-config)

::: monero_utils_parse_payment_uri
    out_tx_config_json: [Tx config](data-model/wallet-inputs.md#tx-config)

## Binary conversions

::: monero_utils_json_to_binary
    json: any JSON object

::: monero_utils_binary_to_json
    out_json: the decoded response, with the names of monerod

::: monero_utils_binary_blocks_to_json
    no-example: out_json
    note: It decodes the response of `get_blocks_by_height.bin`, which is as big as the blocks that it holds, so there is no example.
    out_json: the decoded response

::: monero_utils_binary_blocks_fast_to_json
    no-example: out_json
    note: It decodes the response of `get_blocks.bin`, so there is no example.
    out_json: the decoded response
