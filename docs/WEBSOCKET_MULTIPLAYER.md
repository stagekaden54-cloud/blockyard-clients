# Native WebSocket Multiplayer

## Goal

Connect the native C++ client to the existing Blockyard map-host protocol. The
native client reuses the website backend and its server-authoritative simulation;
it does not introduce a second game server or a new wire protocol.

## Existing server contract

Endpoint:

- `wss://<Blockyard-host>/ws/map/<gameId>`
- Public room is the default. The server also accepts its existing private-room query parameters.
- Authentication currently uses the website's HttpOnly `session` cookie.

Client messages:

- Input: `{"t":"input","seq":1,"dx":0.0,"dz":1.0,"jump":false}`
- Chat: `{"t":"chat","text":"Hello"}`
- Reset: `{"t":"reset"}`

Server messages:

- `welcome`: assigned player ID, map metadata, simulation step and room details.
- `roster`: player identities and avatar appearance.
- `state`: authoritative local-player state and remote-player positions.
- `event`: coin, death and finish events.
- `parts`: server-side map-part changes.
- `chat`, `notice` and `error`.

The client sends input intent only. It must never send claimed positions, coins,
wins or permissions. The server currently accepts at most 80 messages per
second per connection; the game loop must send at the server's fixed cadence.

## Implemented in the native networking foundation

- IXWebSocket 11.4.6 provides asynchronous WebSocket transport.
- Deployed endpoints require `wss://`; plain `ws://` is accepted only for
  explicitly enabled localhost development.
- TLS uses system certificate roots and hostname verification. Certificate
  validation must not be disabled in production.
- Optional session-cookie forwarding is supported for an already acquired
  session. The cookie is never logged and is rejected for malformed values.
- A 10-second handshake timeout and 20-second ping interval are configured.
- Automatic reconnect uses a bounded retry backoff.
- Incoming text frames are parsed into typed message categories. Malformed,
  binary and oversized messages are rejected.
- Network callbacks publish events through a bounded, thread-safe queue so the
  game thread can poll events without sharing renderer state with the network
  thread.
- Input, chat and reset messages are serialized by dedicated protocol helpers.
  Movement values are checked for finiteness and clamped to the server's
  expected -1..1 input range.

## Remaining work

1. Implement native sign-in against the existing HTTPS login flow, including
   its optional two-step response, and store sessions using protected OS
   credential storage. The current cookie option is only a transport handoff;
   it is not an authentication implementation.
2. Download and validate map data from the existing Blockyard API.
3. Send sequenced input at the server's simulation cadence.
4. Reconcile the predicted local player with the server's authoritative
   `you` state and interpolate remote players.
5. Handle room-full responses, stale sessions, reconnects and shutdown in the
   game UI.
6. Add integration tests against a controlled local WebSocket test server and
   verify the live backend contract before calling multiplayer playable.

## Security boundary

Never embed permanent API secrets in the executable. Never ask users to paste
passwords or session cookies into source code, command-line arguments or logs.
A native login flow must send credentials only to the configured Blockyard
HTTPS origin, and the session cookie must only be forwarded to that same
origin over TLS. The current transport accepts a caller-supplied cookie value
but does not obtain, refresh or persist it.
