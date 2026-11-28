# Daemon: network

The peers of the node and their bans.

## Peers

::: monero_daemon_get_peers
    out_json: array of [Peer](data-model/daemon-network.md#peer)

::: monero_daemon_get_known_peers
    examples-of: monero_daemon_get_peers
    note: The example is of `monero_daemon_get_peers()`, which has the same shape.
    out_json: array of [Peer](data-model/daemon-network.md#peer)

::: monero_daemon_get_public_peers
    examples-of: monero_daemon_get_peers
    note: The example is of `monero_daemon_get_peers()`, which has the same shape.
    out_json: array of [Peer](data-model/daemon-network.md#peer)

::: monero_daemon_get_network_stats
    out_json: [Network stats](data-model/daemon-network.md#network-stats)

## Bans

::: monero_daemon_get_peer_bans
    out_json: array of [Ban](data-model/daemon-network.md#ban)

::: monero_daemon_get_peer_ban
    out_json: [Ban](data-model/daemon-network.md#ban)

::: monero_daemon_set_peer_ban
    ban_json: [Ban](data-model/daemon-network.md#ban)

::: monero_daemon_set_peer_bans
    bans_json: array of [Ban](data-model/daemon-network.md#ban)
