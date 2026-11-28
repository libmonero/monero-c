# RPC connection

A connection to a daemon or to a wallet RPC server, and the raw requests through it.

## Connection

::: monero_rpc_connection_create
    connection_json: [RPC connection](data-model/connection.md#rpc-connection)

::: monero_rpc_connection_serialize
    out_json: [RPC connection](data-model/connection.md#rpc-connection)

## Raw requests

::: monero_rpc_connection_send_json_request
    note: The example calls `get_block_header_by_height` of monerod.
    params_json: the parameters of the request, as the server names them
    out_json: the `result` of the response, as the server writes it

::: monero_rpc_connection_send_path_request
    note: The example calls the path `get_transactions` of monerod.
    params_json: the parameters of the request, as the server names them
    out_json: the response, as the server writes it

::: monero_rpc_connection_send_binary_request
    note: The example calls `get_o_indexes.bin`. The response is binary, see [binary conversions](api/utils.md#binary-conversions).
    params_json: the parameters of the request, as the server names them
