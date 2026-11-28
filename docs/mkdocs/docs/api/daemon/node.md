# Daemon: node

The state of the node.

## Connection and version

::: monero_daemon_get_rpc_connection
    out_json: [RPC connection](data-model/connection.md#rpc-connection)

::: monero_daemon_get_version
    out_json: [Version](data-model/connection.md#version)

## State

::: monero_daemon_get_info
    out_json: [Daemon info](data-model/daemon-network.md#daemon-info)

::: monero_daemon_get_sync_info
    note: The first example is of a synced node with no peers, the second of a node that has them. `spans` is there while blocks are being downloaded, see [connection span](data-model/daemon-network.md#connection-span).
    out_json: [Sync info](data-model/daemon-network.md#sync-info)

::: monero_daemon_get_hard_fork_info
    out_json: [Hard fork info](data-model/daemon-network.md#hard-fork-info)

## Maintenance

::: monero_daemon_prune_blockchain
    out_json: [Prune result](data-model/daemon-network.md#prune-result)

::: monero_daemon_check_for_update
    illustrative: out_json
    out_json: [Update check result](data-model/daemon-network.md#update-results)

::: monero_daemon_download_update
    illustrative: out_json
    out_json: [Update download result](data-model/daemon-network.md#update-results)
