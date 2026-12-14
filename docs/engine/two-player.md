# Two-player play

Two Game Boys playing head to head talk over a link cable, one byte each way at a time. Kirpich keeps that conversation exactly as the game holds it — the handshake that decides which copy is the master, every code, every wait — and carries the bytes between two copies of the game on the engine's link (`<retropp/messages.h>`). This page covers the cable as the port runs it, the setup screens that take two copies from the title screen to the first piece of a round, the round itself, the victory and defeat screens and the rematch, how two-player play is recorded, and what happens when the other copy leaves.

Two things do not exist yet. Nothing in the game connects two copies, so two-player play is reached only by the tests. And the opponent's field is not drawn beside the player's; the height gauge beside the field is the only picture of the other side.

The bytes the protocol reads and writes are `MultiplayerState`'s ([`serial-multiplayer-state.md`](serial-multiplayer-state.md)). The behavioral specification — each code, each state, each quirk, with `tetris.asm` lines — is [`../contracts/serial-multiplayer-state.md`](../contracts/serial-multiplayer-state.md).

## Where it lives

| File | Holds |
|---|---|
| `include/kirpich/serial_code.h` | The wire codes beyond the two role codes and the two end-of-round codes: `kSerialMusicAck`, `kSerialStartGame`, `kSerialPauseToggle`, `kSerialConsumed`, `kAttackFlag`, the three barrier pairs, and the rest. |
| `src/state/link_state.h` | `LinkState`, the cable's own state — the shift register, whether the serial interrupt is enabled, the handshake's wait, the bulk transfer's step, the bytes queued this tick, and the three whole-message flags — with `LinkByte`, `LinkByteKind` and `BulkStep`. A member of `GameContext` beside `multiplayer`. |
| `src/systems/serial_link.h` / `.cpp` | The exchange model: `onClockArrived`, `onShiftArrived`, `clockOut`, `startHandshake`, `linkBarrier`, `linkBeat`, `kHandshakeWaitTicks`. |
| `src/systems/link_transport.h` / `.cpp` | The six messages (`LinkMessage`, `ClockFrame`, `ShiftFrame`, `BoardFrame`, `PieceListFrame`, `RulesFrame`, `LeftFrame`), `linkMessages()`, and `LinkTransport`, which owns the engine's `net::Link`. |
| `src/systems/two_player_setup.h` / `.cpp` | The seven setup handlers, the bulk transfer's two arrivals, the heart rule's arrival (`onRulesArrived`), `attackRowHoleColumn`, `TwoPlayerWiring`, `MusicQuery`, and `installTwoPlayerSetupHandlers`. |
| `src/systems/two_player_round.h` / `.cpp` | The round: `twoPlayerGame` and its four helpers, the gauge's constants, `kDangerHeight`, `kMatchWonTally`, `copyObjects`, and `installTwoPlayerRoundHandler`. |
| `src/systems/two_player_victory.h` / `.cpp` | The round's end, the victory and defeat screens, the rematch, and `installTwoPlayerVictoryHandlers`. |
| `src/systems/link_notice.h` / `.cpp` | The other copy leaving: `peerLeft`, the notice's handler `linkNotice`, `LinkNoticeWiring`, and `installLinkNotice`. |
| `src/render/screens/link_notice/` | The notice's screen: `LinkNotice`, `linkNoticeShown`, the `WarningIcon` component, and `layout.h`. The icon's art is in `src/render/glyph_extras.h`. |
| `src/systems/gameplay.h` / `.cpp` | The pause shared with one-player play (`handleStartSelect`, `handlePausedMultiplayer`) and the two-player pause word (`printTwoPlayerPause`, `eraseTwoPlayerPause`). |
| `src/systems/stats.h` / `.cpp`, `src/state/stats_state.h`, `src/state/stats_persistence.h` / `.cpp` | The two-player recording, its tables and the `stats-2p` document ([`statistics.md`](statistics.md)). |
| `src/systems/title_screens.cpp`, `src/systems/demo.cpp`, `src/systems/menu_screens.cpp` | The three other places the cable is touched: the title screen's poll and two-player Start, the demo's exit, and the one-player config screen turning the cable off. |
| `src/main.cpp` | The transport, the link beat around the frame's dispatch, the reset's announcement, the installers, and the notice's frame. |
| `tests/test_serial_link.cpp`, `tests/test_two_player_setup.cpp`, `tests/test_two_player_round.cpp`, `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp`, `tests/test_link_notice.cpp`, `tests/test_stats_two_player.cpp`, `tests/test_link_transport.cpp`, `tests/two_player_test_support.h` | The tests, and the two-copy harness most of them share. |

## A transfer

The cable moves one byte each way per transfer, and the master starts every transfer. Here a transfer is two messages:

- the master sends a **CLOCK** carrying the byte it shifts out;
- the other copy answers with a **SHIFT** carrying the byte its shift register held.

Each side then runs its serial interrupt on the byte it received. The shift register is `LinkState::staged` — the byte the *other* side reads at the next transfer.

The slave's interrupt loads the register for the **next** transfer, after the reply has gone. So the byte a master reads in one transfer is the slave's transmit byte as it stood when the previous transfer ended. Every exchange in the protocol is written around this one-transfer lag:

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

`MultiplayerState::protocolState` picks what the interrupt does. Every phase ends with `transferCompleted = 1` and the handshake's wait cleared.

| Phase | Master | Slave |
|---|---|---|
| `HANDSHAKE` | elects the role (below) | elects the role (below) |
| `RECEIVE` | `rx = byte` | `rx = byte` |
| `EXCHANGE` | `rx = byte` | `rx = byte`; `staged = tx`; `tx = kSerialConsumed` |
| `ACKNOWLEDGE` | `rx = byte` | `rx = byte`; `staged = tx` |

A copy with no role yet takes the slave's column.

`LinkState::serialEnabled` is the serial interrupt's enable. The one-player config screen (`initConfigScreen`) turns it off. The boot and the soft reset turn it back on, and so does the end of every frame in which `multiplayer.isMultiplayer` is set, which on the title screen is the cursor sitting on two players (`linkBeat`). With it off, a CLOCK is still answered with the register's byte, and nothing reads what arrived.

## The handshake

A copy at the title screen puts the SLAVE code (`$55`) in its register every frame. Two-player Start on a copy that is not already the master calls `startHandshake`:

```cpp
void startHandshake(GameContext& game);
inline constexpr std::uint8_t kHandshakeWaitTicks = 60;  // about a second
```

It stages the MASTER code (`$29`) and, with a peer linked, sends it as a CLOCK and starts the wait. In the `HANDSHAKE` phase the interrupt elects the role, and only at the title screen: the copy that receives `$29` becomes the slave, and the copy that receives `$55` becomes the master. Any other byte leaves the role alone. A copy on its way to the title screen ignores the byte, and so does a copy showing the dropped-link notice. A copy anywhere else goes to the title screen, because a byte arriving away from it means the other copy has gone back to its own.

On the next frame the title screen's poll sees the completed transfer. With a role elected, both copies go to the music screen. With none, the cursor goes back to one player.

**Nobody there.** With no peer linked, `startHandshake` completes the transfer at once with nothing read. With a peer that never answers, `linkBeat` counts the wait down and completes it the same way after `kHandshakeWaitTicks`. Either way the poll resets the cursor, as a Game Boy with nothing on the cable does.

**Both press Start at once.** Each copy clocks `$29` and receives the other's. On a cable both would read MASTER, both would become the slave, and they would wait on each other for good. Here the tie is broken by which copy opened the link. A copy still waiting for its own answer that receives a CLOCK yields if it was dialed: it answers SLAVE, becomes the slave and completes its transfer. The copy that dialed ignores the CLOCK and stands as master. The host passes `LinkTransport::dialed()` as `thisCopyDialed`.

**The demo.** A copy in its attract demo puts zero in its register every frame. Leaving the demo on Start sends `kSerialDemoExit` (`$33`) as a CLOCK, and the other copy, if it is in its demo too, follows it back to the title screen.

## The link beat

The protocol meets the link at two calls around the frame's dispatch, in `src/main.cpp`'s `simTick`:

```cpp
transport.drain(game);
dispatcher.tick(game, held);
kirpich::systems::linkBeat(game);
transport.send(game);
```

Arrivals go in before the dispatch. A transfer that completes during one frame is seen by the next frame's handler. In a round that is when the game itself takes it: the serial interrupt is held off while a frame's game logic runs and let through in the wait for the next frame. The handlers poll `transferCompleted` everywhere, so a reply a tick late stretches an exchange and breaks nothing.

```cpp
void linkBeat(GameContext& game);
```

`linkBeat` first turns the serial interrupt back on if the two-player flag is set, as the end of the game's frame does. Then it is the master's once-a-frame send: with `sendPending` set and the role MASTER it clocks `tx` out and clears the request. Then it counts the handshake's wait down. The slave sets `sendPending` in a few places too; only the master acts on it.

No handler reads or writes the link. They read `transferCompleted`, `rx` and `tx` as the game does, and the transport carries what `LinkState::outgoing` and the three message flags queue.

## The messages and the transport

| Message | Struct | Fields | On the wire |
|---|---|---|---|
| `LinkMessage::CLOCK` | `ClockFrame` | `byte` | 4 bytes |
| `LinkMessage::SHIFT` | `ShiftFrame` | `byte` | 4 bytes |
| `LinkMessage::BOARD` | `BoardFrame` | `cells`, 100 bytes: ten rows of ten, top row first | 103 bytes |
| `LinkMessage::PIECE_LIST` | `PieceListFrame` | `pieces`, 256 piece bytes in play order | 259 bytes |
| `LinkMessage::RULES` | `RulesFrame` | `heart`, the round's heart rule (`GameFlowState::twoPlayerHeart`) | 4 bytes |
| `LinkMessage::LEFT` | `LeftFrame` | `reason`, `kLeftByReset` | 4 bytes |

Each frame is the engine's three-byte header and then the fields (see the engine's `messages.md`). `linkMessages()` answers the map with these six rows.

```cpp
class LinkTransport {
public:
    explicit LinkTransport(LinkNoticeWiring wiring = {});  // a link that speaks linkMessages(), nothing open
    [[nodiscard]] retropp::net::Status openInProcess(std::string_view pair, bool asDialer);
    void drain(GameContext& game);
    void send(GameContext& game);
    void announceLeaving();
    [[nodiscard]] bool dialed() const noexcept;
};
```

`drain` sets `LinkState::linked` from whether peer 0 is connected, then reads all six messages and applies them in the order the peer sent them, by each arrival's `sequence`: a CLOCK to `onClockArrived`, a SHIFT to `onShiftArrived`, a BOARD to `onBoardArrived`, a PIECE_LIST to `onPieceListArrived`, a RULES to `onRulesArrived`, and a LEFT to `peerLeft`. Last, a peer that was connected at the previous `drain` and is not now has left, and `peerLeft` runs. The first `drain` that sees a peer connected is what arms that.

`send` sends `LinkState::outgoing` in order, then the garbage block if `sendBoard` is set, the piece list if `sendList` is and the heart rule if `sendRules` is, and clears all four. A send the link refuses — no peer, or a peer whose outgoing bytes are full — sends nothing. A message missing from the map is a programming error and asserts.

`announceLeaving` sends a LEFT at once, outside the tick's queue, when a peer is connected. The host's reset calls it before it resets (see [A dropped link](#a-dropped-link)).

`dialed()` is the `asDialer` the link was opened with, and decides the tie-break above. The in-process pair is how the tests run the real link with no network:

```cpp
kirpich::systems::LinkTransport first;
kirpich::systems::LinkTransport second;
(void)first.openInProcess("two copies", /*asDialer=*/true);
(void)second.openInProcess("two copies", /*asDialer=*/false);
```

The link moves bytes on a thread of its own, so a test waits for an arrival with a deadline. A `LinkTransport` holds the engine's `Link`, which is neither copied nor moved, so it is neither either.

## The barrier

```cpp
[[nodiscard]] bool linkBarrier(GameContext& game, std::uint8_t slaveCode, std::uint8_t masterCode);
```

Both copies call it at the same point and continue only when it answers true; until then the handler returns and tries again next frame. With no completed transfer it answers false. On one it clears the flag, and then:

- the master, having read `slaveCode`, sends `masterCode` and answers true; having read anything else, it sends `kSerialBarrierRetry` (`$02`) and answers false;
- the slave, having read `masterCode`, answers true; having read anything else, it puts `slaveCode` in its transmit byte, which its interrupt stages on the master's next clock, and answers false.

The master always crosses first. There are three barriers, each a pair of codes, slave's then master's: the round's start (`kBarrierRoundStartSlave` / `kBarrierRoundStartMaster`, `$44` / `$20`), the round's end (`kBarrierRoundEndSlave` / `kBarrierRoundEndMaster`, `$34` / `$43`), and the rematch (`kBarrierRematchSlave` / `kBarrierRematchMaster`, `$27` / `$79`).

## The setup screens

`installTwoPlayerSetupHandlers(dispatcher, wiring)` puts seven handlers in their slots. One `TwoPlayerWiring` serves the setup and the round:

```cpp
using MusicQuery = std::function<std::optional<MusicId>()>;

struct TwoPlayerWiring {
    std::function<std::uint8_t()> draw;         // the piece randomizer, which the master's list is drawn from
    std::function<std::uint8_t()> garbageFold;  // the garbage fill's pick, which lays the master's garbage
    NowNanos      now{};           // the clock a round is timed against
    MusicQuery    currentMusic{};  // the song the driver is playing, for the danger music
    SoftResetHook softReset{};     // the Start+Select+B+A chord
};
```

The host passes the same ones a one-player round uses, so the byte sources read the one divider and the round is timed by the one clock:

```cpp
const kirpich::systems::TwoPlayerWiring twoPlayerWiring{
    .draw         = drawPiece,
    .garbageFold  = [&garbageFold] { return garbageFold(); },
    .now          = nowNanos,
    .currentMusic = [&sound] { return sound.currentMusic(); },
    .softReset    = reset,
};
kirpich::systems::installTwoPlayerSetupHandlers(dispatcher, twoPlayerWiring);
kirpich::systems::installTwoPlayerRoundHandler(dispatcher, twoPlayerWiring);
kirpich::systems::installTwoPlayerVictoryHandlers(dispatcher);
```

An unset `now` records every round at a length of zero; an unset `currentMusic` answers no song; an unset `softReset` does nothing.

| State | Handler | What the player sees, and what it leaves |
|---|---|---|
| `INIT_2P_MUSIC_SELECTION` | `initTwoPlayerMusicSelection` | The config screen's music box, the game-type cursor hidden. Protocol at `ACKNOWLEDGE`, register and transmit byte zeroed, the received-garbage pipeline and the wipe cleared, the sound driver reinitialized. |
| `SELECT_2P_MUSIC` | `selectTwoPlayerMusic` | The master moves the music cursor; the slave's follows. The master sends its music byte on each completed transfer, then `kSerialMusicChosen` once A or Start is pressed. The slave answers `kSerialMusicAck` every time. Both leave for the height screen on the confirm. |
| `INIT_2P_DIFFICULTY` | `initTwoPlayerDifficulty` | The master draws three pieces it throws away and the round's 256. Both show the difficulty backdrop, empty the field, request a send and build the attack row of ten bricks. A first round goes on to the music, the two faces, both height cursors and a cleared tally. |
| `SELECT_2P_HEIGHT` | `selectTwoPlayerHeight` | Each side walks its own cursor over two rows of three heights and sees the other's move. The master's height is `marioStartHeight`, the slave's `luigiStartHeight`. The master's Start sends `kSerialStartGame`, and the transfer that carries it starts the round on both, the master laying its starting garbage on the way. |
| `INIT_2P_GAME` | `initTwoPlayerRound` | The round's screen in both maps, the PAUSE label in the second, thirty lines, level 1, this side's face and starting height, Type B. The master sets the round's heart rule and asks for it to be sent; both take the gravity from it. Protocol at `RECEIVE`. |
| `INIT_2P_GAME_2` | `twoPlayerBulkTransfer` | The bulk transfer, below. The screen does not change. |
| `PREPARE_GARBAGE` | `prepareTwoPlayerRound` | The field is revealed row by row. At the reveal's fifth step: the height gauge's eighteen objects, parked off screen, and the attack row's hole. When the reveal ends: the round-start barrier, then the protocol at `EXCHANGE`, the piece sprites, the music, and `TWO_PLAYER_GAME`. |

**The music screen's first exchange.** The slave's first completed transfer is the handshake's, which carried no music. The slave reads whatever its receive byte held, so its music byte is outside the four choices for one exchange. `positionMusicTypeSprite` and `switchMusic` do nothing with such a byte, and the master's next byte corrects it.

**A rematch skips the height screen.** With `subsequentRound` set, the difficulty init stops after the attack row and goes to the round start: the master lays its garbage, and both copies run the whole round init in the same tick. The next round starts at once, with the first round's heights and music, a cleared field, and a piece list the master has just drawn fresh. The faces, the height cursors, the music call and the tally clear are first-round only.

### The bulk transfer

`twoPlayerBulkTransfer(game, now)` takes one step a tick, kept in `LinkState::bulk`:

| Step | Master | Slave |
|---|---|---|
| `NONE` | clocks MASTER | stages SLAVE |
| `SYNC_BOARD` | on reading SLAVE, sets `sendBoard`; on anything else, clocks MASTER again | on reading MASTER, goes on |
| `BOARD` | (the block went out at the end of the last tick) moves its own block by its height; clocks MASTER | waits for the block; `onBoardArrived` places it by its height and stages SLAVE |
| `SYNC_LIST` | on reading SLAVE, sets `sendList` | on reading MASTER, goes on |
| `LIST` | (the list went out) clocks `kSerialBulkDone` | waits for the list; `onPieceListArrived` takes it and stages `kSerialBulkDoneAck` |
| `SYNC_DONE` | on reading `kSerialBulkDoneAck`, finishes; otherwise clocks again | on reading `kSerialBulkDone`, finishes |

Finishing restores the floor row under the field (board row 18, solid block `$80`), puts the first two entries of the piece list in the active and preview slots, leaves `numPiecesPlayed` at 2, sets the wipe counter to 2 so the reveal starts, sets the protocol to `ACKNOWLEDGE`, starts recording the round (`beginTwoPlayerRound`, timed by `now`), and moves to `PREPARE_GARBAGE`.

Both boards start from one fill, the master's, and both copies play one piece sequence, the master's 256. Nothing has to match between the two copies' randomizers.

**Where the block lands.** The master sends board rows 8–17, the rows its starting garbage fills (`roundStartBlock`). Each side places the block by its own starting height: its ten rows go to board rows `18 - 2 * height` through `27 - 2 * height`, and rows 8 through `17 - 2 * height` are emptied. So `2 * height` rows show above the floor and the rest wait below it, where an attack raises them later. At height 5 the block stays where the fill put it.

**The attack row's hole.** `attackRowHoleColumn(pieceList[255])` names the empty cell of the row every incoming attack is built from. The byte is counted down to zero across the ten cells, wrapping every ten, and the hole is where the count ends: 1 is column 0, 10 is column 9, 11 is column 0, and 0 counts all 256. Both copies hold the same list, so both punch the same hole.

## The round

`installTwoPlayerRoundHandler(dispatcher, wiring)` puts `twoPlayerGame` in `TWO_PLAYER_GAME`'s slot. One frame of two-player play, in this order:

1. Object 39 is written as a heart at `y = 0`. The game writes it every frame; at `y = 0` it is above the screen and nothing shows it.
2. `handleStartSelect` — the reset chord ends the frame, and the master's Start pauses or unpauses.
3. `handlePausedMultiplayer` — a paused frame ends here.
4. The piece moves, drops, the rows are scanned, the piece locks and the cleared rows close up: the one-player frame's steps, without its score award and its demo hooks. A two-player round earns no score.
5. `measureStackHeight` — this side's stack height, and the danger music.
6. The end tests. This side's thirty lines done (`linesGoalReached`, set by the line clear's wipe end) sends `$77`, stores `WE_WON` and goes to `TWO_PLAYER_END_JINGLE`. A top-out this frame (the lock left the state at `INIT_GAME_OVER`, so the curtain is already on its way) sends `$AA` and stores `WE_LOST`. Either one closes the round's recording, clears the garbage pipeline, and has the master ask for a send.
7. `readRoundStatus` — what the other side sent — and then `applyReceivedGarbage`.

The end codes are `RoundOutcome`'s two values read as bytes, with the meaning inverted: a side that finished its lines sends `$77`, which is `WE_LOST`'s byte, and stores `WE_WON`. The contract records why.

### The stack and the danger music

```cpp
void measureStackHeight(GameContext& game, const MusicQuery& currentMusic);
inline constexpr std::uint8_t kDangerHeight = 12;
```

The height is 18 less the first field row, from the top, with anything in it, and 0 for an empty field. It goes into `outgoingStatus`, the byte this side sends every exchange. At `kDangerHeight` or more the danger music is cued, unless it is already playing or the game-over buzzer is about to sound; below it, danger music that is playing gives way to the chosen music (`switchMusic`).

### The status byte

Every exchange each side sends `outgoingStatus` and reads the other's. `readRoundStatus(game, nowNanos)` does nothing without a completed transfer; with one, it clears the flag and reads the byte by value:

| Byte read | What it does |
|---|---|
| `$AA` | The other side topped out: this side has won — `WE_WON`, `TWO_PLAYER_END_JINGLE`, the gauge full, the round's recording closed. Having topped out itself, the round is drawn instead (`winDoesNotCount`). |
| `$77` | The other side finished its lines: this side has lost — `WE_LOST`, and `INIT_GAME_OVER` for its own curtain, which closes its recording. Having finished too, the round is drawn instead. |
| `kSerialPauseToggle` (`$94`) | The master is paused (`pauseFromLink`, below). |
| `0` | The gauge empties. |
| `1`–`18` | The gauge shows that height. |
| `19`–`$7F` | Nothing. |
| `kAttackFlag \| rows` | An attack. Under five rows it is staged in `garbageRowsReceived`, and this exchange sends no attack of this side's own — that waits for the next one. Five rows or more is ignored. |

Then the send. A pending attack of this side's own (`garbageRowsToSend`, from its last clear) becomes the status byte, `kAttackFlag | rows`; the received byte is marked `kSerialConsumed`; the status byte goes into `tx`; and the master asks for a send. The status byte stays what it was until the next measure, so the attack goes out once and the height follows it.

### The gauge

The gauge beside the field is the other side's stack: eighteen objects from entry `kGaugeFirstObject` (12), one per field row. The first `h` are raised from the bottom, at `y = kGaugeTopY - kGaugeStep * i` (`$98`, 8 apart), and the rest are parked at `kGaugeParkedY` (`$F0`). The round's preparation builds them; the exchange only moves their `y`.

### An attack, from clear to field

1. This side clears rows; the line clear sets `garbageRowsToSend` (one row for a double, two for a triple, four for a tetris).
2. The next exchange composes it into the status byte and sends it.
3. The other side reads it and stages it in `garbageRowsReceived`; `applyReceivedGarbage` moves it to `garbageRowsPending` the same frame.
4. The next piece to spawn there sets bit 7 of `garbageRowsPending`.
5. `applyReceivedGarbage` sees the bit: the field's rows 1–17 move up that many rows, the bottom rows become the attack row with its hole, the wipe restarts at step 2 to redraw the field, and the wipe's end skips the line print and the spawn. At the wipe's eighth step the attack's sweep sound plays.

```cpp
void applyReceivedGarbage(GameContext& game);
```

The rows that leave the top are gone. Row 0 is never copied from, so its own blocks are gone too once an attack arrives.

### The pause

Only the master's Start pauses and unpauses. Pausing saves `rx` and `tx`, pauses the music, and prints PAUSE (`printTwoPlayerPause`) in row 7, columns 14–18 of the map in play — the panel's blank strip between the height and the lines. Two-player play never switches to the paused screen the one-player pause shows.

While paused, the master sends `kSerialPauseToggle` every frame (`handlePausedMultiplayer`). The slave reads it in `readRoundStatus` and pauses (`pauseFromLink`): the music pauses, its `tx` is saved and zeroed, PAUSE is printed, and the received byte is left as the pause byte, which keeps `handlePausedMultiplayer` paused on the frames after. The first frame the slave reads anything else, it unpauses. Unpausing, on either copy, restores the two bytes, resumes the music and erases the word (`eraseTwoPlayerPause`).

```cpp
void printTwoPlayerPause(BackgroundMap& map);
void eraseTwoPlayerPause(BackgroundMap& map);
[[nodiscard]] bool handlePausedMultiplayer(GameContext& game, const NowNanos& now = {});
```

A opens the settings screen from a two-player pause as it does from a one-player one. The other copy's exchange is polled, the slave answers the master's clocks from its register whatever screen is up, and the round resumes where it was.

## The round's end and the match

`installTwoPlayerVictoryHandlers(dispatcher)` puts six handlers in their slots.

| State | Handler | What it does |
|---|---|---|
| `TWO_PLAYER_END_JINGLE` | `twoPlayerRoundEnd` | Once `timer1` runs out: the protocol at `ACKNOWLEDGE`; a round both sides ended the same way in the same exchange — this side topped out and read the other's `$AA`, or finished its lines and read the other's `$77` — is marked as not counting; the round-end barrier. Through it, the outcome is recorded, and the copy goes to `INIT_2P_VICTORY` if it won and `INIT_2P_DEFEAT` if not, with `timer1` at 40 and the screen's beat count (`coarseCountdown`) at 29. |
| `INIT_2P_VICTORY` | `initTwoPlayerVictory` | Once `timer1` runs out: this side's tally up unless the round does not count, the screen drawn, the winner's three sprites (Mario's on the master, Luigi's on the slave), the crying loser hidden for a round that does not count, and the round music — or the match music when the tally is five. |
| `INIT_2P_DEFEAT` | `initTwoPlayerDefeat` | The same for a loss: the other side's tally, the loser's two sprites, the small winner hidden for a round that does not count. |
| `TWO_PLAYER_VICTORY` | `twoPlayerVictoryScreen` | The victory screen's animation, until it is left. |
| `TWO_PLAYER_DEFEAT` | `twoPlayerDefeatScreen` | The defeat screen's animation, until it is left. |
| `INIT_2P_GAME_3` | `twoPlayerRematch` | Once `timer1` runs out: the objects cleared, the not-counting mark cleared, the rematch barrier. Through it, the sound driver is reinitialized and the copy goes to `INIT_2P_DIFFICULTY` — with `subsequentRound` set below a tally of five, so the next round starts at once; at five the match is recorded and a new one starts from the height screen. |

The wait before the barrier is the round's own: a side that finished its lines waits the 100 frames of the stage-clear music the line clear started, and a side that topped out waits for its curtain.

### The screen

Victory and defeat are one screen, drawn into the first background map in the link-cable art (`TileSheet::MULTIPLAYER_BURAN`): the map cleared (`clearFirstBackgroundMap`), the top banner in rows 0–3 and the bottom banner in rows 12–17. The banners carry MARIO at the top and LUIGI at the bottom; the master writes them the other way round, so on every copy this side's own name is at the bottom.

Each side's rounds are stamps along its banner — this side's from row 15, column 7, the other side's from row 1, column 7, each stamp two by two tiles and the next three columns along. A side stamps the other side's face for each round it took: the master's own stamps are Luigi's face (tiles from `$8F`), the slave's are Mario's (from `$93`).

The match is first to four wins, shown as five. Unless the round does not count, the screen promotes a tally of four to five; a side at five has four stamps and its NAME WINS! over the middle of the screen (row 5, column 5), underlined with the gauge's bar tile.

### The animations

Every 25 frames is a beat, and each beat counts `coarseCountdown` down by one.

- **Victory.** The big winner jumps: both halves' `y` toggle between `$50` and `$60`, and their frame flips. The small loser cries, its frame flipping every 15 frames. At a tally of five, from beat 7 the loser sinks two pixels a frame until it is below the ground, then a small cloud of crash smoke stands where it went, with the sinking sound; at beat 6 the smoke goes.
- **Defeat.** The small winner jumps between `$60` and `$68`; the big loser cries. At a tally of five, from beat 7 the loser sinks four pixels a frame and is hidden once below the ground; at beat 6 a large cloud of smoke stands where it went, with the sinking sound; at beat 5 it goes.

**PUSH START** shows on the jump's high half, nine objects from entry 24, and only on the master, because only the master's Start leaves — and never once a tally is five.

### Leaving the screen

The master leaves on Start, or, at a tally of five, when `coarseCountdown` reaches zero; it sends `kSerialStartGame` as it goes. The slave leaves when it reads `kSerialStartGame`, checking its received byte every frame. Leaving goes to `INIT_2P_GAME_3` and sets `transferCompleted` to that state's byte (`$1F`) — a non-zero value where a clear was meant, which the rematch barrier's first frame reads as a completed transfer.

## Heart in two-player

The master's heart setting governs the round. `initTwoPlayerRound` on the master sets `GameFlowState::twoPlayerHeart` from it (1 for heart gravity, 0 otherwise) and sets `LinkState::sendRules`, so the RULES message goes out at the end of that tick — before the bulk transfer's first sync, so it reaches the slave while the transfer runs. `onRulesArrived` on the slave takes the rule and recomputes the gravity; nothing has moved yet, so the change cannot be seen. Both copies take `framesPerDrop` from `twoPlayerHeart`, and both record the round under the same heart flag. The slave's own heart setting plays no part. A two-player round has no level-up and prints no level, so nothing else reads the rule.

## Recording

A two-player round is recorded on both copies, into tables of its own (see [`statistics.md`](statistics.md)):

- `beginTwoPlayerRound` opens the round when the bulk transfer finishes, in this side's own start height's slice of `StatsState::twoPlayer`, or `twoPlayerHeart` under a heart rule, and opens the match block on the match's first round. It arms no achievement round, so a two-player top-out raises no round-end check.
- The round's drops, pieces and clears go to that slice's `play` counts through the calls every round uses. It is closed where play stops: this side's lines done, its top-out (`initGameOver`), or the other side's top-out read in `readRoundStatus`.
- `recordGarbageSent` and `recordGarbageReceived` count each attack, at the compose and at the apply.
- `recordTwoPlayerOutcome` counts the round's result at the round-end barrier.
- `recordMatchEnd` counts a match a side won, at the rematch barrier; `recordMatchAbandoned` counts one that ended early — the host's reset, the host's exit, or a dropped link.
- `recordLinkDropped` counts the other copy leaving.

The tables persist in the `stats-2p` save document. The statistics screen shows them on its `2p` row, a branch of pages read by start height, and the All Time pages count two-player play as a fourth mode under their `players` and `heart` rows ([`statistics.md`](statistics.md#the-screens)).

## A dropped link

The other copy can leave in two ways, and both arrive through `LinkTransport::drain`. The connection falls when the other copy closes or the network between them fails. A reset does not drop the connection — the link outlives the game state — so the host's reset closure calls `announceLeaving()` before it resets, and the other copy receives a LEFT. Either way the transport calls `peerLeft`:

```cpp
struct LinkNoticeWiring {
    NowNanos now{};  // the clock an abandoned round is closed against
};
void peerLeft(GameContext& game, const LinkNoticeWiring& wiring = {});
```

| Where this copy is | What `peerLeft` does |
|---|---|
| On the notice already | Nothing. |
| No role elected, or the title or copyright screens | Counts the drop and returns the protocol to boot. Nothing is shown, and the title screen's cursor stays where it was. |
| Anywhere else — the setup screens, a round, the result screens | Counts the drop, closes the round and abandons the match (each does nothing when none is open), returns the protocol to boot, clears the pause, stops the music, and goes to `LINK_DROPPED`. |

Returning the protocol to boot clears `MultiplayerState` and the cable's protocol fields — `staged`, the handshake wait, the bulk step, the three message flags and the queued bytes — and keeps `LinkState::linked` and `serialEnabled`, which describe the cable rather than the conversation. The link stays open, so the two copies can start another match from their title screens.

`LINK_DROPPED` is the notice: a warning icon and CONNECTION DROPPED on the plain backdrop. Confirm or Start goes to `INIT_TITLE_SCREEN` (`linkNotice`, installed by `installLinkNotice`); every other press does nothing. A handshake byte arriving while it is up changes nothing.

The screen is built from components, as the achievements notice is: `render::LinkNotice(atlas, ramp)` returns a backdrop layer (`link-notice-backdrop`) and a sprite layer (`link-notice`, z `kLinkNoticeZ`) holding the icon and the two words. The words are two `Glyphs` runs, CONNECTION and DROPPED a line below it, beside the icon; the host's render loop draws the notice whenever `linkNoticeShown(gameState)` holds. `WarningIcon(x, y, atlas, ramp)` is four sprites keyed `link-warn-tl`, `link-warn-tr`, `link-warn-bl` and `link-warn-br`: the quarters of a 16 × 16 picture — the settings screen's arrow turned to point up, hollowed to a two-pixel outline, with an exclamation mark inside — drawn in `kWarningIconArt` and uploaded as cells 4–7 of the glyph extras sheet. It inks through the font's object palette, as text does.

## Gotchas

- **Nothing opens a link in the game yet.** The host holds a `LinkTransport` with nothing open, so `linked` stays false and two-player Start always finds nobody.
- **The one-player config screen turns the cable off until the two-player flag is set again.** Moving the title screen's cursor to two players sets it, and `linkBeat` turns the interrupt back on at the end of that frame. In between, a copy answers the other copy's clocks and reads nothing they carry.
- **Thirty lines and level 1 are the game's own.** A two-player round ignores the levels chosen for one player.
- **`LinkState::outgoing` holds four bytes.** No tick queues more; one that did would be a protocol error, and the vector asserts.
- **`roundStartBlock` reads the board when the transport sends.** The master sets `sendBoard` one tick and moves its own block the next, so the block that goes out is the one the fill laid.
- **An attack lags a frame behind an attack.** A frame that reads the other side's attack sends none of its own; this side's waits in `garbageRowsToSend` for the next exchange.
- **The rows an attack pushes off the top are dropped.** The game writes them into the memory before its board (from `$C7E2` for a two-row attack), which nothing reads; the port's board has no rows there.
- **A opens the settings screen from a two-player pause.** The round is held by the pause, not by the screen, so it resumes where it was when the master unpauses.
- **A draw is caught in two places.** `readRoundStatus` marks it when this side has already ended and then reads the other side's matching end code; `twoPlayerRoundEnd` checks the byte that last arrived once more before the barrier. Either one sets `winDoesNotCount`, and the rematch clears it.

## Where to change things

| To change | Edit |
|---|---|
| A code on the wire | `include/kirpich/serial_code.h` — both copies must agree |
| How long a handshake waits for an answer | `kHandshakeWaitTicks` in `src/systems/serial_link.h` |
| Which copy wins a simultaneous Start | the yield at the top of `onClockArrived` in `src/systems/serial_link.cpp` |
| Which rows the starting garbage comes from, or where it lands | `kBlockTopRow` and `placeRoundStartGarbage` in `src/systems/two_player_setup.cpp` |
| The attack row's hole | `attackRowHoleColumn` in the same file |
| A two-player round's lines, level, or panel cells | the constants at the top of the same file |
| The gauge's objects | `kGaugeFirstObject` and the constants beside it in `src/systems/two_player_round.h` |
| The stack height that plays the danger music | `kDangerHeight` in the same file |
| How many wins take the match | `kMatchWonTally` in the same file |
| The stamps' tiles and places, the WINS text's place | the constants at the top of `src/systems/two_player_victory.cpp` |
| The animations' beats, bounces and sinks | the same constants |
| What the link carries, or how a message crosses | `linkMessages()` and the frame structs in `src/systems/link_transport.h` |
| Where the link meets the frame | the four calls around `dispatcher.tick` in `src/main.cpp` |
| What happens when the other copy leaves | `peerLeft` in `src/systems/link_notice.cpp` |
| The notice's words or their places | `LinkNotice` in `src/render/screens/link_notice/link_notice.cpp`, and `layout.h` beside it |
| The warning icon's picture | `kWarningIconArt` in `src/render/glyph_extras.h` |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^SerialLink\.|^TwoPlayer|^LinkTransport\.|^LinkNotice\.|^StatsTwoPlayer\.'
```

Most of the tests are device-free: two `GameContext`s stand for two Game Boys, and `tests/two_player_test_support.h` hands each side's queued bytes and messages to the other as the transport would. `test_two_player_match.cpp` plays whole matches that way, each copy with its own dispatcher and the frame's beats. `test_link_transport.cpp` and the arrival-order test run the real link over the engine's in-process pair.
