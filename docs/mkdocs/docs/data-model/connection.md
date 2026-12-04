# Connection

[Data model](index.md)

## RPC connection

A connection to a daemon or to a wallet RPC server. It is the input of `monero_rpc_connection_create()`, of `monero_wallet_rpc_set_daemon_connection()` and of the `server` of a [wallet config](wallet-inputs.md#wallet-config), and the functions that give a connection return it.

| Field | Type | Description |
| --- | --- | --- |
| `uri` | string | address of the server, such as `http://127.0.0.1:18081` |
| `username` | string | user of the RPC login |
| `password` | string | password of the RPC login. It is in the output too |
| `proxyUri` | string | proxy to connect through |
| `zmqUri` | string | ZMQ address of the daemon |
| `priority` | integer | priority of the connection. **Always** in the output |
| `timeoutMs` | integer | timeout of a request, in milliseconds. 3 minutes if unset |
| `sslVerify` | boolean | verify the TLS certificate and the host name of `https`, `true` if unset. **Always** in the output |
| `responseTime` | integer | duration of the last check, in milliseconds. Output only |
| `isOnline` | boolean | whether the last check reached the server. Output only |
| `isAuthenticated` | boolean | whether the last check could log in. Output only |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_rpc_connection.out_json.json"
```

## SSL options

The input `ssl_options_json` of `monero_wallet_rpc_set_daemon_connection()`. It is for the connection of the server to its daemon.

| Field | Type | Description |
| --- | --- | --- |
| `sslPrivateKeyPath` | string | file of the private key of the client, on the server |
| `sslCertificatePath` | string | file of the certificate of the client, on the server |
| `sslCaFile` | string | file of the certificate authorities to trust, on the server |
| `sslAllowedFingerprints` | string[] | fingerprints of the certificates to accept |
| `sslAllowAnyCert` | boolean | accept any certificate |

## Version

| Field | Type | Description |
| --- | --- | --- |
| `number` | integer | `(major << 16) + minor` of the RPC version |
| `isRelease` | boolean | whether the software is a tagged release |

```json
--8<-- "docs/mkdocs/examples/monero_daemon_get_version.out_json.json"
```
