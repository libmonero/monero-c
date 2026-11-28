# Daemon: node and network

[Data model](index.md)

Some results have `credits` and `topBlockHash`, the data of the RPC payment of monerod. They are marked as **RPC payment data**.

## Daemon info

| Field | Type | Description |
| --- | --- | --- |
| `version` | string | version of monerod, such as `"0.18.4.2-release"` |
| `networkType` | integer | `0` mainnet, `1` testnet, `2` stagenet. A regtest node gives `0` and `isRegtest` |
| `height` | integer | height of the chain |
| `heightWithoutBootstrap` | integer | height of the chain of the node itself |
| `targetHeight` | integer | height that the node syncs to, `0` when it is synced |
| `target` | integer | seconds between blocks |
| `difficultyLow`, `difficultyHigh` | integer | difficulty (128 bits) |
| `cumulativeDifficultyLow`, `cumulativeDifficultyHigh` | integer | cumulative difficulty (128 bits) |
| `numTxs` | integer | txs in the chain, without the miner txs |
| `numTxsPool` | integer | txs in the pool |
| `numAltBlocks` | integer | blocks of alternative chains |
| `blockSizeLimit`, `blockSizeMedian` | integer | the same as the weight fields, kept for old callers |
| `blockWeightLimit` | integer | maximum weight of a block |
| `blockWeightMedian` | integer | median weight of the last blocks |
| `numIncomingConnections`, `numOutgoingConnections` | integer | P2P connections |
| `numRpcConnections` | integer | RPC connections |
| `numOnlinePeers`, `numOfflinePeers` | integer | known peers, reachable and not |
| `startTimestamp` | integer | when the node started |
| `adjustedTimestamp` | integer | time that the node derives from the chain |
| `freeSpace` | integer | free disk space, in bytes |
| `databaseSize` | integer | size of the database, in bytes |
| `bootstrapDaemonAddress` | string | bootstrap daemon |
| `wasBootstrapEverUsed` | boolean | the bootstrap daemon was used |
| `isOffline` | boolean | the node is offline |
| `isSynchronized` | boolean | the node is synced |
| `isBusySyncing` | boolean | the node is adding blocks |
| `isRestricted` | boolean | the RPC is restricted |
| `isRegtest` | boolean | the node runs a regtest chain |
| `updateAvailable` | boolean | a newer version exists |
| `credits`, `topBlockHash` | integer, string | RPC payment data |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_info.out_json.json"
```

## Sync info

| Field | Type | Description |
| --- | --- | --- |
| `height` | integer | height of the node |
| `targetHeight` | integer | height that it syncs to, `0` when it is synced |
| `nextNeededPruningSeed` | integer | pruning seed that the node needs next |
| `overview` | string | the download queue, one character per span: `.` asked, `o` received, `m` received and next in line |
| `peers` | [Peer](#peer)[] | connected peers |
| `spans` | [Connection span](#connection-span)[] | spans of blocks that are being downloaded |
| `credits`, `topBlockHash` | integer, string | RPC payment data |

## Connection span

| Field | Type | Description |
| --- | --- | --- |
| `connectionId` | string | id of the connection |
| `remoteAddress` | string | address of the peer |
| `startHeight` | integer | height of the first block |
| `numBlocks` | integer | number of blocks |
| `size` | integer | bytes of the blocks |
| `rate` | integer | bytes per second |
| `speed` | integer | speed as a percentage of the fastest peer |

## Peer

| Field | Type | Description |
| --- | --- | --- |
| `id` | string | id of the node on the network |
| `address` | string | address and port |
| `host` | string | host |
| `port` | integer | P2P port |
| `rpcPort` | integer | RPC port |
| `rpcCreditsPerHash` | integer | RPC payment credits per hash |
| `isOnline` | boolean | the peer is online |
| `isIncoming` | boolean | the peer connected to the node |
| `isLocalIp` | boolean | the address is local |
| `isLocalHost` | boolean | the address is the host itself |
| `addressType` | integer | `0` invalid, `1` IPv4, `2` IPv6, `3` Tor, `4` I2P |
| `state` | string | state of the connection |
| `height` | integer | height of the peer |
| `pruningSeed` | integer | pruning seed of the peer |
| `lastSeenTimestamp` | integer | last activity |
| `liveTime` | integer | seconds that the connection has lasted |
| `avgDownload`, `avgUpload` | integer | average rates |
| `currentDownload`, `currentUpload` | integer | current rates |
| `numReceives`, `numSends` | integer | messages received and sent |
| `receiveIdleTime`, `sendIdleTime` | integer | seconds since the last data |
| `numSupportFlags` | integer | support flags |
| `hash` | string | hash of the peer |

## Network stats

| Field | Type | Description |
| --- | --- | --- |
| `startTime` | integer | when the count started |
| `totalPacketsIn`, `totalPacketsOut` | integer | packets |
| `totalBytesIn`, `totalBytesOut` | integer | bytes |
| `credits`, `topBlockHash` | integer, string | RPC payment data |

## Hard fork info

| Field | Type | Description |
| --- | --- | --- |
| `version` | integer | major block version of the fork |
| `isEnabled` | boolean | the fork is in force |
| `state` | integer | state of monerod: `0` likely forked, `1` update needed, `2` ready |
| `earliestHeight` | integer | height that the fork can start at |
| `threshold` | integer | percentage of votes that it needs |
| `numVotes` | integer | votes |
| `window` | integer | blocks that the votes are counted over |
| `voting` | integer | version that the node votes for |
| `credits`, `topBlockHash` | integer, string | RPC payment data |

## Ban

The result of `get_peer_ban()` and `get_peer_bans()`, and the input of `monero_daemon_set_peer_ban()` (one object) and `monero_daemon_set_peer_bans()` (an array).

| Field | Type | Description |
| --- | --- | --- |
| `host` | string | host to ban |
| `ip` | integer | IPv4 address as an integer |
| `isBanned` | boolean | ban or unban. `get_peer_bans()` leaves it out |
| `seconds` | integer | duration of the ban |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_peer_ban.out_json.json"
```

## Prune result

| Field | Type | Description |
| --- | --- | --- |
| `isPruned` | boolean | the chain is pruned |
| `pruningSeed` | integer | pruning seed, `0` if it is not pruned |

## Update results

`monero_daemon_check_for_update()`:

| Field | Type | Description |
| --- | --- | --- |
| `isUpdateAvailable` | boolean | there is an update |
| `version` | string | version of the update |
| `hash` | string | hash of the download |
| `autoUri` | string | address that monerod downloads from |
| `userUri` | string | address for the user |

`monero_daemon_download_update()` returns the same, and:

| Field | Type | Description |
| --- | --- | --- |
| `downloadPath` | string | where the file was saved |
