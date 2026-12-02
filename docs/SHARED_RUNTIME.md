# Shared Client Runtime

## Purpose

The shared runtime is the platform-independent layer used by Blockyard's
native clients. It owns simulation and room state while leaving application
startup, native input, graphics presentation, and concrete network transport
to each platform.

The first extraction keeps the Windows application's behavior while creating
a stable integration boundary for the planned Android client.

## Runtime responsibilities

`blockyard::GameSession` owns:

- The active Blockyard map and collision-world representation.
- The local player and fixed-step physics accumulator.
- Server welcome/map snapshot loading and live block updates.
- Remote-player membership and movement snapshots.
- Rejected-movement correction from server acknowledgements.
- Room connection state, join/rejoin handling, and chat history.
- Periodic local player-state publication.

A platform calls `GameSession::update(deltaSeconds, input)` once per frame,
then reads the map, local player, remote-player snapshots, chat messages, and
network status to render its UI.

## Platform input contract

`blockyard::InputState` is independent of keyboard, touch, or controller APIs:

- `directionX` and `directionZ`: horizontal movement in the range -1 to 1.
- `jumpPressed`: one-frame jump request; the runtime holds it until the next
  fixed simulation step.
- `gameplayEnabled`: set false while a text field, pause screen, or other UI
  should consume input instead of the game.

The Windows application currently maps WASD and Space into this structure.
Android will map its virtual joystick and jump button into the same contract.

## Network transport contract

`blockyard::network::Transport` exposes the operations required by the
runtime: send join, player state and chat messages; poll typed network events;
and report the connection state.

The existing `blockyard::network::Client` implements this interface using
IXWebSocket. The shared runtime does not include IXWebSocket headers or call
socket-library APIs. Android can therefore implement the same interface with
an Android-native WebSocket adapter and preserve the existing Blockyard JSON
message types.

Platform adapters own connection establishment and shutdown. The runtime
receives a transport by reference and does not own its lifetime; the adapter
must outlive its `GameSession`.

## Build and test boundaries

The `blockyard-runtime` CMake target links only the portable gameplay, map,
and protocol modules. It does not link raylib, Win32, or IXWebSocket.

The shared runtime test target uses a fake transport to verify:

- Platform-neutral player input and fixed-step updates.
- UI input blocking.
- Room join and welcome snapshot processing.
- Remote-player snapshot loading.
- Server movement rejection reconciliation.
- Chat and live map-block event handling.

The Windows renderer and socket adapter remain platform-specific. Android
application scaffolding, touch UI, Android graphics integration, and APK
packaging are subsequent milestones, not claims of this extraction.
