# Native WebSocket Multiplayer

## Verified backend contract

The native client targets the existing Blockyard Node.js `ws` server. The
server's WebSocket endpoint is:

```text
wss://<host>/ws?world=<worldId>
```

This is not the older proposed `/ws/map/<gameId>` route. The server uses JSON
objects with a `type` discriminator, not a `t` field.

### Client-to-server messages

- Join: `{"type":"join","name":"Builder"}`
- Player state: `{"type":"state","pos":{"x":0,"y":2,"z":0},"rotY":0,"anim":0,"fly":0}`
- Chat: `{"type":"chat","text":"Hello"}`

The browser client sends player state at 15 Hz. The server publishes player
snapshots at 20 Hz when at least two players are in the room. The server accepts
client-reported positions; movement is not currently server-authoritative or
validated against the native physics simulation.

### Server-to-client messages

- `welcome`: assigned player ID, player identity, spawn, world metadata,
  palette, initial block list, and current remote players.
- `players`: periodic player position/rotation/animation snapshots.
- `playerJoined` and `playerLeft`: room membership changes.
- `blockSet`, `blockRemoved`, and `blocks`: world edit notifications.
- `worldMeta`: world metadata updates.
- `chat`: chat or system message.
- `error`: join, permission, or server error.

## Native integration implemented

- IXWebSocket 11.4.6 provides asynchronous WebSocket transport.
- Deployed endpoints require `wss://`; plain `ws://` is accepted only for
  explicitly enabled localhost development.
- TLS uses system certificate roots and hostname verification.
- The native client joins public rooms with a display name.
- The game thread polls a bounded, thread-safe event queue; socket callbacks do
  not mutate renderer or gameplay state.
- The native client sends local player state at 15 Hz.
- Welcome, player-join, player-leave, and periodic player snapshots update the
  native remote-player list.
- Remote player placeholders and a connection/remote-player status line are
  rendered by the Windows client.
- Protocol tests cover the backend's actual `type` messages and native
  `join`, `state`, and `chat` serializers.

## Current limitations

1. The native client still loads its local JSON map. It does not yet download
   the server's `welcome.blocks` or apply live block-edit notifications.
2. The native client does not send the browser's optional Studio
   `creatorKey`; private Studio drafts are therefore not joinable.
3. There is no native login or credential storage. Public Blockyard rooms
   currently use a display-name join and do not require the website's session
   cookie.
4. Remote-player positions are currently rendered directly from snapshots;
   interpolation and reconciliation are not implemented.
5. Native chat display/input, graceful room-level UX for all close codes, and
   end-to-end testing against the deployed backend remain to be completed.

## Running the native client

Pass the exact WebSocket endpoint and a display name:

```powershell
blockyard-windows.exe --endpoint "wss://your-host/ws?world=starter-yard" --name "Builder"
```

For local development only:

```powershell
blockyard-windows.exe --endpoint "ws://localhost:3000/ws?world=starter-yard" --name "Builder" --allow-insecure-localhost
```

Without `--endpoint`, the client runs in offline mode. The endpoint must be
the Blockyard backend origin, not the website's static asset URL if those are
hosted separately.

## Security boundary

Never embed permanent API secrets in the executable. Do not put passwords,
session cookies, or creator keys in source code or command-line arguments.
Production connections must use `wss://` with certificate and hostname
validation enabled. The server currently trusts client-reported movement
positions, so this transport integration must not be described as an
anti-cheat or authoritative movement implementation.
