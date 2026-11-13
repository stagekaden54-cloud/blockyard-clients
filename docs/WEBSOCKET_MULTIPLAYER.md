# Native WebSocket Multiplayer

## Goal

Connect the native C++ client to the existing Blockyard map-host protocol. The first online milestone reuses the website backend; it does not introduce Steamworks, a second game server, or a new wire protocol.

## Existing server contract

Endpoint:

- `wss://<Blockyard-host>/ws/map/<gameId>`
- Public room is the default. The server also accepts its existing private-room query parameters.
- Authentication currently uses the website's HttpOnly `session` cookie. A native client must obtain a session through the official login flow over HTTPS; it must not ask users to paste credentials or session tokens into source code, commit them, or log them.

Client messages:

- Input: `{"t":"input","seq":1,"dx":0.0,"dz":1.0,"jump":false}`
- Chat: `{"t":"chat","text":"Hello"}`
- Reset: `{"t":"reset"}`

Server messages:

- `welcome`: assigned player ID, map metadata, simulation step, room details.
- `roster`: player identities and avatar appearance.
- `state`: authoritative local-player state plus the room's remote-player positions.
- `event`: coin, death, and finish events.
- `parts`: server-side map-part changes.
- `chat`, `notice`, and `error`.

The server currently accepts at most 80 messages per second per connection and expects movement input at its fixed simulation cadence. The native client should send only input intent, never claimed positions, coins, wins, or permissions.

## Client architecture

1. Keep the current C++ physics module for local prediction and responsive controls.
2. Add a transport adapter that owns the WebSocket connection on a background receive thread.
3. Pass received JSON messages through a bounded, thread-safe queue to the game thread.
4. Send sequenced input intent at the server's expected fixed step.
5. Reconcile the local predicted player with the server's `you` state; interpolate other players from the `players` array.
6. Handle disconnects, room-full responses, stale sessions, reconnects, and shutdown cleanly.
7. Use TLS (`wss://`) for deployed servers. Never disable certificate validation in production.

## Authentication boundary

The current browser backend authenticates the WebSocket upgrade from the `session` cookie. The native client needs a proper native sign-in flow that calls the existing HTTPS login endpoint, handles the existing optional two-step login response, stores the session only in the platform's protected credential storage, and sends the cookie only to the matching Blockyard origin. Do not add a permanent API secret to the executable and do not expose session values in logs or command-line arguments.

## Scope of this milestone

This branch establishes the native-client integration plan and preserves compatibility with the existing server protocol. The transport, native sign-in, map download, authoritative state reconciliation, remote-player rendering, and live end-to-end testing must be completed and verified before this is described as playable online multiplayer.
