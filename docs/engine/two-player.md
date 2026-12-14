# Two-player play

Two Game Boys playing head to head talk over a link cable, one byte each way at a time. Kirpich keeps
that conversation exactly as the game holds it — the handshake that decides which copy is the master,
every code, every wait — and carries the bytes between two copies of the game on the engine's link
(`<retropp/messages.h>`). This page covers the cable as the port runs it, and the setup screens that
take two copies from the title screen to the first piece of a round.

What exists today: the cable, the title screen's two-player Start, the music screen, the height screen,
the round's own screen, the bulk transfer that hands the slave the master's garbage and pieces, and the
preparation that ends at the round's start. Three things do not exist yet. Nothing in the game connects
two copies, so two-player play is reached only by the tests. The round itself (`TWO_PLAYER_GAME`) and the
screens after it are still unwritten states. And the opponent's field is not drawn beside the player's.

The bytes the protocol reads and writes are `MultiplayerState`'s
([`serial-multiplayer-state.md`](serial-multiplayer-state.md)). The behavioral specification — each
code, each state, each quirk, with `tetris.asm` lines — is
[`../contracts/serial-multiplayer-state.md`](../contracts/serial-multiplayer-state.md).

## Where it lives

| File | Holds |
|---|---|
| `include/kirpich/serial_code.h` | The wire codes beyond the two role codes: `kSerialMusicAck`, `kSerialStartGame`, the barrier codes, and the rest. |
| `src/state/link_state.h` | `LinkState`, the cable's own state — the shift register, whether the serial interrupt is enabled, the handshake's wait, the bulk transfer's step, and the bytes queued this tick — with `LinkByte`, `LinkByteKind` and `BulkStep`. A member of `GameContext` beside `multiplayer`. |
| `src/systems/serial_link.h` / `.cpp` | The exchange model: `onClockArrived`, `onShiftArrived`, `clockOut`, `startHandshake`, `linkBarrier`, `linkBeat`, `kHandshakeWaitTicks`. |
| `src/systems/link_transport.h` / `.cpp` | The four messages (`LinkMessage`, `ClockFrame`, `ShiftFrame`, `BoardFrame`, `PieceListFrame`), `linkMessages()`, and `LinkTransport`, which owns the engine's `net::Link`. |
| `src/systems/two_player_setup.h` / `.cpp` | The seven setup handlers, the bulk transfer's two arrivals, `attackRowHoleColumn`, `TwoPlayerWiring`, and `installTwoPlayerSetupHandlers`. |
| `src/systems/title_screens.cpp`, `src/systems/demo.cpp`, `src/systems/menu_screens.cpp` | The three other places the cable is touched: the title screen's poll and two-player Start, the demo's exit, and the one-player config screen turning the cable off. |
| `src/main.cpp` | The transport, and the link beat around the frame's dispatch. |
| `tests/test_serial_link.cpp`, `tests/test_two_player_setup.cpp`, `tests/test_link_transport.cpp` | The tests. |

## A transfer

The cable moves one byte each way per transfer, and the master starts every transfer. Here a transfer
is two messages:

- the master sends a **CLOCK** carrying the byte it shifts out;
- the other copy answers with a **SHIFT** carrying the byte its shift register held.

Each side then runs its serial interrupt on the byte it received. The shift register is
`LinkState::staged` — the byte the *other* side reads at the next transfer.

The slave's interrupt loads the register for the **next** transfer, after the reply has gone. So the
byte a master reads in one transfer is the slave's transmit byte as it stood when the previous transfer
ended. Every exchange in the protocol is written around this one-transfer lag:

```cpp
GameContext slave;
slave.multiplayer.role          = kirpich::SerialRole::SLAVE;
slave.multiplayer.protocolState = kirpich::SerialState::ACKNOWLEDGE;
slave.link.staged               = 7;  // what the master reads this transfer
slave.multiplayer.tx            = 9;  // what it reads next transfer

kirpich::systems::onClockArrived(slave, 3);
// slave.link.outgoing == { {SHIFT, 7} }
// slave.multiplayer.rx == 3, slave.link.staged == 9, transferCompleted == 1
```

```cpp
void onClockArrived(GameContext& game, std::uint8_t byte, bool thisCopyDialed = false);
void onShiftArrived(GameContext& game, std::uint8_t byte);
void clockOut(GameContext& game, std::uint8_t byte);  // stage `byte` and queue it as a CLOCK
```

### The interrupt's phases

`MultiplayerState::protocolState` picks what the interrupt does. Every phase ends with
`transferCompleted = 1` and the handshake's wait cleared.

| Phase | Master | Slave |
|---|---|---|
| `HANDSHAKE` | elects the role (below) | elects the role (below) |
| `RECEIVE` | `rx = byte` | `rx = byte` |
| `EXCHANGE` | `rx = byte` | `rx = byte`; `staged = tx`; `tx = kSerialConsumed` |
| `ACKNOWLEDGE` | `rx = byte` | `rx = byte`; `staged = tx` |

A copy with no role yet takes the slave's column.

`LinkState::serialEnabled` is the serial interrupt's enable. The one-player config screen
(`initConfigScreen`) turns it off. The boot and the soft reset turn it back on, and so does the end of
every frame in which `multiplayer.isMultiplayer` is set, which on the title screen is the cursor sitting
on two players (`linkBeat`). With it off, a CLOCK is
still answered with the register's byte, and nothing reads what arrived.

## The handshake

A copy at the title screen puts the SLAVE code (`$55`) in its register every frame. Two-player Start on
a copy that is not already the master calls `startHandshake`:

```cpp
void startHandshake(GameContext& game);
inline constexpr std::uint8_t kHandshakeWaitTicks = 60;  // about a second
```

It stages the MASTER code (`$29`) and, with a peer linked, sends it as a CLOCK and starts the wait. In
the `HANDSHAKE` phase the interrupt elects the role, and only at the title screen: the copy that receives
`$29` becomes the slave, and the copy that receives `$55` becomes the master. Any other byte leaves the
role alone. A copy on its way to the title screen ignores the byte. A copy anywhere else goes to the
title screen, because a byte arriving away from it means the other copy has gone back to its own.

On the next frame the title screen's poll sees the completed transfer. With a role elected, both copies
go to the music screen. With none, the cursor goes back to one player.

**Nobody there.** With no peer linked, `startHandshake` completes the transfer at once with nothing
read. With a peer that never answers, `linkBeat` counts the wait down and completes it the same way after
`kHandshakeWaitTicks`. Either way the poll resets the cursor, as a Game Boy with nothing on the cable
does.

**Both press Start at once.** Each copy clocks `$29` and receives the other's. On a cable both would read
MASTER, both would become the slave, and they would wait on each other for good. Here the tie is broken
by which copy opened the link. A copy still waiting for its own answer that receives a CLOCK yields if it
was dialed: it answers SLAVE, becomes the slave and completes its transfer. The copy that dialed ignores
the CLOCK and stands as master. The host passes `LinkTransport::dialed()` as `thisCopyDialed`.

**The demo.** A copy in its attract demo puts zero in its register every frame. Leaving the demo on Start
sends `kSerialDemoExit` (`$33`) as a CLOCK, and the other copy, if it is in its demo too, follows it back
to the title screen.

## The link beat

The protocol meets the link at two calls around the frame's dispatch, in `src/main.cpp`'s `simTick`:

```cpp
transport.drain(game);
dispatcher.tick(game, held);
kirpich::systems::linkBeat(game);
transport.send(game);
```

Arrivals go in before the dispatch. A transfer that completes during one frame is seen by the next
frame's handler. In a round that is when the game itself takes it: the serial interrupt is held off
while a frame's game logic runs and let through in the wait for the next frame. The handlers
poll `transferCompleted` everywhere, so a reply a tick late stretches an exchange and breaks nothing.

```cpp
void linkBeat(GameContext& game);
```

`linkBeat` first turns the serial interrupt back on if the two-player flag is set, as the end of the
game's frame does. Then it is the master's once-a-frame send: with `sendPending` set and the role MASTER it clocks `tx`
out and clears the request. Then it counts the handshake's wait down. The slave sets `sendPending` in a
few places too; only the master acts on it.

No handler reads or writes the link. They read `transferCompleted`, `rx` and `tx` as the game does, and
the transport carries what `LinkState::outgoing` and the bulk transfer queue.

## The messages and the transport

| Message | Struct | Fields | On the wire |
|---|---|---|---|
| `LinkMessage::CLOCK` | `ClockFrame` | `byte` | 4 bytes |
| `LinkMessage::SHIFT` | `ShiftFrame` | `byte` | 4 bytes |
| `LinkMessage::BOARD` | `BoardFrame` | `cells`, 100 bytes: ten rows of ten, top row first | 103 bytes |
| `LinkMessage::PIECE_LIST` | `PieceListFrame` | `pieces`, 256 piece bytes in play order | 259 bytes |

Each frame is the engine's three-byte header and then the fields (see the engine's `messages.md`).
`linkMessages()` answers the map with these four rows.

```cpp
class LinkTransport {
public:
    LinkTransport();  // a link that speaks linkMessages(), with nothing open
    [[nodiscard]] retropp::net::Status openInProcess(std::string_view pair, bool asDialer);
    void drain(GameContext& game);
    void send(GameContext& game);
    [[nodiscard]] bool dialed() const noexcept;
};
```

`drain` reads all four messages and applies them in the order the peer sent them, by each arrival's
`sequence`: a CLOCK to `onClockArrived`, a SHIFT to `onShiftArrived`, a BOARD to `onBoardArrived`, a
PIECE_LIST to `onPieceListArrived`. It sets `LinkState::linked` from whether peer 0 is connected.

`send` sends `LinkState::outgoing` in order, then the garbage block if `sendBoard` is set and the piece
list if `sendList` is, and clears all three. With no peer connected nothing goes and the queue is still
cleared. A message missing from the map is a programming error and asserts.

`dialed()` is the `asDialer` the link was opened with, and decides the tie-break above. The in-process
pair is how the tests run the real link with no network:

```cpp
kirpich::systems::LinkTransport first;
kirpich::systems::LinkTransport second;
(void)first.openInProcess("two copies", /*asDialer=*/true);
(void)second.openInProcess("two copies", /*asDialer=*/false);
```

The link moves bytes on a thread of its own, so a test waits for an arrival with a deadline. A
`LinkTransport` holds the engine's `Link`, which is neither copied nor moved, so it is neither either.

## The barrier

```cpp
[[nodiscard]] bool linkBarrier(GameContext& game, std::uint8_t slaveCode, std::uint8_t masterCode);
```

Both copies call it at the same point and continue only when it answers true; until then the handler
returns and tries again next frame. With no completed transfer it answers false. On one it clears the
flag, and then:

- the master, having read `slaveCode`, sends `masterCode` and answers true; having read anything else,
  it sends `kSerialBarrierRetry` (`$02`) and answers false;
- the slave, having read `masterCode`, answers true; having read anything else, it puts `slaveCode` in
  its transmit byte, which its interrupt stages on the master's next clock, and answers false.

The master always crosses first. The round's start uses `kBarrierRoundStartSlave` / `kBarrierRoundStartMaster`
(`$44` / `$20`). The other two pairs belong to the round's end and the rematch.

## The setup screens

`installTwoPlayerSetupHandlers(dispatcher, wiring)` puts seven handlers in their slots.
`TwoPlayerWiring` carries the two byte sources the master needs: `draw`, the piece randomizer, and
`garbageFold`, the garbage fill's pick. The host passes the same two a one-player round uses, so they
read the one divider:

```cpp
kirpich::systems::installTwoPlayerSetupHandlers(
    dispatcher, kirpich::systems::TwoPlayerWiring{
                    .draw        = drawPiece,
                    .garbageFold = [&garbageFold] { return garbageFold(); },
                });
```

| State | Handler | What the player sees, and what it leaves |
|---|---|---|
| `INIT_2P_MUSIC_SELECTION` | `initTwoPlayerMusicSelection` | The config screen's music box, the game-type cursor hidden. Protocol at `ACKNOWLEDGE`, register and transmit byte zeroed, the received-garbage pipeline and the wipe cleared, the sound driver reinitialized. |
| `SELECT_2P_MUSIC` | `selectTwoPlayerMusic` | The master moves the music cursor; the slave's follows. The master sends its music byte on each completed transfer, then `kSerialMusicChosen` once A or Start is pressed. The slave answers `kSerialMusicAck` every time. Both leave for the height screen on the confirm. |
| `INIT_2P_DIFFICULTY` | `initTwoPlayerDifficulty` | The master draws three pieces it throws away and the round's 256. Both show the difficulty backdrop, empty the field, request a send and build the attack row of ten bricks. A first round goes on to the music, the two faces, both height cursors and a cleared tally. |
| `SELECT_2P_HEIGHT` | `selectTwoPlayerHeight` | Each side walks its own cursor over two rows of three heights and sees the other's move. The master's height is `marioStartHeight`, the slave's `luigiStartHeight`. The master's Start sends `kSerialStartGame`, and the transfer that carries it starts the round on both, the master laying its starting garbage on the way. |
| `INIT_2P_GAME` | `initTwoPlayerRound` | The round's screen in both maps, the PAUSE label in the second, thirty lines, level 1, this side's face and starting height, Type B. Protocol at `RECEIVE`. |
| `INIT_2P_GAME_2` | `twoPlayerBulkTransfer` | The bulk transfer, below. The screen does not change. |
| `PREPARE_GARBAGE` | `prepareTwoPlayerRound` | The field is revealed row by row. At the reveal's fifth step: the height gauge's eighteen objects, parked off screen, and the attack row's hole. When the reveal ends: the round-start barrier, then the protocol at `EXCHANGE`, the piece sprites, the music, and `TWO_PLAYER_GAME`. |

**The music screen's first exchange.** The slave's first completed transfer is the handshake's, which
carried no music. The slave reads whatever its receive byte held, so its music byte is outside the four
choices for one exchange. `positionMusicTypeSprite` and `switchMusic` do nothing with such a byte, and
the master's next byte corrects it.

**A rematch skips the height screen.** With `subsequentRound` set, the difficulty init stops after the
attack row and goes to the round start: the master lays its garbage, and both copies run the whole round
init in the same tick. The second round starts at once, with the first round's heights and music, a
cleared field, and a piece list the master has just drawn fresh. The faces, the height cursors, the music
call and the tally clear are first-round only.

### The bulk transfer

`twoPlayerBulkTransfer` takes one step a tick, kept in `LinkState::bulk`:

| Step | Master | Slave |
|---|---|---|
| `NONE` | clocks MASTER | stages SLAVE |
| `SYNC_BOARD` | on reading SLAVE, sets `sendBoard`; on anything else, clocks MASTER again | on reading MASTER, goes on |
| `BOARD` | (the block went out at the end of the last tick) moves its own block by its height; clocks MASTER | waits for the block; `onBoardArrived` places it by its height and stages SLAVE |
| `SYNC_LIST` | on reading SLAVE, sets `sendList` | on reading MASTER, goes on |
| `LIST` | (the list went out) clocks `kSerialBulkDone` | waits for the list; `onPieceListArrived` takes it and stages `kSerialBulkDoneAck` |
| `SYNC_DONE` | on reading `kSerialBulkDoneAck`, finishes; otherwise clocks again | on reading `kSerialBulkDone`, finishes |

Finishing restores the floor row under the field (board row 18, solid block `$80`), puts the first two
entries of the piece list in the active and preview slots, leaves `numPiecesPlayed` at 2, sets the wipe
counter to 2 so the reveal starts, sets the protocol to `ACKNOWLEDGE`, and moves to `PREPARE_GARBAGE`.

Both boards start from one fill, the master's, and both copies play one piece sequence, the master's
256. Nothing has to match between the two copies' randomizers.

**Where the block lands.** The master sends board rows 8–17, the rows its starting garbage fills
(`roundStartBlock`). Each side places the block by its own starting height: its ten rows go to board rows
`18 - 2 * height` through `27 - 2 * height`, and rows 8 through `17 - 2 * height` are emptied. So
`2 * height` rows show above the floor and the rest wait below it, where an attack raises them later. At
height 5 the block stays where the fill put it.

**The attack row's hole.** `attackRowHoleColumn(pieceList[255])` names the empty cell of the row every
incoming attack is built from. The byte is counted down to zero across the ten cells, wrapping every ten,
and the hole is where the count ends: 1 is column 0, 10 is column 9, 11 is column 0, and 0 counts all
256. Both copies hold the same list, so both punch the same hole.

## Gotchas

- **Nothing opens a link in the game yet.** The host holds a `LinkTransport` with nothing open, so
  `linked` stays false and two-player Start always finds nobody.
- **The one-player config screen turns the cable off until the two-player flag is set again.** Moving
  the title screen's cursor to two players sets it, and `linkBeat` turns the interrupt back on at the end
  of that frame. In between, a copy answers the other copy's clocks and reads nothing they carry.
- **Thirty lines and level 1 are the game's own.** A two-player round ignores the levels chosen for one
  player.
- **`LinkState::outgoing` holds four bytes.** No tick queues more; one that did would be a protocol error,
  and the vector asserts.
- **`roundStartBlock` reads the board when the transport sends.** The master sets `sendBoard` one tick
  and moves its own block the next, so the block that goes out is the one the fill laid.

## Where to change things

| To change | Edit |
|---|---|
| A code on the wire | `include/kirpich/serial_code.h` — both copies must agree |
| How long a handshake waits for an answer | `kHandshakeWaitTicks` in `src/systems/serial_link.h` |
| Which copy wins a simultaneous Start | the yield at the top of `onClockArrived` in `src/systems/serial_link.cpp` |
| Which rows the starting garbage comes from, or where it lands | `kBlockTopRow` and `placeRoundStartGarbage` in `src/systems/two_player_setup.cpp` |
| The attack row's hole | `attackRowHoleColumn` in the same file |
| A two-player round's lines, level, or panel cells | the constants at the top of the same file |
| The gauge's objects | `kGaugeFirstObject` and the three beside it in the same file |
| What the link carries, or how a message crosses | `linkMessages()` and the frame structs in `src/systems/link_transport.h` |
| Where the link meets the frame | the four calls around `dispatcher.tick` in `src/main.cpp` |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^SerialLink\.|^TwoPlayerSetup\.|^LinkTransport\.'
```

`test_serial_link.cpp` and `test_two_player_setup.cpp` are device-free: two `GameContext`s stand for
two Game Boys and the tests hand each side's queued bytes to the other. `test_link_transport.cpp` and
the arrival-order test run the real link over the engine's in-process pair.
