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

The browser and native clients send player state at 15 Hz. The server publishes
accepted player snapshots at 20 Hz when at least two players are in the room.
The server validates each movement sample against the last accepted position,
elapsed time, the selected movement mode, and short-lived server-issued dash or
knockback allowances. Samples outside those limits are rejected. A `stateAck`
message returns the server-accepted position and derived velocity; a rejected
sample includes the latest authoritative position for client correction.

This is a server-validated movement foundation, not yet full input-driven
server simulation: the server still receives client-reported positions rather
than simulating movement from input commands.

### Server-to-client messages

- `welcome`: assigned player ID, player identity, spawn, world metadata,
  palette, initial block list, and current remote players.
- `players`: periodic player position/rotation/animation snapshots.
- `playerJoined` and `playerLeft`: room membership changes.
- `blockSet`, `blockRemoved`, and `blocks`: world edit notifications.
- `worldMeta`: world metadata updates.
- `chat`: chat or system message.
- `stateAck`: accepted/rejected movement result, authoritative position,
  normalized rotation, animation value, and server-derived velocity when accepted.
- `error`: join, permission, or server error.

## Native integration implemented

- IXWebSocket 11.4.6 provides asynchronous WebSocket transport.
- Unexpected disconnects and failed connection attempts retry automatically
  with exponential backoff from 1 second up to a 15-second cap. These values
  are configured in milliseconds, matching the IXWebSocket API.
- A successful reconnect automatically repeats the room join using the same
  endpoint and display name. The new welcome snapshot replaces the prior map
  and rebuilds collision data; the remote-player roster is cleared and rebuilt
  from the fresh welcome payload.
- Blockyard application close codes in the 4000-4999 range are treated as
  terminal room errors instead of being retried forever (including room full,
  world not found, and unpublished-world responses).
- Deployed endpoints require `wss://`; plain `ws://` is accepted only for
  explicitly enabled localhost development.
- TLS uses system certificate roots and hostname verification.
- The native client joins public rooms with a display name.
- The game thread polls a bounded, thread-safe event queue; socket callbacks do
  not mutate renderer or gameplay state.
- The native client sends local player state at 15 Hz and applies the server's
  authoritative correction when a movement sample is rejected.
- Protocol parsing recognizes `stateAck`; protocol tests cover accepted-state
  fields and rejected-position correction payloads.
- The welcome snapshot replaces the local starter map with the server's block
  list, world baseplate settings, and assigned spawn point.
- `blockSet`, `blockRemoved`, and batched `blocks` events update
  the native render map and rebuild the collision world on the game thread.
- Server block coordinates are converted from integer cell coordinates to
  centered 1×1×1 native parts; `spawn`, `kill`, and `checkpoint`
  special cells map to the corresponding native gameplay types.
- Native player dimensions, movement speed, gravity, jump impulse, and world
  bounds are aligned with the browser client's world-unit constants so player
  state messages use the same coordinate scale.
- Welcome payloads are bounded at 2 MiB to accommodate large world snapshots.
- Welcome, player-join, player-leave, and periodic player snapshots update the
  native remote-player list.
- Remote player placeholders are rendered with render-frame interpolation,
  shortest-path yaw smoothing, and teleport/respawn snapping.
- Native room chat opens with Enter, accepts a bounded single-line message,
  and displays recent player messages plus server-generated join/leave notices.
- Incoming chat text is sanitized for display and the local history is capped;
  socket callbacks continue to communicate with the game thread through the
  bounded event queue.
- Protocol tests cover server chat broadcasts, system notices, the native chat
  serializer, and rejection of oversized or control-character chat input.

## Current limitations

1. The native client does not yet send the optional Studio `creatorKey`;
   private Studio drafts are therefore not joinable.
2. There is no native login or credential storage. Public Blockyard rooms
   currently use a display-name join and do not require the website's session
   cookie.
3. Movement is bounded and server-validated, but the server does not yet run
   full input-driven character physics or collision simulation.
4. The client does not yet provide a manual reconnect button or a configurable
   retry policy. End-to-end reconnect testing against a live backend remains
   necessary, including service restarts and temporary network loss.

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
validation enabled. Server-side movement limits reduce teleporting and
implausible speed changes, but they are not a substitute for full authoritative
physics simulation.


## Player identity and duplicate display names (A1.6)

The client accepts an optional `userId` string in the `welcome` payload and
each player object in `welcome.players`, `players.list`, and
`playerJoined.player`. This must be an opaque, stable, server-issued account
identifier (1–64 ASCII letters, digits, hyphens, underscores, periods, or
colons). Do not send a username, email address, or other personal information
as this value.

The numeric `id` remains the room-session player ID used for live room
membership and movement snapshots. It is not a persistent account identifier.
When a stable `userId` is available, the client carries it with the player
presentation data and uses it to disambiguate duplicate display names. When it
is absent or malformed, the client falls back to a room-session label and does
not claim cross-reconnect identity continuity.

The client cannot create or verify a persistent identity on its own. The
backend must authenticate the account, issue the same opaque `userId` on
subsequent connections, and bind it to the room-session `id`. Until that
backend contract is implemented, older servers remain compatible but will
provide only session-scoped identity.


## Authoritative roster reconciliation (A1.7)

The native shared session treats each well-formed `players.list` message as a
complete room-membership snapshot. It builds a replacement roster off to the
side and swaps it in only when every entry is structurally valid and each
room-session player ID is unique. A malformed or duplicate-ID snapshot is
ignored, preserving the last known-good roster.

A valid snapshot removes players that are no longer present and updates
positions for players that remain. Display name, color, reported platform,
and a previously known stable opaque identity are retained when a periodic
position snapshot omits those optional fields. The local room-session ID is
excluded from the remote roster.

`playerJoined` upserts a validated player record and `playerLeft` removes
only a numeric room-session ID. Malformed leave events are ignored. The
renderer already consumes the current roster every frame and prunes remote
interpolation state for IDs no longer present, so an open Players panel and
remote visuals reflect session changes without reopening the panel.

These are client-side reconciliation guarantees. The server remains
responsible for authenticating accounts, assigning room-session IDs, and
broadcasting complete, correctly ordered membership snapshots and events.
The client does not independently verify server honesty or provide transport
authentication beyond the existing secure WebSocket connection.


## Connection reliability and reconnect state (A1.8)

The Windows/shared runtime exposes concise connection states: `Joining`,
`Connected`, `Reconnecting` (including retry count and estimated wait when
provided by the transport), and `Disconnected`. Detailed terminal-close
reasons are retained as system chat notices instead of replacing the stable
status label.

When the transport reports a restored connection, the session sends the
original room join request again. Until a fresh `welcome` arrives, chat and
room-state transmission remain disabled and the previous remote roster is
cleared. The welcome snapshot is rebuilt into a new roster; the local player
ID and duplicate remote room IDs are ignored, preventing duplicate roster rows
after reconnects.

Native IXWebSocket and Android OkHttp adapters already implement automatic
retries with exponential delays capped at 15 seconds. This milestone adds
shared-session regression coverage for reconnect state transitions, room
rejoining, roster reset/rebuild, terminal disconnects, and duplicate IDs in a
welcome snapshot. Retry attempts are not capped by this delay policy; terminal
application close codes remain non-retryable.

The client can only rejoin a public room using its current display-name join
flow. Persistent authenticated account restoration is a backend/authentication
prerequisite and is not claimed by this client milestone.


## Player fall recovery and respawn (A1.9)

The shared physics runtime respawns a player who falls below the existing
world kill plane, and retains the current checkpoint as the respawn location.
Respawn resets vertical velocity, grounded state, facing direction, and
teleport-pad lock. The simulation ends the current physics step on death so
held movement input cannot immediately carry the new character away from the
spawn point.

When connected to a room, the session immediately publishes the respawn
position with idle movement state instead of waiting for the next regular
15 Hz position update. The initial spawn is taken from the server's validated
welcome payload; checkpoints update the local respawn point as the player
reaches them. The client still relies on the server to validate accepted
movement and does not claim that client-side respawn is authoritative.
