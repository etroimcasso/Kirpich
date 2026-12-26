# Two-player play

Two Game Boys playing head to head talk over a link cable, one byte each way at a time. Kirpich keeps that conversation exactly as the game holds it — the handshake that decides which copy is the master, every code, every wait — and carries the bytes between two copies of the game on the engine's link (`<retropp/messages.h>`), over TCP on a local network or across the internet. This page covers how two copies find each other and link, the cable as the port runs it, the setup screens that take two copies from the title screen to the first piece of a round, the round itself, the opponent's field beside the player's, the victory and defeat screens and the end-of-match screen, how two-player play is recorded, and what happens when the other copy leaves. A room — one copy hosting several players who take turns, every match crossing through it — runs over the same link and the same protocol; its model, its messages and its screens are [`rooms.md`](rooms.md)'s.

The bytes the protocol reads and writes are `MultiplayerState`'s ([`serial-multiplayer-state.md`](serial-multiplayer-state.md)). The behavioral specification — each code, each state, each quirk, with `tetris.asm` lines — is [`../contracts/serial-multiplayer-state.md`](../contracts/serial-multiplayer-state.md).

## Where it lives

| File | Holds |
|---|---|
| `include/kirpich/serial_code.h` | The wire codes beyond the two role codes and the two end-of-round codes: `kSerialMusicAck`, `kSerialStartGame`, `kSerialConsumed`, `kAttackFlag`, the three barrier pairs, and the rest. |
| `src/state/link_state.h` | `LinkState`, the cable's own state — the shift register, whether the serial interrupt is enabled, the handshake's wait, the bulk transfer's step, the bytes queued this tick, the three whole-message flags, which copy is holding the round paused, the other player's profile, and the opponent's field as it last arrived — with `LinkByte`, `LinkByteKind`, `BulkStep` and `FieldFrame`, and `ScreenFrame`, the screen a room's watchers are sent ([rooms.md](rooms.md#watching)). A member of `GameContext` beside `multiplayer`. |
| `src/state/game_rules.h` | `GameRules`, the rules a host sets for the game it hosts ([The rules](#the-rules)). |
| `src/systems/serial_link.h` / `.cpp` | The exchange model: `onClockArrived`, `onShiftArrived`, `clockOut`, `startHandshake`, `linkBarrier`, `linkBeat`, `kHandshakeWaitTicks`. |
| `src/systems/link_transport.h` / `.cpp` | The twenty-three messages (`LinkMessage`, `ClockFrame`, `ShiftFrame`, `BoardFrame`, `PieceListFrame`, `RulesFrame`, `LeftFrame`, `HelloFrame`, `WelcomeFrame`, `RefusedFrame`, `PauseFrame`, `ConfirmFrame`, `ProfileFrame`, and a room's ten, [rooms.md](rooms.md#the-messages)), `linkMessages()`, a profile as its frame and back (`profileFrame`, `linkedProfileOf`), the pairing's verdict `pairingRefusal` and its constants, and `LinkTransport`, which owns the engine's `net::Link`, listens, dials and pairs, and serves a room. |
| `src/systems/room/`, `src/state/room_state.h`, `src/systems/spectate.h` / `.cpp`, `src/render/screens/room/` | A room: the queue a host holds and its three modes (`Room`), the room as every copy's screens read it (`RoomState`), what a seated player who watches a match is sent and keeps, and the lobby, the end-of-match screen, Room Updates, the tie-breaker screen, the choice screen and the watched match ([rooms.md](rooms.md)). The end-of-match screen is a Host Game's too ([The end-of-match screen](#the-end-of-match-screen)). |
| `src/systems/opponent_field.h` / `.cpp` | What this copy sends of its field and what it keeps of the other's: `fieldCrossesThisTick`, `fieldFrame`, `onFieldArrived`, `forgetOldOpponentField`. |
| `src/render/opponent_field.h` / `.cpp` | The opponent's side of the picture: the `OpponentField` and `OpponentPiece` components and their places. |
| `src/render/two_player_pause.h` / `.cpp` | The pause screen a two-player round shows over the field. |
| `src/render/ghost_piece.h` / `.cpp` | The falling piece's shadow, drawn in a two-player round under the host's rule (`ghostPieceOn`, `ghostVisible`; [rendering.md](rendering.md#the-ghost-piece--srcrenderghost_pieceh)). |
| `src/systems/picture.h` / `.cpp`, `src/render/picture.h` / `.cpp` | The two pictures, when each is up, and where a screen sits in the wider one ([rendering.md](rendering.md#the-picture--srcsystemspictureh-srcrenderpictureh)). |
| `src/systems/link_discovery.h` / `.cpp` | The announce a waiting host sends on the local network (`Announce`, `writeAnnounce`, `readAnnounce`, `kDiscoveryPort`, `kAnnounceEveryTicks`) and `LinkDiscovery`, the datagram sockets that send and hear it. |
| `src/systems/text_field.h` / `.cpp`, `src/render/components/text_field.h` / `.cpp` | `TextField`, the field the pad and the keyboard write together, which the address, the passwords and the host's port are, and its picture ([input.md](input.md#a-text-field)). |
| `src/render/screens/connect/` | The connect screens: their state (`connect_state.h`, `ConnectState`), their logic and wiring (`connect.h`, `ConnectWiring`, `openConnectMenu`, `returnToConnectMenu`, `connectMenuRowSelectable`, `connectFieldFocused`, `installConnectScreens`), their pictures (`screen.h`, `ConnectScreen`, `connectScreenShown`), their components (`MenuRows`, `StatusLine`) and `layout.h`, which holds every word and position. The notices' lines are the shared `NoticeLines` ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), and their card the shared `PlayerCard` ([player-profile.md](player-profile.md#the-player-card)). |
| `src/systems/two_player_setup.h` / `.cpp` | The seven setup handlers, the round's start, the bulk transfer's two arrivals, the round's rules arriving (`onRulesArrived`), `attackRowHoleColumn`, `TwoPlayerWiring`, `MusicQuery`, and `installTwoPlayerSetupHandlers`. |
| `src/render/screens/get_ready/` | The countdown before every round: its state (`get_ready_state.h`, `GetReadyState`, `GameContext::getReady`), its logic (`get_ready.h`, `getReadyFrame`, `installGetReady`, `kGetReadyCountTicks`), its picture inside a field (`screen.h`, `FieldCountdown`, `countdownShown`) and `layout.h`, which places the two fields (`kOwnFieldX`, `kOtherFieldX`) and the words ([The countdown](#the-countdown)). |
| `src/systems/two_player_names.h` / `.cpp`, `src/render/two_player_names.h` / `.cpp` | The players' names and icons on the height screen, in the round and on the result screens: who plays each side (`twoPlayerSides`), where each name goes, and what the frame draws over the screens ([The names and the icons](#the-names-and-the-icons)). |
| `src/systems/two_player_round.h` / `.cpp` | The round: `twoPlayerGame` and its four helpers, the gauge's constants, `kDangerHeight`, `winningTally` and `matchWon`, `copyObjects`, and `installTwoPlayerRoundHandler`. |
| `src/systems/two_player_victory.h` / `.cpp` | The round's end, the victory and defeat screens, the rematch, and `installTwoPlayerVictoryHandlers`. |
| `src/systems/link_notice.h` / `.cpp` | The other copy leaving: `peerLeft`, a room's opponent leaving mid-match (`opponentLeftRoom`), a room's host removing this copy's player (`removedByHost`), the protocol returned to boot (`returnProtocolToBoot`), the notices' handler `linkNotice`, `LinkNoticeWiring`, and `installLinkNotice`. |
| `src/render/screens/link_notice/` | The two notices' screens: `LinkNotice` and `linkNoticeShown`, `RemovedNotice` and `removedNoticeShown`, and `layout.h`, their words. Both draw through the shared `WarningNotice` and `WarningIcon` (`src/render/components/warning_notice.h`, `warning_icon.h`); the icon's art is in `src/render/glyph_extras.h`. |
| `src/systems/gameplay.h` / `.cpp` | The pause's Start and Select (`handleStartSelect`), a two-player pause taking effect (`applyTwoPlayerPause`), its word (`printTwoPlayerPause`, `eraseTwoPlayerPause`), and the hints a pause shows (`stampSettingsHint`, `stampRoomHint`). |
| `src/systems/stats.h` / `.cpp`, `src/state/stats_state.h`, `src/state/stats_persistence.h` / `.cpp` | The two-player recording, its table by rules and start height, and the `stats-2p` document ([`statistics.md`](statistics.md)). |
| `src/systems/title_screens.cpp`, `src/systems/demo.cpp`, `src/systems/menu_screens.cpp` | The three other places the cable is touched: the title screen's poll and two-player Start (and `launchMultiplayer`, which the connect screens call too, and `UsernameSetQuery`, which Start asks before it opens the connection menu), the demo's exit, and the one-player config screen turning the cable off. |
| `src/main.cpp` | The transport and the discovery, the room a host holds, the connect screens' and the room's screens' wiring, the text input a field asks for, the other player's icon and each seat's uploaded when they arrive, the link beat around the frame's dispatch, the reset's announcement, the installers, the picture's check at the end of the tick, and the frames of the opponent's field, the players' names and icons, the notice, the connect screens and the room's screens. |
| `tests/test_serial_link.cpp`, `tests/test_room.cpp`, `tests/test_room_screens.cpp`, `tests/test_two_player_setup.cpp`, `tests/test_get_ready.cpp`, `tests/test_two_player_round.cpp`, `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp`, `tests/test_two_player_names.cpp`, `tests/test_link_notice.cpp`, `tests/test_stats_two_player.cpp`, `tests/test_game_rules.cpp`, `tests/test_ghost_piece.cpp`, `tests/test_link_transport.cpp`, `tests/test_connect_screens.cpp`, `tests/test_player_card.cpp`, `tests/test_text_field.cpp`, `tests/test_link_discovery.cpp`, `tests/test_opponent_field.cpp`, `tests/test_picture.cpp`, `tests/test_two_player_pause_screen.cpp`, `tests/test_spectating.cpp`, `tests/two_player_test_support.h`, `tests/room_test_support.h` | The tests, the two-copy harness most of them share, and the harness that runs a room's host and its joiners over the real link. |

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

A copy at the title screen, and a copy on a connect screen, puts the SLAVE code (`$55`) in its register every frame. The handshake is clocked by `startHandshake`:

```cpp
void startHandshake(GameContext& game);
inline constexpr std::uint8_t kHandshakeWaitTicks = 60;  // about a second
```

It stages the MASTER code (`$29`) and, with a peer linked, sends it as a CLOCK and starts the wait. Two places call it: two-player Start on a title screen while another copy is linked, and the host's waiting screen, the tick it holds the joiner's acceptance ([Connecting](#connecting)). Two-player Start with nobody linked opens the connection menu instead, or the notice that a username is required for a player with none, and a copy that is already the master goes straight to the music screen. Every way from a game back to the title screen — quitting to it, the reset chord, the other copy going — leaves nobody linked, so there two-player Start opens the connection menu.

In the `HANDSHAKE` phase the interrupt elects the role, at the title screen, on the ten connect screens, on a room's lobby, end-of-match screen, Room Updates page, tie-breaker screen, choice screen, watched match and Room menu, on another player's profile opened from the Room menu, and under the settings screen — or any screen it opens — over a watched match: the copy that receives `$29` becomes the slave, and the copy that receives `$55` becomes the master. Any other byte leaves the role alone. A copy on its way to the title screen ignores the byte, and so does a copy showing the dropped-link notice or the notice a removed player sees. A copy anywhere else — the player's own profile among them — goes to the title screen, because a byte arriving away from it means the other copy has gone back to its own.

On the next frame the poll sees the completed transfer — the title screen's, the host's waiting screen's, or the joiner's confirm screen's. With a role elected, both copies go to the music screen (`launchMultiplayer`). With none, the title screen puts the cursor back on one player, and the waiting host clocks the handshake again.

**Nobody there.** With no peer linked, `startHandshake` completes the transfer at once with nothing read. With a peer that never answers, `linkBeat` counts the wait down and completes it the same way after `kHandshakeWaitTicks`.

**Both press Start at once.** Each copy clocks `$29` and receives the other's. On a cable both would read MASTER, both would become the slave, and they would wait on each other for good. Here the tie is broken by which copy opened the link. A copy still waiting for its own answer that receives a CLOCK yields if it was dialed: it answers SLAVE, becomes the slave and completes its transfer. The copy that dialed ignores the CLOCK and stands as master. The host passes `LinkTransport::dialed()` as `thisCopyDialed`.

**The demo.** A copy in its attract demo puts zero in its register every frame. Leaving the demo on Start sends `kSerialDemoExit` (`$33`) as a CLOCK, and the other copy, if it is in its demo too, follows it back to the title screen.

## Connecting

Two-player Start with no other copy linked opens the connection menu. A player who has set no username is shown a notice first, and writing one goes on to the menu ([player-profile.md](player-profile.md#a-username-is-required)). The menu's first two groups connect two copies; its third, `user`, opens the player's own profile. One copy hosts and the other joins it, by typing the host's address or by finding it on the local network. The host sets the rules both copies play by before it starts. Nobody plays before both players have said yes:

1. The joiner's dial is answered, and the two copies tell each other who their players are. The host sees who wants to join, with their card; the joiner waits, seeing whose approval it waits for and the host's card.
2. The host accepts or denies. An accepted joiner sees the host, its card and the rules of its game.
3. The joiner accepts or denies. Once it accepts, the host clocks the handshake — Start hosting was the first press, so the host is the master — and both copies go to the music screen.

A no at either step, and a copy that goes, leaves the other where it can try again.

### The screens

| State | Screen | Rows, top to bottom | Leaves |
|---|---|---|---|
| `CONNECT_MENU` | the connection menu | under `connect`: `direct`, `search`, `tournament`; under `host`: `game`, `room`, `tournament`; under `user`: `profile` | A or Start opens the row's screen; B goes to the title screen with the cursor on two players |
| `CONNECT_DIRECT` | `direct` | `address`, `password`, `connect` | dials the address, and opens the joiner's waiting screen when a host answers; B on any row with no field entered returns to the menu |
| `CONNECT_SEARCH` | `search` | none until a host that wants a password is found; then `password`, `connect`. Above them, the found host's address, its port, its rules (`ghost on` or `ghost off`), and under them a game's wins (`wins 4`) or, on the same line, a room's count (`room 3 of 8`) | dials what it heard, and opens the joiner's waiting screen when the host answers; B with no field entered returns to the menu |
| `HOST_SETUP` | `host game` | `mode` (`open` or `password`), `password`, `port`, `set game rules` | `set game rules`, and Start from any row, opens the Game Rules page; B returns to the menu |
| `HOST_ROOM_SETUP` | `host room` | `mode`, `password`, `port`, `max players` (a number, `02` to `16`), `set game rules` | as `HOST_SETUP`; B returns to the menu, on `room` |
| `GAME_RULES` | `game rules` | from Host Game: `ghost` (`off` or `on`), `wins` (a number, `001` to `255`), `start hosting`. From Host Room: `ghost`, `mode` (`series`, `knockout` or `endless`), `games` for a Series (a number, `02` to `99`), `start hosting` | `start hosting`, and Start from any row, starts hosting: a game to the waiting screen, a room to its lobby (`ROOM_LOBBY`); B returns to the setup screen, on `set game rules` |
| `HOST_WAITING` | `host game` | none: the status, and where the host can be reached — the address, the port, and the password while the host wants one (`ConnectionInfo`, `render/screens/connect/connection_info.h`, which the page above a room host's lobby draws too) | a joiner that asks to join opens the approval screen; goes to the music screen once the handshake elects a role; B hangs up, stops hosting and returns to the Game Rules page, on `start hosting` |
| `HOST_APPROVAL` | `host game` | none: the joiner's username, or `a player` for one with none, over `wants to join`; the joiner's card; `a accept  b deny` | A accepts the joiner and B denies it, and either returns to the screen the alert was raised over (`ConnectState::approvalReturn`): the waiting screen, or a room's; so does the joiner going |
| `JOIN_WAITING` | the heading of the screen that dialed | none: `awaiting approval from host` over the host's address and port, with the dots; the host's card | opens the confirm screen when the host accepts; returns to the screen that dialed when the host refuses or goes; B hangs up and returns there |
| `JOIN_CONFIRM` | the heading of the screen that dialed | none: `host`, its address and port, `connected`, the rules of the game and, from a room, its mode and count; the host's card; `a accept  b deny` | A accepts the game, and the host's handshake goes to the music screen, or a room that seats this copy to its lobby; B hangs up and returns to the screen that dialed; so does the host going |

Both `tournament` rows are drawn dimmed and the cursor steps over them: nothing is behind either yet (`connectMenuRowSelectable`). On the menu Up and Down walk the other five rows, `profile` the last. Opening the menu gives up whatever an earlier match left of the link — `connectMenu`'s first frame calls `stopHosting` and `cancelDial` — because a host goes on listening after its joiner leaves, and a transport that is hosting never reads the answer to a dial. The host's `password` row is dimmed and takes no press while the mode is `open`; its `port` row, and Host Room's `max players`, are numbers whatever the mode, and are never dimmed. A field's or a number's row is walked past like any other until A enters it ([The text fields](#the-text-fields), [The numbers](#the-numbers)). Start acts from any row: it dials on the direct and search screens, opens the Game Rules page from a setup screen — from inside the password or a number too — and starts hosting on the Game Rules page, from inside the wins or the games too. A and B are the only presses on the approval and confirm screens, and B the only one on the joiner's waiting screen.

The Game Rules page holds the rules of what is about to be hosted, a row each and only those that apply, then `start hosting` on the setup screens' last line. Opened from Host Game it is `ghost` and `wins`; from Host Room, `ghost`, `mode` — the room's mode, `series`, `knockout` or `endless` in that order (`kRoomModeOrder`) — and, while the mode is `series`, `games`, how many games the Series plays (`gameRulesRowShown`, `gameRulesRowSelectable`; what each mode does is [rooms.md](rooms.md#the-modes)'s). A room has no wins rule: its rules carry `GameRules::wins` at `kRoomDefaultWins` (1), so each of its games ends at the first round won. Up, Down and Tab walk the rows the cursor stands on, and the page opens on `ghost` with nothing said. `ghost` and `mode` are the shared selector ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)): Left and Right step through the options with an end stop at either end and TINK on each step, and a click on the row cycles to the next option, from the last back to the first. Stepping the mode off `series` while the cursor is on `games` takes the cursor to `mode`. `wins` and `games` are numbers: A or a click enters one ([The numbers](#the-numbers)), and `ConnectState::rules.wins` follows the wins on every frame. The ghost piece starts off, the wins at four (`kDefaultWins`), the mode at `series` with its games at two (`kGamesDefault`), max players at four, the password empty and the port at 0 every time a setup screen opens from the menu; going to the Game Rules page and back keeps the rules, the mode, the password and the numbers, and so does backing out of the waiting screen.

```cpp
void openConnectMenu(GameContext& game);                       // the screens' state reset, the cursor shown
void returnToConnectMenu(GameContext& game, ConnectMenuRow row);   // the same, the cursor on `row`, with the cue
[[nodiscard]] constexpr bool connectMenuRowSelectable(ConnectMenuRow row) noexcept;
[[nodiscard]] constexpr bool hostSetupRowSelectable(HostSetupRow row, bool hostingRoom) noexcept;   // max players on Host Room's alone
[[nodiscard]] constexpr bool gameRulesRowShown(GameRulesRow row, bool hostingRoom, RoomKind kind) noexcept;        // wins for a game; mode for a room, games for a Series
[[nodiscard]] constexpr bool gameRulesRowSelectable(GameRulesRow row, bool hostingRoom, RoomKind kind) noexcept;   // every row shown
[[nodiscard]] bool connectFieldFocused(const GameContext& game) noexcept;   // a field or a number is entered
void installConnectScreens(GameStateDispatcher& dispatcher, ConnectWiring wiring);
```

Each screen's state is `GameContext::connect`, a `ConnectState`: whether the mouse is here (`mouseHere`), each screen's row (`menuRow`, `directRow`, `searchRow`, `hostRow`, `rulesRow`), the two fields (`address`, `password`), the four numbers (`port`, `maxPlayers`, `wins`, `games`) and whether the one on the cursor's row is entered (`fieldEntered`), `hostKeyed`, whether the setup screen is Host Room's page (`hostingRoom`), the rules the host is setting (`rules`) and the room's mode (`roomKind`), a `ConnectStatus`, the host a search found (`found`, its rules included), the open hosts a search passes over (`passedOver`), the host's port, the joiner asking to connect (`joinerKnocking`, `joinerName`), the screen its alert returns to (`approvalReturn`) and whether it has accepted the game (`joinerConfirmed`), the host this copy dialed and the screen it dialed from (`joinedHost`, `joinedPort`, `joinedFrom`) and whether this copy has accepted (`joinConfirmed`), the dial count and the earliest tick of the next dial, and the screen's tick count. Opening the menu resets all of it; a cold boot and the reset chord do too. The other player's profile is not among them: it is `LinkState::opponentProfile`, which lasts as long as the link.

### The mouse

Every one of the ten screens takes the mouse:

| Mouse | Does |
|---|---|
| moving onto a row | puts the cursor there, cueing nothing. The menu's dimmed rows and headings are passed over |
| left button on a row | what A does there: opens the menu row's screen, dials on `connect`, opens the Game Rules page on `set game rules`, starts hosting on `start hosting`; leaves a field or a number that was entered. On a selector - the setup screens' `mode`, the Game Rules page's `ghost` and the room's `mode` - the selector's click (`selectorClick` at `selectorAt`): on one of its arrows a step that way, nothing at the end it names, and on its words the next option, from the last back to the first |
| left button in a text field | puts the cursor on the field's row, enters the field, and puts the pick on the place under it, or on the first place after the text |
| left button on an arrow of the picked place | turns that place's wheel a step, with TINK |
| left button on a number's row | enters it, the pick on the digit under the click, or on its first digit |
| left button on an entered number's arrows or digits | an up or down arrow steps the picked place, a left or right arrow moves the pick, both with TINK; a digit picks that place |
| left button on `a accept  b deny` | the half it is on: accept at the left, deny at the right |
| left button on the back arrow | leaves the screen as B does, whatever a field holds. On the approval and confirm screens that is a no |
| right button anywhere | goes back one step: out of an entered field, the cursor kept on its row and what is written kept; out of an entered number, its value put back as B puts it back; with nothing entered, off the screen as the arrow does |

**Moving the mouse never leaves what is entered.** With a field or a number entered, the keys go on writing in it, and the cursor is drawn on the row under the mouse — `ConnectState::pointedRow`, where the next click lands. Over what is entered — its places or digits and their arrows, which can stand on the line of the row beside it — is over its own row, and the cursor is drawn there. A click on it stays in it; a click anywhere else leaves it and acts where it landed. With nothing entered the cursor follows the mouse over every row, the fields' included.

What is under the mouse is the layout's to say: `menuRowAt`, `directRowAt`, `searchRowAt`, `hostSetupRowAt` (with the page), `gameRulesRowAt` (with the page) and `noticeAnswerAt`, each nothing off its rows, `textFieldPlaceAt` and `textFieldArrowAt` for a field, and `numberEntryHit` for a number ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)). The back arrow is the shared one ([declarative-screens.md](declarative-screens.md#a-back-arrow)). It is on every screen while the mouse is over the picture, but for the confirm screen once this copy has accepted the game: from there only the host's handshake, or its going, moves the joiner on.

### The text fields

The address and the passwords are `TextField`s walked `FREE` ([input.md](input.md#a-text-field)): a row of places, one of them picked. A field's row is a row like any other until the field is entered — A on the row, or a click in the field (`ConnectState::fieldEntered`) — and only an entered field takes the pad and the keyboard: each screen hands it the frame (`textFieldFrame`) and acts on the answer. Entering, leaving, the right click's step out of a field and the mouse onto a row are the shared field-row calls every screen with a field among its rows makes ([declarative-screens.md](declarative-screens.md#a-field-among-rows)). Both are on the default wheel; the address uses 40 places (`kAddressLimit`), drawn as three lines of sixteen inside the screen's margins (`kFieldMargin`, 16 pixels each side), and a password uses 16 (`kPasswordLimit`).

| Input | In an entered field |
|---|---|
| Up, Down | turn the picked place's wheel — `abcdefghijklmnopqrstuvwxyz0123456789.-:` and the space, round the ring — on the key repeat |
| A, Right | move the pick forward, stopping at the last place |
| B, Left | move the pick back; Left stops at the first place, and B there, or in an empty field, leaves the field |
| Start | dials, or opens the Game Rules page |
| Escape | leaves the field, wherever the pick is, keeping what is written |
| Select on a pad, Tab on the keyboard | leave the field and move to the next row, from the last back to the first |
| typing | each character lands at the pick and moves it on; Backspace clears the picked place when something is written in it, and otherwise the place before; in an empty field it leaves the field |

Leaving a field keeps the cursor on its row, with the menu move, and the field keeps what is written; a Backspace still held from emptying it does nothing in it, entered again, until it is let go (`ignoreHeldBackspace`). On the row, with nothing entered, B leaves the screen as it does from any other row. Escape is an action of its own, `LeaveField`, bound to `kCancelKey` (`src/state/controls.h`), because B's key is one of those that type.

`NextField` is its own action, bound to Tab (`kNextFieldKey`, `src/state/controls.h`) and to the controller button the player's Select is bound to, but not to Select's key, so Backspace does nothing on a row with no field entered. While a field is entered, a keyboard key that types drives no action — with the default controls X, Z and Backspace type rather than act as A, B and Select — so on the keyboard an entered field takes the arrows, Enter, Tab and Escape. With nothing entered, Up and Down walk the rows, fields' rows included, and `NextField` does too.

`connectFieldFocused` answers whether a field or a number is entered: `fieldEntered`, and a field or a number on the cursor's row — the address or password row of the direct screen, the password row of the search screen once a host that wants one is found, the setup screen's password row while its mode is `password`, the setup screen's port row whatever the mode, Host Room's max players row, or the wins row of the Game Rules page Host Game opens. Changing screens clears `fieldEntered`, so every screen opens with nothing entered. It is the connect screens' part of `textFieldFocused` (`src/systems/text_input.h`), which the host asks each tick to declare text input ([input.md](input.md#typed-text)). `textFieldValue` reads a field back, up to its last character that is not a space.

### The numbers

The host's port, a room's max players, a game's wins and a Series' games are number entries ([input.md](input.md#a-number-entry)): a value held to a range, every place of it shown, one picked. A number's row is a row like any other until it is entered — A on the row, which picks its first digit, or a click on it, which picks the digit under the click (`enterEntryRow`, `clickEntryRow`, `systems/field_row.h`) — and only an entered number takes the pad and the keyboard, through `numberEntryFrame`. Entering it records the value B puts back.

| Number | Range | Places | Opens at |
|---|---|---|---|
| `ConnectState::port` | 0 to 65535 (`kHighestPort`) | 5 (`kPortLimit`) | 0, the operating system's pick |
| `ConnectState::maxPlayers` | 2 to 16 (`kRoomPlayersLow`, `kRoomPlayersHigh`) | 2 (`kMaxPlayersPlaces`) | 4 (`kRoomPlayersDefault`) |
| `ConnectState::wins` | 1 to 255 (`kWinsLow`, `kWinsHigh`) | 3 (`kWinsPlaces`) | 4 (`kDefaultWins`) |

| Input | In an entered number |
|---|---|
| Up, Down | step the picked place, held to the range, on the key repeat |
| Left, Right | move the pick, stopping at the first and last digit |
| typing | a digit replaces the picked digit, the value held to the range, and moves the pick on; anything else is dropped |
| A | keeps the value and leaves the number, with TINK |
| Start | keeps the value and leaves it; in the port or max players, opens the Game Rules page too; in the wins, starts hosting |
| B, Escape | puts back the value it had when it was entered and leaves it, with TINK |
| Select on a pad, Tab on the keyboard | leave the number and move to the next row |

Leaving keeps the cursor on the row. Every number is decimal.

### Hosting

`start hosting` on the Game Rules page calls the wiring's `host` with the password and the port the setup screen's entry holds, 0 asking for a port the operating system picks, which listens on that TCP port (`LinkTransport::host`); from Host Room it calls `hostRoom` with max players as well, and goes to the room's lobby (`ROOM_LOBBY`). A port that cannot be taken — one another program holds, or one the system keeps for itself — keeps the Game Rules page, and its status line, at the bottom, reads `cannot host here`. Once the port is taken, the page's rules become the game's (`GameFlowState::twoPlayerRules`). The waiting screen shows this machine's first address off the loopback and the port, and the password while the host wants one, so the host can read them to the other player. Every `kAnnounceEveryTicks` (30) ticks while it waits for a joiner, it announces itself on the local network.

A joiner the transport lets through, once its profile has arrived (`ConnectState::joinerKnocking`), opens the approval screen. A calls the wiring's `approveJoiner` and returns to the waiting screen, which reads `linked` while the joiner decides; B calls `declineJoiner` and returns to it reading `waiting`, announcing again. A joiner that goes first closes the approval screen, and the waiting screen reads `connection dropped`. Accepting clears `joinerConfirmed`, so the answer of an earlier joiner is never taken for this one's.

### Joining

**Direct.** `connect`, or Start from any row, reads the address field as `host:port` (`retropp::net::parseEndpoint`). An address with no host or no port reads `bad address` and dials nothing. Otherwise the wiring's `dial` dials it, waiting inside the tick for at most `kDialTimeout` (one second), and presents the password field. A dial the network refuses reads `no answer` on the screen it was made from, and the player's next press dials again.

**Search.** Opening the screen binds the discovery port. The screen shows the found host's address, its port and its rules. A host that wants no password is dialed the moment it is heard. A host that wants one shows the `password` row and `connect`, and is dialed when the player presses. Every dial a search makes sets the earliest tick of the next, `dialBackoffTicks(attempt, seed)` — the engine's `backoffDelay`, read at sixty ticks a second, seeded with the discovery's tag — so a host that does not answer is tried less and less often. An open host is tried again only once it is heard again. A port another program holds reads `cannot search here`.

Once either side has said no to an open host — it denied this copy, or this copy gave the dial up or denied its game — the search passes it over (`ConnectState::passedOver`, matched by address and port) and goes on listening for another. It would otherwise dial the same host again at its next announce. Leaving the search and opening it again forgets the list. A host that wants a password is dialed only by a press, so it stays on the screen.

**After a host answers.** Either way the joiner goes to its waiting screen (`JOIN_WAITING`), with the host's address and port kept for both of its screens. A refusal, or a host that goes without a word, returns it to the screen it dialed from with the reason in the status; B calls `cancelDial` and returns there too, to `searching` or `found` on the search screen and to no status on the direct one. The host's acceptance opens the confirm screen (`JOIN_CONFIRM`), where the rules are the ones the WELCOME carried. A calls `confirmJoin`, once, and the screen stays up until the host's handshake arrives; B calls `cancelDial`. The screens' tick count and the dial's spacing go on through both, so a search that gets a refused dial back still waits before the next.

**Two copies on one machine.** The host's announce goes to `127.0.0.1` as well as to every network's broadcast address, so a search on the same machine hears it. Direct works through `127.0.0.1` and the port the waiting screen shows.

**Across networks.** Direct crosses the internet when the host's router forwards the port the waiting screen shows to the host's machine. A host that names its port on a setup screen listens on the same one every game, so the port forwarded once stays the one to dial.

### The announce

```cpp
inline constexpr std::uint16_t kDiscoveryPort      = 47629;
inline constexpr std::size_t   kAnnounceSize       = 20;
inline constexpr std::uint32_t kAnnounceEveryTicks = 30;
struct Announce { std::uint16_t port = 0; bool keyed = false; std::uint32_t tag = 0; GameRules rules{}; AnnouncedRoom room{}; };
```

Twenty bytes: `KIRPICH2`, the host's TCP port (two bytes, least significant first), whether it wants a password (one byte), the copy's tag (four bytes, least significant first), the rules of the game it hosts (one byte, a bit a rule: bit 0 is `ghost`, and the rest are zero), the wins that take its match (one byte, `GameRules::wins`), and its room (`AnnouncedRoom`): the room's mode (`RoomKind`'s byte, `kNoRoomKind` for a Host Game), how many players it seats and how many it holds, a byte each, all three zero for a game. A rules bit that names no rule is ignored, and a wins of zero reads as one. An announce from a copy before this one — sixteen bytes under `KIRPICH1` — is passed over. A searching copy binds `kDiscoveryPort`; the host sends from a socket on a port the operating system picks, so the two never contend for a port. The searcher takes the address of whoever sent the newest announce that is not its own, and the announce's port, as the host to dial, with its mode and its rules. A datagram of another length or another header is passed over.

### The pairing

A joiner that has dialed sends a **HELLO** carrying its password and its wire version (`kLinkWireVersion`), and its player's **PROFILE** right behind it. `pairingRefusal` is the host's verdict on each:

```cpp
[[nodiscard]] std::optional<std::uint8_t> pairingRefusal(const HelloFrame& hello, bool hostKeyed,
                                                         std::string_view hostPassword,
                                                         bool busy, bool full = false) noexcept;
```

The version is checked first (`kRefusedVersion`), then whether the host is busy (`kRefusedBusy`), then whether its room has every seat taken (`kRefusedFull`), then — only for a host that wants one — the password (`kRefusedPassword`), compared in lowercase with trailing spaces ignored. An open host lets a joiner through whatever its password. A Host Game's host is busy while it holds a joiner or has accepted one, and on every screen but its waiting screen: it goes on listening after a match, when nothing would show its player who is asking. A room's host is never busy, and is full once its seats, the joiners it holds and the ones it has welcomed fill its maximum ([rooms.md](rooms.md#admission)).

| Step | Crosses | What it does |
|---|---|---|
| The verdict refuses | **REFUSED**, with the reason | The joiner's screen reads `wrong password`, `different version`, `host is busy` or `room is full`. |
| The verdict lets it through | the host's **PROFILE** | The joiner is held, with no answer, and its waiting screen shows the host's card. Once the joiner's own PROFILE is here, `joinerKnocking` opens the approval screen. |
| The host's player denies | **REFUSED**, `kRefusedDeclined` | The joiner's screen reads `host declined`. |
| The host's player accepts | **WELCOME**, with the host's rules and, from a room, the room | The joiner takes the rules as the game's (`GameFlowState::twoPlayerRules`) over whatever an earlier game left, and both copies read `linked`. |
| The joiner's player accepts | **CONFIRM** | The host's `joinerConfirmed` is set, and it clocks the handshake. A room's host seats the joiner instead, and sends it the room ([rooms.md](rooms.md#admission)). |
| The joiner's player denies | nothing | The joiner hangs up. |

A refused joiner gives its link up when it reads the reason, and its fields stay the player's to change. The host hangs up on one that has not gone after `kRefusedDrains` (60) drains, not at once: hanging up drops whatever has not been sent yet, the REFUSED included.

**The profiles cross before either player has answered**, because both the host's approval screen and the joiner's waiting screen show who is on the other end. Each lands in `LinkState::opponentProfile`, a `LinkedProfile` ([player-profile.md](player-profile.md#across-the-link)), and neither is sent again: it is kept for as long as the two are linked, and `drain` clears it once nobody is held, dialed or accepted.

The approval screen names a joiner by its username. One with none is `a player`, followed by its address in parentheses when `joinerName` holds one: the address the joiner connected from, as the engine's `Peer::address()` gives it. The engine gives none for a peer accepted on a listening port, so `joinerName` is empty there.

The password crosses the network as it was typed: it decides which joiner a host takes, and keeps nothing secret.

`LinkState::linked` reads true while a peer is accepted and connected. Until then no protocol message crosses: `send` drops what the protocol queued.

### The handshake, and a drop before it

The tick the waiting screen finds `joinerConfirmed` set, the host calls `startHandshake` once. The joiner's confirm screen offers SLAVE; its interrupt elects it the slave when the CLOCK arrives, and it goes to the music screen. The SHIFT that answers elects the host the master, and it goes too.

A joiner that goes between the host's acceptance and the end of the handshake reads `connection dropped` on the host, and the host goes on waiting for the next. A host that goes in the same stretch returns the joiner to the screen it dialed from, reading the same. With no role elected, neither shows the notice. A handshake that runs out with no answer reads `connection dropped` too and is clocked again.

The two copies have agreed to play once the CONFIRM has crossed. A copy that goes before that has left no game, and is not counted among the dropped links.

A status that waits on the network — `searching`, `dialing`, `linked` and `waiting` (`statusWaits`) — has dots after its words, one, two, three and round again, `kWaitDotTicks` (20) ticks on each (`waitDots`). The joiner's waiting screen, which is up while the status is `DIALING`, draws no status line and has its dots after the host's port.

| Status | Words |
|---|---|
| `SEARCHING` | searching |
| `FOUND` | found |
| `DIALING` | dialing |
| `LINKED` | linked |
| `WAITING` | waiting |
| `NO_ANSWER` | no answer |
| `REFUSED_PASSWORD` | wrong password |
| `REFUSED_VERSION` | different version |
| `REFUSED_BUSY` | host is busy |
| `DECLINED` | host declined |
| `BAD_ADDRESS` | bad address |
| `CANNOT_SEARCH` | cannot search here |
| `CANNOT_HOST` | cannot host here |
| `DROPPED` | connection dropped |
| `ROOM_FULL` | room is full |

### The wiring

The screens reach the network only through `ConnectWiring`, so their logic opens nothing itself and the tests drive it with stand-ins:

```cpp
struct ConnectWiring {
    std::function<std::optional<HostStarted>(std::string_view password,
                                             std::uint16_t port)> host;          // listen on `port`, 0 for the system's pick; nothing when it cannot be taken
    std::function<std::optional<HostStarted>(std::string_view password, std::uint16_t port,
                                             int maxPlayers)> hostRoom;          // listen as host does, and serve a room of at most `maxPlayers`
    std::function<void()> stopHosting;                                           // close the listener, hang up on any joiner - a room's members told it closed; also as the menu opens
    std::function<void()> approveJoiner;                                         // welcome the held joiner
    std::function<void()> declineJoiner;                                         // refuse it
    std::function<void()> announce;                                              // one announce: the port, the mode, the rules
    std::function<bool()> startSearch;                                           // bind the discovery port
    std::function<void()> stopSearch;
    std::function<std::optional<FoundHost>()> hear;                              // the newest host heard
    std::function<retropp::net::Status(std::string_view host, std::uint16_t port,
                                       std::string_view password)> dial;         // waits up to kDialTimeout
    std::function<void()> confirmJoin;                                           // tell the host this copy accepts the game
    std::function<void()> cancelDial;                                            // hang up on the host; also as the menu opens
    std::function<std::optional<std::string>()> ownAddress;                      // for the waiting screen
    std::uint32_t backoffSeed = 0;                                               // spaces two copies' dials apart
};
```

An unset member reads as nothing having happened. The host builds it over its `LinkTransport` and `LinkDiscovery`, and the reset closure stops the discovery and, on a connect screen or with nothing accepted, reopens the transport: the other copy may be waiting on an answer this one will not give.

### The pictures

`ConnectScreen(ui, state, rules, ownAddress, other, otherIcon, blinkOn, atlas, ramp, room)` returns a backdrop layer (`connect-backdrop`) and a sprite layer (`connect`, z `kConnectContentZ`) holding the picture for `state`; the host's render loop draws it whenever `connectScreenShown(gameState)` holds. `rules` is `GameFlowState::twoPlayerRules`, which only the confirm screen reads; `other` is `LinkState::opponentProfile` and `otherIcon` the sheet their icon is uploaded to, which only the notices read; `room` is `GameContext::room`, whose kind and count the confirm screen shows while this copy was welcomed to a room. A field is the shared `TextField` component ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), laid out by `fieldAt(y)`, a place to a glyph, and a place nothing is written in shows an underscore (`Glyphs`' `_`, the extras sheet's cell 8) in the field's ink, so the field's length shows before anything is typed; two side by side stand apart, as underscores do. An entered field draws through the selected font palette, its picked place blinking, with an up arrow over it and a down arrow under it (`connect-field-<name>-up` / `-down`); the host's password while open draws dimmed. A number is the shared `NumberEntry` component, laid out by `portEntry(hostingRoom)` — five digits on the `port` row's line from x 80, in the mode's value column — `maxPlayersEntry()` — two on Host Room's `max players` line from x 128 (`kMaxPlayersEntryX`), clear of the longer label — `winsEntry()` — three on the Game Rules page's `wins` line, y 48, from x 80 — and `gamesEntry()` — two on Host Room's `games` line, y 64, from x 80 — every place drawn, zeros before the value; entered, its digits draw selected with its arrows where they act (`connect-port-…`, `connect-max-players-…`, `connect-wins-…`, `connect-games-…`). The mode's row is the shared `Selector`, its arrows on either side of the option where a step that way exists.

Host Game's setup screen stands `mode` at 32, the password's label at 48 and its field at 64, and `port` at 88. Host Room's page stands its lines a pitch of 12 apart from 32 (`kRoomRowPitch`, `hostRowY`): `mode` 32, the password's label 44 and its field 56, `port` 68 and `max players` 80; an entered number's arrows stand over the neighboring lines. Both put `set game rules` at 120 (`kLastRowY`). The Game Rules page stands its rules 16 apart from 32 (`kRulesRowPitch`, `gameRulesRowY`) — `ghost` at 32, and `wins` or `mode` at 48, values in the mode's column with the ghost rule's one arrow at 72 or 144 and none beside the room's mode — and `start hosting` at 120, where `set game rules` stood. The Game Rules page has the status line at 136; the setup screens have none.

The approval screen and the joiner's two screens are notices: centered lines under a heading, with no cursor, and the other player's card under them.

The lines are the shared `NoticeLines` ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), wrapped to `kNoticeWidth` (16) characters. An address is a passage of its own, so it never runs into the word before it, and one longer than a line is cut across as many as it needs. The lines stand `kNoticeLineStep` (8) apart from `kNoticeTextY` (32), and the longest notice is `kNoticeMaxLines` (7) of them. An address on a notice is cut to its first `kNoticeAddressLimit` (32) characters, two lines. The dots follow the last line, which is centered by its words alone, as a status line's are, so the words stay put while the dots grow. The confirm screen's rules are `game rules:` and, on the line under it, the ghost piece while it is on and then always the wins, with ` | ` between them: `ghost | wins 4`, or `wins 4`. From a room the rules line is the ghost piece alone, `ghost on` or `ghost off` (`roomRulesLine`, `src/render/screens/connect/room_lines.h`), and a last passage names the room's mode and its count against its maximum, `endless 3 of 8`; the screen leaves `connected` out when keeping it would push that line into the card.

The card (`PlayerCard`) stands in a box at (`kCardX`, `kCardY`), (4, 92), 152 × 32, outlined by a `BoxBorder` a pixel thick in the palette's darkest shade, with the two presses under it at `kNoticePressesY` (132). Its three rows are the name, the score and the won-lost record, at 96, 104 and 112 (`kCardNameY`, `kCardScoreY`, `kCardRecordY`). The words and the card each take about half the room between the heading and the presses. Until the other player's profile has arrived neither the card nor its border is drawn. A named player with no drawn icon has the face of the role they take: Luigi's for the joiner, Mario's for the host.

Every word, and every position, is in `src/render/screens/connect/layout.h`, with checks that keep them on the screen and clear of each other.

## The link beat

The protocol meets the link around the frame's dispatch, in `src/main.cpp`'s `simTick`. `holdOpen` matters only to a room's host ([rooms.md](rooms.md#the-transport)):

```cpp
transport.holdOpen(game.room.hosting && /* a room's screen, or the approval over one */);
transport.drain(game);
// an icon that has just arrived is uploaded here (LinkState::opponentIconPending, RoomState::iconsPending)
kirpich::systems::twoPlayerPauseBeat(game, nowNanos);  // see "The pause"
dispatcher.tick(game, held, in.textEntered(), mouse);   // pointerInScreen(pointerState(in), …)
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
| `LinkMessage::RULES` | `RulesFrame` | `heart`, the round's heart rule (`GameFlowState::twoPlayerHeart`); `ghost` and `wins`, the game's rules (`GameFlowState::twoPlayerRules`) | 6 bytes |
| `LinkMessage::LEFT` | `LeftFrame` | `reason`, `kLeftByReset` | 4 bytes |
| `LinkMessage::HELLO` | `HelloFrame` | `password`, 16 characters, spaces past its end; `version`, `kLinkWireVersion` | 20 bytes |
| `LinkMessage::WELCOME` | `WelcomeFrame` | `version`; `ghost` and `wins`, the host's rules; `kind`, `count` and `maxPlayers`, the room's mode, how many it seats and the most it holds — `kNoRoomKind` (0), 0 and 0 from a Host Game | 9 bytes |
| `LinkMessage::REFUSED` | `RefusedFrame` | `reason`: `kRefusedPassword` (1), `kRefusedVersion` (2), `kRefusedBusy` (3), `kRefusedDeclined` (4), `kRefusedFull` (5) | 4 bytes |
| `LinkMessage::FIELD` | `FieldFrame` (`src/state/link_state.h`) | `cells`, 180 tile indices: eighteen rows of ten, top row first; `pieceY`, `pieceX`, `pieceTile`, `pieceXflip`, four each | 199 bytes |
| `LinkMessage::PAUSE` | `PauseFrame` | `held`: 1 while the sender holds the round paused, 0 once it lets go | 4 bytes |
| `LinkMessage::CONFIRM` | `ConfirmFrame` | `accepted`, always 1: the joiner accepts the game | 4 bytes |
| `LinkMessage::PROFILE` | `ProfileFrame` | `name`, 8 characters, all spaces when none is set; `iconEdited`; `icon`, 96 bytes, the shades two bits a pixel and the transparent pixels a bit each (`packIcon`); `score`, `achievements`, `playSeconds`; `onePlayerRounds`, `onePlayerScore`, `onePlayerLines`, `onePlayerTetrises`, zeros while the player hides them; `matches`, `matchesWon`, `matchesLost`, `twoPlayerRounds`; `singlePlayerShown` ([player-profile.md](player-profile.md#hiding-the-one-player-figures)) | 151 bytes |

| SEAT, SEAT_LEFT, ROOM, MATCH_START, MATCH_END, DEPARTED, OPPONENT_LEFT, RESULT, SCREEN, REMOVED | a room's | [rooms.md](rooms.md#the-messages) | 4 to 611 bytes |

Each frame is the engine's three-byte header and then the fields (see the engine's `messages.md`). `linkMessages()` answers the map with these twenty-three rows. `kLinkWireVersion` is 13. HELLO, PROFILE, WELCOME, REFUSED and CONFIRM are the pairing's ([The pairing](#the-pairing)); the rest cross only with the accepted peer, or between a room's host and its members. The first six are the protocol's. FIELD and PAUSE are the port's own, beside it, and change none of its bytes ([The opponent's field](#the-opponents-field), [The pause](#the-pause)). The last ten are a room's; in a room a FIELD also goes from the host to the players watching the match.

```cpp
using OwnProfile = std::function<LinkedProfile()>;         // this copy's profile as it is sent

class LinkTransport {
public:
    // a link that speaks linkMessages(), nothing open
    explicit LinkTransport(LinkNoticeWiring wiring = {}, OwnProfile ownProfile = {});
    [[nodiscard]] retropp::net::Status openInProcess(std::string_view pair, bool asDialer,
                                                     bool paired = true, std::string_view password = {});
    [[nodiscard]] std::optional<std::uint16_t> host(std::uint16_t port);   // listen on `port`, 0 for the OS's pick
    [[nodiscard]] retropp::net::Status dial(std::string_view hostName, std::uint16_t port,
                                            std::string_view password);
    void approve(GameContext& game);                       // welcome the held joiner
    void decline();                                        // refuse it
    void confirm();                                        // tell the host this copy accepts the game
    void reopen();                                         // give everything up
    void stopHosting();                                    // a room's members told it closed, then reopen
    void hangUp(GameContext& game);                        // reopen, and read unlinked at once
    void drain(GameContext& game);
    void send(GameContext& game);
    void announceLeaving();
    void serveRoom(Room& room);                            // a room: rooms.md
    void holdOpen(bool open) noexcept;
    bool startRoomMatch(GameContext& game);
    void restartRoom(GameContext& game);
    void reportResult(GameContext& game, bool won);
    void removeFromRoom(GameContext& game, int seat);
    void endRoom(GameContext& game);
    [[nodiscard]] bool dialed() const noexcept;
    [[nodiscard]] bool accepted() const noexcept;
    [[nodiscard]] std::uint16_t listeningPort() const noexcept;
};
```

The transport calls `ownProfile` each time it sends a PROFILE — when a HELLO goes out, and when a joiner is held — so the figures are the ones that stand then. Unset, it sends a default `LinkedProfile`: no username, no drawn icon, every figure zero. The host wires it over the player's profile and records:

```cpp
kirpich::systems::LinkTransport transport{
    kirpich::systems::LinkNoticeWiring{.now = nowNanos}, [&profile, &game, &settings] {
        return kirpich::linkedProfile(profile, kirpich::systems::profileFigures(game.stats, game.achievements),
                                      !settings.hideSinglePlayerStats);
    }};
```

`host` listens on every interface's IPv4 address, on `port`, or on a port the operating system picks when `port` is 0, and answers the port taken — `port` itself, or the pick — or nothing when it could not be taken. `dial` dials the host for at most `kDialTimeout` and, on `Ok`, sends a HELLO carrying the password and then this copy's PROFILE. `approve` and `decline` answer the held joiner and do nothing without one; `approve` does nothing for a joiner that has just gone, and the next `drain` lets it go. `confirm` sends the CONFIRM to the host that accepted this copy, and does nothing without one. `reopen` replaces the link with a fresh one: nothing open, no joiner held, nothing accepted, the drop detection disarmed. It is how a listener or a dial is given up, and how a copy hangs up on a peer it has: the other copy's next `drain` sees the connection gone, and this copy's `drain` reports nothing. `stopHosting` is how the program stops hosting (`ConnectWiring::stopHosting`): while the transport serves a room it first sends every member a REMOVED carrying `kRoomClosed`, which the link writes on its way out, so their copies read the room closed rather than a dropped link ([rooms.md](rooms.md#leaving)); then it reopens.

`drain` runs the pairing first. A hosting transport refuses every HELLO `pairingRefusal` does, holds the first it lets through until `approve` or `decline`, and sends it this copy's PROFILE; once the held joiner's PROFILE has arrived it fills `LinkState::opponentProfile` and sets `joinerKnocking`, which it clears if the joiner goes. The HELLO and the PROFILE behind it are read one after the other while the link goes on receiving, so a PROFILE can be read a drain before its HELLO: the transport keeps every PROFILE it reads, by peer, until that peer is held or gone. A dialing transport reads the host's PROFILE into `LinkState::opponentProfile`, then its WELCOME, takes its rules and is accepted, or its REFUSED — `ConnectState::status` takes the reason and the link is reopened — or finds the host gone without a word, which reads `NO_ANSWER` and reopens the link too. A transport serving a room runs the room's pairing in place of all that, and keeps `opponentProfile` as the room's screens last set it ([rooms.md](rooms.md#the-transport)); a joiner seated in a room applies the room's messages among the rest, in the same order. With nobody held, dialed or accepted after that, it clears `opponentProfile`. Then it sets `LinkState::linked` from whether the accepted peer is connected, forgets the opponent's field of a round that is over (`forgetOldOpponentField`), reads the nine messages an accepted peer sends and applies them in the order it sent them, by each arrival's `sequence`: a CLOCK to `onClockArrived`, a SHIFT to `onShiftArrived`, a BOARD to `onBoardArrived`, a PIECE_LIST to `onPieceListArrived`, a RULES to `onRulesArrived`, a FIELD to `onFieldArrived`, a PAUSE to `onPauseArrived`, a CONFIRM into `ConnectState::joinerConfirmed`, and a LEFT to `peerLeft`. In a room, a FIELD reaching a copy that watches the match goes to the match it watches, and a SCREEN, a REMOVED and the room's own messages are applied as [rooms.md](rooms.md#the-messages) says. It applies at most one CLOCK or SHIFT a drain: a second, and everything the peer sent after it, waits for the next drain, so each transfer is read before another can overwrite it, as the cable's single shift register has it — two bytes the network delivers together reach the protocol a tick apart. What waits from a peer the transport has stopped talking to is dropped, and everything that waits goes when the link reopens. Last, an accepted peer that has gone is accepted no more, so a host on its waiting screen takes the next joiner that dials in; and when the two had agreed to play, `peerLeft` runs.

`send` sends `LinkState::outgoing` in order to the accepted peer, then the garbage block if `sendBoard` is set, the piece list if `sendList` is and the round's rules if `sendRules` is, and clears all four. Then it sends whether this copy holds the round paused, if `sendPause` is set, and this copy's field, on a tick `fieldCrossesThisTick` holds. Last, a joiner playing a room's match sends its whole screen on a tick it has changed while it crosses — the master's round, or the winner's victory screen ([rooms.md](rooms.md#watching)). With nothing accepted, or a peer whose outgoing bytes are full, nothing is sent; a field dropped that way is replaced by the next tick's, and a pause or a screen is sent again. A message missing from the map is a programming error and asserts.

`hangUp(game)` reopens and sets `LinkState::linked` false at once rather than at the next `drain`; the host's reset closure calls it before every reset, whatever the screen (see [A dropped link](#a-dropped-link)). `announceLeaving` sends a LEFT at once, outside the tick's queue, when a peer is accepted and connected, and leaves the connection up; the other copy reads it as this one gone. Nothing in the game sends one: its ways out of play hang up.

`dialed()` is true on the joiner, and on the in-process end opened as the dialer, and decides the tie-break above. The in-process pair is how the tests run the real link with no network. `paired` true treats the far end as accepted and the game as agreed to, and no profile crosses; false runs the pairing as a dialed peer does, with `approve` the test's to call:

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

`installTwoPlayerSetupHandlers(dispatcher, wiring)` puts seven handlers in their slots, and the countdown in `GET_READY` ([The countdown](#the-countdown)). One `TwoPlayerWiring` serves the setup and the round:

```cpp
using MusicQuery = std::function<std::optional<MusicId>()>;

struct TwoPlayerWiring {
    std::function<std::uint8_t()> draw;         // the piece randomizer, which the master's list is drawn from
    std::function<std::uint8_t()> garbageFold;  // the garbage fill's pick, which lays the master's garbage
    NowNanos      now{};           // the clock a round is timed against
    MusicQuery    currentMusic{};  // the song the driver is playing, for the danger music
    SoftResetHook softReset{};     // the Start+Select+B+A chord
    const PlayerProfile* profile = nullptr;  // this player's, for their name and their icon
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
    .profile      = &profile,
};
kirpich::systems::installTwoPlayerSetupHandlers(dispatcher, twoPlayerWiring);
kirpich::systems::installTwoPlayerRoundHandler(dispatcher, twoPlayerWiring);
kirpich::systems::installTwoPlayerVictoryHandlers(dispatcher, &profile);
```

An unset `now` records every round at a length of zero; an unset `currentMusic` answers no song; an unset `softReset` does nothing; and with no `profile` this side is MARIO or LUIGI, with the face. The handlers read the profile each time they lay a screen, so it has to outlive the dispatcher.

| State | Handler | What the player sees, and what it leaves |
|---|---|---|
| `INIT_2P_MUSIC_SELECTION` | `initTwoPlayerMusicSelection` | The config screen's music box, the game-type cursor hidden. Protocol at `ACKNOWLEDGE`, register and transmit byte zeroed, the received-garbage pipeline and the wipe cleared, the sound driver reinitialized. |
| `SELECT_2P_MUSIC` | `selectTwoPlayerMusic` | The master moves the music cursor; the slave's follows. The master sends its music byte on each completed transfer, then `kSerialMusicChosen` once A or Start is pressed, or the music its cursor is on is clicked. The slave answers `kSerialMusicAck` every time. Both leave for the height screen on the confirm. |
| `INIT_2P_DIFFICULTY` | `initTwoPlayerDifficulty` | The master draws three pieces it throws away and the round's 256. Both show the difficulty backdrop, empty the field, request a send and build the attack row of ten bricks. A first round goes on to the two players' [names](#the-names-and-the-icons) on the plates and in the title, the music, a face for each side with no icon of its own, both height cursors and a cleared tally. |
| `SELECT_2P_HEIGHT` | `selectTwoPlayerHeight` | Each side walks its own cursor over two rows of three heights and sees the other's move. The master's height is `marioStartHeight`, the slave's `luigiStartHeight`. The master's A or Start, or its click on the height its cursor is on, sends `kSerialStartGame`, and the transfer that carries it is the round start on both: the master lays its starting garbage, and the round's init follows. |
| `INIT_2P_GAME` | `initTwoPlayerRound` | The round's screen in both maps, the PAUSE label in the second, thirty lines, level 1, this side's face unless the player has an icon of their own, its starting height, Type B. The master sets the round's heart rule and asks for the round's rules to be sent; both take the gravity from the heart rule. Protocol at `RECEIVE`, and the countdown from 3. |
| `GET_READY` | `getReadyFrame` | The countdown over the round's screen: `get ready` over 3, 2 and 1, half a second each, inside both fields ([The countdown](#the-countdown)). When 1 has stood its half second, the bulk transfer follows. |
| `INIT_2P_GAME_2` | `twoPlayerBulkTransfer` | The bulk transfer, below. The screen does not change. |
| `PREPARE_GARBAGE` | `prepareTwoPlayerRound` | The field is revealed row by row. At the reveal's fifth step: the height gauge's eighteen objects, parked off screen, and the attack row's hole. When the reveal ends: the round-start barrier, then the protocol at `EXCHANGE`, the piece sprites, the music, and `TWO_PLAYER_GAME`. |

**The mouse on the setup screens.** The music screen is the master's: a click on another choice moves its cursor there as the pad does, and a click on the choice its cursor is on confirms it. On the height screen each copy clicks its own cursor's heights (`kMarioStartHeightCursorCoordinates` for the master, `kLuigiStartHeightCursorCoordinates` for the slave): a click on another height moves the cursor there with TINK, and the master's click on the height its cursor is on sends the start code. The other side's heights are not a copy's to click, the slave's click on its own height starts nothing, and the right button does nothing on either screen, as B does nothing. A choice is found where its cursor is drawn ([menu-screens.md](menu-screens.md#the-mouse)).

**The music screen's first exchange.** The slave's first completed transfer is the handshake's, which carried no music. The slave reads whatever its receive byte held, so its music byte is outside the four choices for one exchange. `positionMusicTypeSprite` and `switchMusic` do nothing with such a byte, and the master's next byte corrects it.

**A rematch skips the height screen.** With `subsequentRound` set, the difficulty init stops after the attack row and runs the round start in the same tick: the master lays its garbage, and both copies run the whole round init, which ends in the countdown. The next round starts after the countdown, with the first round's heights and music, a cleared field, and a piece list the master has just drawn fresh.

### The countdown

Before every two-player round — a first round after the height screen, and every rematch round — both copies count down over the round's own screen, so the two players see the round they are about to play before their pieces fall. Inside each of the two fields — the player's own and the other player's beside it — `get` stands over a dotted rule, `ready` over a dotted rule under it, and the count's digit under them: 3, 2 and then 1, each for half a second (`kGetReadyCountTicks`, 30 ticks), a second and a half in all. The words stack as the one-player pause message's do, and the rule is the pause message's dotted tile. In a Host Game and in a room alike; single player never enters it.

```cpp
struct GetReadyState {
    std::uint8_t  count = 3;  // the number in the fields: 3, 2 or 1
    std::uint16_t ticks = 0;  // since `count` last changed
};
void getReadyFrame(GameContext& game);
void installGetReady(GameStateDispatcher& dispatcher);
[[nodiscard]] bool countdownShown(GameState state) noexcept;
[[nodiscard]] Sprites FieldCountdown(int fieldX, std::uint8_t count, const TileAtlas& atlas, std::uint8_t ramp);
```

The round's init lays the round first and ends in `GET_READY` with `GameContext::getReady` reset, so every round counts from 3 over the field as the round has it before its garbage is revealed. `getReadyFrame` counts, and when 1 has stood its half second it resets the countdown and goes to `INIT_2P_GAME_2`, the bulk transfer: a copy that finishes counting first waits at the transfer's first sync for the other, as it waits at any sync.

**The round's screen is up while it counts.** `twoPlayerRoundOnScreen` holds on `GET_READY`, so the screen stands at the left of the two-player picture with the other player's field beside it, and each copy's field crosses the link as it does in play. Each copy draws its own count in both fields: `countdownShown` holds on `GET_READY`, and the host program adds `FieldCountdown(get_ready::kOwnFieldX, count, …)` and `FieldCountdown(get_ready::kOtherFieldX, count, …)` — the fields' first pixels, 16 and 168 — among the round's sprites. The two copies count in step but for the one-transfer lag. `FieldCountdown` centers each word and the digit across the field's ten columns at y 24, 40 and 72 (`kGetWordY`, `kReadyWordY`, `kCountY`), a rule `kRuleDrop` (8) under each word, one rule tile under each of its glyphs, drawn as a sprite through `resolveSpriteTile(kRuleTile, TileSheet::GAMEPLAY, …)`; the rule tiles are keyed `countdown-<fieldX>-rule-<n>`.

**The master's rules go out before the count.** The RULES message leaves on the tick the round is laid, as it did before the countdown, and the starting garbage and the piece list follow the count. The send a rematch's difficulty init requests is withdrawn at the round start, so the master clocks no byte at a slave that is still counting. No press acts on the countdown — the reset chord still resets — and the round's pause cannot be taken. The music the music screen started plays on. A drop during it goes to the dropped-link notice, as it does on every two-player screen past the title. The names, the pair of faces, the height cursors, the music call and the tally clear are first-round only.

### The names and the icons

A player with a username is named by it on every screen of two-player play, and one with an icon of their own is pictured by it. A player with neither is MARIO or LUIGI, with that face, by the role their copy took. One call answers for both sides, from this player's profile and the one the link holds:

```cpp
struct TwoPlayerSide {                        // src/systems/two_player_names.h; defaulted ==
    std::optional<Username> name{};           // nothing: the player has set none
    bool                    ownIcon = false;  // drawn, or taken from the library
};
struct TwoPlayerSides { TwoPlayerSide master{}, slave{}; };

TwoPlayerSides   twoPlayerSides(const GameContext& game, const PlayerProfile* own) noexcept;
std::string_view sideName(const TwoPlayerSide& side, SerialRole role) noexcept;   // the username, or mario / luigi
```

The handlers that lay a screen and the frame that draws over it both ask `twoPlayerSides`, so what is written and what is drawn agree. The view `sideName` returns points into the side it was given.

**The height screen's names are cells of its map.** `writeHeightScreenNames(map, sides)` writes both plates and the title after the stored screen is loaded, each cell a letter on white. A plate is as many cells as its name has characters, and the cells a longer name would take keep the screen's pattern (`plateCol`):

| Name | Starts at column | So an eight-letter name takes |
|---|---|---|
| five characters or fewer | 3 | — |
| six to eight | 2 | columns 2 to 9, one to the left of where a five-letter name stands and two to its right |

The title is `<master> vs.<slave>` on row 2, spaced as the stored screen spaces it and centered between the frame's two sides (`heightTitleText`, `heightTitleCol`). Two sides with no username write the stored screen's own cells, so it is unchanged.

**A title too long for one line is stacked.** The frame leaves eighteen columns, so two names of fourteen characters together fit and fifteen do not (`heightTitleFits`). The map then keeps `vs.` alone on the row, and the frame draws the two names after it (`stackedTitleColumns`): the master's `kStackedLift` (4) pixels above the row and the slave's as far below. They are glyphs (`StackedTitleNames`), each over a white rectangle (`StackedTitlePlates`), so they look as the map's letters do. The rectangles are regions of the background layer, beside the ghost piece's, which puts them over the pattern and under the letters.

**An icon stands where the face's objects would.** It has no tile, so it cannot go through the object buffer: the handler leaves that side's four objects as the clear left them, and the frame draws the icon at the same place — in either box of the height screen (`HeightScreenIcons`), or in the round's own box beside the field (`RoundIcon`), which shows this player alone. It draws in the palette of whoever is looking.

| Asks | True |
|---|---|
| `twoPlayerHeightScreenShown(game)` | in `SELECT_2P_HEIGHT` alone: the stacked title. The countdown follows it |
| `twoPlayerHeightFacesShown(game)` | in `SELECT_2P_HEIGHT` alone: the icons. The round start clears the faces a frame before the screen goes |
| `twoPlayerRoundOnScreen(game)` | while the round is on the display: the round's icon |
| `twoPlayerResultShown(game)` | while the link-cable art is loaded in two-player play: the [result screens' names and icons](#the-screen) |

The host asks all four each frame and adds what they call for to the sprites, with `ownIcon` and `opponentIcon` handed over by role.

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
2. `handleStartSelect` — the reset chord ends the frame, and Start pauses or unpauses ([The pause](#the-pause)).
3. A paused frame ends here.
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

Either copy can pause the round, with Start or with Escape, and only the copy that paused can let it go. That is the port's own law: on the cartridge the pause is the master's alone.

Each copy tells the other when it starts holding the pause and when it stops, in a PAUSE message beside the protocol, and the round is paused while either of them holds it:

```cpp
struct LinkState {                  // src/state/link_state.h
    bool pausedHere = false;        // this copy is holding the pause
    bool pausedThere = false;       // the other copy is, as it last said
    bool sendPause = false;         // pausedHere has changed and has yet to be sent
    // ...
};

void onPauseArrived(GameContext& game, bool held);                     // src/systems/two_player_round.h
void twoPlayerPauseBeat(GameContext& game, const NowNanos& now = {});
void applyTwoPlayerPause(GameContext& game, const NowNanos& now = {});  // src/systems/gameplay.h
```

Start (`handleStartSelect`) turns `pausedHere` on or off; on a copy the other one has paused, it does nothing. `applyTwoPlayerPause` puts the result into effect when it changes: pausing banks the round's played time, pauses the music and prints PAUSE (`printTwoPlayerPause`) in row 7, columns 14–18 of the map in play — the panel's blank strip between the height and the lines; unpausing re-stamps the time, resumes the music and erases the word (`eraseTwoPlayerPause`). The round never leaves its map.

The host calls `twoPlayerPauseBeat` every tick between `drain` and the dispatch. In a round, or under the settings screen or a room's Room menu over one, it puts what the other copy said into effect, takes down a settings screen or Room menu the pause was holding up, and settles a tie: when both copies pause at once the master keeps the pause, and the slave lets go of its own and says so.

**The exchange stands still.** A paused frame reads nothing and sends nothing, so a status byte that has already arrived waits, an attack in it included, and is read when the round resumes. The same holds for a round that ends on one copy just as the other pauses: the copy that paused learns how it ended when it lets go.

**The pause screen.** On both copies the field gives way to what a one-player pause shows: a blank field, the message that Start continues the game, `hit a` over `settings` under it at rows 14 and 15, and neither piece on screen. While the mouse is over the picture they say to click: `click here to continue game`, a click on it continuing as Start does on the copy that paused, and `click here` over `settings`, a click on it opening the settings screen as A does. The message is there only on the copy that paused, because Start does nothing on the other. On a room host's copy (`hostsRoomRound`, `src/systems/picture.h`) `hit select` over `room` stands under the settings hint, at rows 16 and 17, each line centered across the field, whichever copy paused. The face, the gauge, the panel and the opponent's field stay as they are.

```cpp
// src/render/two_player_pause.h
[[nodiscard]] bool   twoPlayerPauseShown(const systems::GameContext& game) noexcept;  // a two-player round, up and paused
[[nodiscard]] Cells  PausedField(bool canContinue, bool roomHint, const TileAtlas& atlas, std::uint8_t ramp);
[[nodiscard]] Layers TwoPlayerPauseScreen(bool canContinue, bool roomHint, const TileAtlas& atlas,
                                          std::uint8_t ramp);

// src/systems/gameplay.h
void stampRoomHint(BackgroundMap& map);   // "hit select" at kRoomHintRow (16), "room" under it
```

`TwoPlayerPauseScreen` is two layers over the sprites: `pause-field`, the field's ten columns, stamped by the same calls that write the one-player paused screen (`stampPauseMessage`, `stampSettingsHint`) and, with `roomHint`, by `stampRoomHint`, and `pause-preview`, the next-piece box's inside, blank. The program passes `game.link.pausedHere`, `hostsRoomRound(game)` and `game.screens.pauseMouseHere`, which picks the mouse's words for the message and the hint. It is drawn and never written into the map, because the map is what the other copy is sent of this field: the opponent goes on seeing the field, not the pause.

A opens the settings screen from a two-player pause as it does from a one-player one, on either copy. On a room host's copy Select opens the room's Room menu over the paused round ([rooms.md](rooms.md#over-the-hosts-round)), which B leaves for the round, still paused; everywhere else Select toggles the next-piece preview, paused or not.

The copy that paused has left its own settings screen by the time it unpauses, because Start is read only from the round. The other copy may still have one up, and the round cannot run on one copy alone, so the end of the pause closes it: `twoPlayerPauseBeat` calls `closeSettings` ([settings.md](settings.md#the-screens)) on whatever is over the round — or, under a room host's Room menu, `closeRoomMenuOverRound`, which takes down the menu, a profile opened from it and a question it is asking — and the dispatch that follows finds `TWO_PLAYER_GAME` already running. A press of A on that same frame opens nothing.

### Quitting to the title screen

The settings screen's `exit game` row offers `title` from a paused round, on either copy. The answer calls the host's `SettingsWiring::leaveRound`, which in a two-player game calls `LinkTransport::reopen` — the connection closes — and then ends the round and counts the match as abandoned. The machine is reset and the copy goes to its title screen. The other copy sees the connection fall and shows the notice ([A dropped link](#a-dropped-link)). Nobody is linked afterward, so two-player Start opens the connection menu on both.

Quitting a one-player round leaves a link between two copies open.

The reset chord parts two copies the same way, from any screen and from either copy: the host's reset closure calls `LinkTransport::hangUp` before it resets, the other copy sees the connection fall and shows the notice, and two-player Start opens the connection menu on both.

## The opponent's field

Beside the round, each copy shows the other's: their field in its frame, their piece falling in it, their wipe, their line-clear flash and their game-over curtain. It is a picture and nothing more. A round plays the same whether or not a field arrives, and the gauge beside the player's own field is still the cartridge's.

### What crosses

```cpp
struct FieldFrame {                                       // src/state/link_state.h
    std::array<std::uint8_t, kFieldCells>      cells;     // 180, every one a space by default
    std::array<std::uint8_t, kFieldPieceParts> pieceY{}, pieceX{}, pieceTile{};
    std::array<bool, kFieldPieceParts>         pieceXflip{};
};

[[nodiscard]] bool       fieldCrossesThisTick(const GameContext& game) noexcept;
[[nodiscard]] FieldFrame fieldFrame(const GameContext& game);
void onFieldArrived(GameContext& game, const FieldFrame& frame);
void forgetOldOpponentField(GameContext& game);
```

`fieldFrame` reads the displayed map's field window — rows 0–17, columns 2–11 — and the falling piece's four entries of the object buffer, from entry 4. It is the map rather than the board, so the receiver sees what the sender's player sees. `LinkTransport::send` sends one a tick while the sender's round is on its screen (`twoPlayerRoundOnScreen`), which at sixty ticks a second is about 12 KB a second each way.

`onFieldArrived` keeps the newest in `LinkState::opponent`. `forgetOldOpponentField` empties it once this copy's round is over, so the next round opens on an empty field rather than on the last one's final board. An empty field is every cell the space (`$2F`), not zero: tile 0 is the digit.

### Where it is drawn

Two-player play is drawn into a wider picture, 256 × 144, from the connection menu on, so the window keeps one size from two-player Start to the title ([rendering.md](rendering.md#the-picture--srcsystemspictureh-srcrenderpictureh)). During a round the player's own screen is at the left, unchanged, and the added 96 pixels hold the opponent's side:

```cpp
[[nodiscard]] Cells   OpponentField(const FieldFrame& field, const TileAtlas& atlas, std::uint8_t ramp);
[[nodiscard]] Sprites OpponentPiece(const FieldFrame& field, std::uint16_t tick,
                                    const TileAtlas& atlas, std::uint8_t ramp);
```

`OpponentField` is twelve columns by eighteen rows: a frame column, the ten cells, a frame column. The two frame columns are columns 1 and 12 of the round's own backdrop (`kMultiplayerGameplayTilemap`), so both fields stand in the same frame. The host gives it a layer of its own, `opponent-field`, through `TileLayer` ([declarative-screens.md](declarative-screens.md#the-three-aggregates)), starting at pixel `kOpponentFieldX` (160).

`OpponentPiece` is up to four sprites among the game's own, each `kOpponentPieceOffsetX` (152) pixels right of its place on the opponent's screen, which lands it in their field here. A part that is off their screen, or that they have hidden, draws nothing. Its keys change with the tick, so the piece lands on its next cell rather than gliding there.

Both draw through the player's own palette, not the opponent's.

### When it is there

| On this copy | The player's side | The opponent's side |
|---|---|---|
| The connection menu, or the username notice two-player Start shows in its place, and every connect screen | centered in the wider picture | — |
| The profile screens, the icon editor and the icon library | centered | — |
| A room's lobby, and the Room menu over it | centered | — |
| The music and height screens | centered | — |
| A round, from the countdown to the final board's hold | at the left | their field |
| The settings screen, or any it opens, over a pause | centered | — |
| The victory and defeat screens, the end-of-match screen and Room Updates, the two notices | centered | — |
| A room's match this copy watches | the master's relayed round at the left, then the winner's relayed victory screen, centered | the challenger's field, beside the round ([rooms.md](rooms.md#the-watched-match)) |
| The settings screen, or any it opens, over a watched match | centered | — |

A copy whose settings screen is up sends no field, because the map holds that screen, so the other copy goes on showing the field it was last sent. The round is paused on both by then, so nothing in it is moving.

## The round's end and the match

`installTwoPlayerVictoryHandlers(dispatcher, profile)` puts six handlers in their slots. `profile` is this player's, read for their username by the two inits; null, this side is MARIO or LUIGI.

| State | Handler | What it does |
|---|---|---|
| `TWO_PLAYER_END_JINGLE` | `twoPlayerRoundEnd` | Once `timer1` runs out: the protocol at `ACKNOWLEDGE`; a round both sides ended the same way in the same exchange — this side topped out and read the other's `$AA`, or finished its lines and read the other's `$77` — is marked as not counting; the round-end barrier. Through it, the outcome is recorded, and the copy goes to `INIT_2P_VICTORY` if it won and `INIT_2P_DEFEAT` if not, with `timer1` at 40 and the screen's beat count (`coarseCountdown`) at 29. |
| `INIT_2P_VICTORY` | `initTwoPlayerVictory` | Once `timer1` runs out: this side's tally up unless the round does not count, the screen drawn, the winner's three sprites (Mario's on the master, Luigi's on the slave), the crying loser hidden for a round that does not count, and the round music — or the match music when the tally has won the match (`winningTally`). |
| `INIT_2P_DEFEAT` | `initTwoPlayerDefeat` | The same for a loss: the other side's tally, the loser's two sprites, the small winner hidden for a round that does not count. |
| `TWO_PLAYER_VICTORY` | `twoPlayerVictoryScreen` | The victory screen's animation, until it is left. |
| `TWO_PLAYER_DEFEAT` | `twoPlayerDefeatScreen` | The defeat screen's animation, until it is left. |
| `INIT_2P_GAME_3` | `twoPlayerRematch` | Once `timer1` runs out: the objects cleared, the not-counting mark cleared, the rematch barrier. Through it, the sound driver is reinitialized. While no tally has won the match the copy goes to `INIT_2P_DIFFICULTY` with `subsequentRound` set, so the next round starts at once; once one has (`matchWon`) the match is recorded and the copy goes to the end-of-match screen, `ROOM_RESULT` (`enterRoomResult`, `src/render/screens/room/room_screens.h`), where in a Host Game the master's Start begins a new match from the height screen. |

The wait before the barrier is the round's own: a side that finished its lines waits the 100 frames of the stage-clear music the line clear started, and a side that topped out waits for its curtain.

### The screen

Victory and defeat are one screen, drawn into the first background map in the link-cable art (`TileSheet::MULTIPLAYER_BURAN`): the map cleared (`clearFirstBackgroundMap`), the top banner in rows 0–3 and the bottom banner in rows 12–17. On every copy this side's own name is on the bottom banner's plate and the other side's on the top one. The stored banners have MARIO at the top and LUIGI at the bottom, so for two players with no username the slave's copy shows them as they are and the master's the other way round.

**A username is drawn, not written.** The art has no font, only the letters its own words need. For a player with a username the handler leaves the plate's five cells blank and the frame draws the name over them (`ResultNames`, `src/render/two_player_names.h`). A name longer than five characters takes two lines, its first five above the rest, and its plate grows to hold both: the handler moves the plate's dashed top edge up a row and leaves the row it was on blank too.

Each side's rounds are stamps along its banner — this side's from row 15, column 7, the other side's from row 1, column 7, each stamp two by two tiles and the next three columns along. A side stamps its own face for each round it won: the master's stamps are Mario's face (tiles from `$8F`), the slave's are Luigi's (from `$93`).

**A player's icon takes the face's place here too**, and is drawn rather than written, as it is [everywhere else](#the-names-and-the-icons). The handler writes no stamps for a side with an icon of its own, and the frame draws the icon in the boxes the face would stand in (`ResultIcons`, `resultStamps`). On the victory screen the big winner wears it for a head (`WinnerIcon`): 16 × 16 over the sixteen-pixel-wide head, where the object for the head is that frame, so it jumps with the body. Under it the winner wears its shoulders (`WinnerShoulders`), which the head's own tiles carried: over the body while it stands and under it with the arms up, Luigi then wearing a picture of his own for that pose, and not at all under one of the game's own faces ([player-profile.md](player-profile.md#the-winners-shoulders)). With his arms up beside such an icon, Mario's two hands are drawn from a picture of the whole hand in place of their own objects (`WinnerRaisedHands`, [player-profile.md](player-profile.md#the-winners-raised-hands)), and the lower part of Luigi's two arms, which his head's lower tiles carried, from a picture of it (`WinnerRaisedArms`, [player-profile.md](player-profile.md#luigis-raised-arms)). On the defeat screen nothing changes. The big character there is the loser, and the small winner is drawn from behind.

A match is first to the host's wins ([The host's rules](#the-hosts-rules)), and the row has four boxes. To four wins or fewer each won round is a stamp. At four the match is the cartridge's: unless the round does not count, the screen promotes a tally of four to five, and a side at five has four stamps. Past four wins a side's first box holds its face, once it has won a round, and the boxes after it the tally's decimal digits, a digit a box, up to `999`: the frame draws them in ink, centered in each box's inside (`ResultTallies`, `kTallyInset`), keyed `2p-tally-top-<n>` and `2p-tally-bottom-<n>`. A side whose tally has won the match has its NAME WINS! over the middle of the screen (row 5, column 5), underlined with the gauge's bar tile. For a player with a username the handler leaves the name's width blank, writes ` WINS!` after it in the banner's letters and underlines the whole, and the frame draws the name.

### The animations

Every 25 frames is a beat, and each beat counts `coarseCountdown` down by one.

- **Victory.** The big winner jumps: both halves' `y` toggle between `$50` and `$60`, and their frame flips. The small loser cries, its frame flipping every 15 frames. Once the tally has won the match, from beat 7 the loser sinks two pixels a frame until it is below the ground, then a small cloud of crash smoke stands where it went, with the sinking sound; at beat 6 the smoke goes.
- **Defeat.** The small winner jumps between `$60` and `$68`; the big loser cries. Once the tally has won the match, from beat 7 the loser sinks four pixels a frame and is hidden once below the ground; at beat 6 a large cloud of smoke stands where it went, with the sinking sound; at beat 5 it goes.

**PUSH START** shows on the jump's high half, nine objects from entry 24, and only on the master, because only the master's Start leaves — and never once a tally has won the match.

### Leaving the screen

The master leaves on Start, or, once a tally has won the match, when `coarseCountdown` reaches zero; it sends `kSerialStartGame` as it goes. The slave leaves when it reads `kSerialStartGame`, checking its received byte every frame. Leaving goes to `INIT_2P_GAME_3` and sets `transferCompleted` to that state's byte (`$1F`) — a non-zero value where a clear was meant, which the rematch barrier's first frame reads as a completed transfer.

### The end-of-match screen

A won match goes on from the rematch barrier to `ROOM_RESULT`, the end-of-match screen, through `enterRoomResult` (`src/render/screens/room/room_screens.h`):

```cpp
void enterRoomResult(GameContext& game, bool won, bool report);
```

It resets the room's screens' state (`GameContext::roomScreen`) and keeps `won`. In a Host Game it also counts the match in the other player's profile (`LinkState::opponentProfile`, through `countMatch`, `src/systems/profile_figures.h`), so the record on their card keeps up with the matches played since it crossed. A room's form of the screen, and the report it owes the room's host, are [rooms.md](rooms.md#the-end-of-match-screen)'s.

A Host Game's screen is `you won!` or `you lost!` at y 32, `the next challenger` at 72, and the other player's card under it in its border — the same opponent, so the screen is the rematch screen. The card's face is the role the other player takes. The master's screen shows `push start` at 132. The master's Start, or its click on that line, puts `kSerialStartGame` in `tx` and `sendPending` and goes to `INIT_2P_DIFFICULTY` with `subsequentRound` false, so the height screen clears the tallies and a new match begins. The slave goes the same way when it reads `kSerialStartGame`. Nothing else acts on this screen: it has no way back, and the protocol stays as it is, since the next match starts over it.

## The rules

A round is played by one set of rules on both copies, and recorded under it: the heart rule, and the rules the host set on the Game Rules page. `initTwoPlayerRound` on the master sets `LinkState::sendRules`, so the RULES message carries both out at the end of that tick — before the countdown and the bulk transfer's first sync, so it reaches the slave before its round begins. `onRulesArrived` on the slave takes them; on the master it does nothing.

### Heart

The master's heart setting governs the round. `initTwoPlayerRound` on the master sets `GameFlowState::twoPlayerHeart` from it: 1 for heart gravity, 0 otherwise. The slave recomputes the gravity when the rule arrives; nothing has moved yet, so the change cannot be seen. Both copies take `framesPerDrop` from `twoPlayerHeart`, and both record the round under the same heart flag. The slave's own heart setting plays no part. A two-player round has no level-up and prints no level, so nothing else reads the rule.

### The host's rules

```cpp
inline constexpr std::uint8_t kDefaultWins = 4, kWinsLow = 1, kWinsHigh = 255;   // src/state/game_rules.h
struct GameRules {
    bool         ghost = false;          // the falling piece casts a shadow on the row it would land on
    std::uint8_t wins  = kDefaultWins;   // the round wins that take a match
};
```

| Where | What it holds | Who sets it |
|---|---|---|
| `ConnectState::rules` | what the host is choosing | the Game Rules page, `wins` following `ConnectState::wins` on the page Host Game opens; the ghost piece off each time a setup screen opens from the menu, and the wins at four for a game or `kRoomDefaultWins` (1) for a room |
| `Announce::rules`, `FoundHost::rules` | what a searching copy reads of a host | the host's announce |
| `GameFlowState::twoPlayerRules` | the rules of the game being played | the host when it starts hosting, the joiner from the WELCOME, which its confirm screen shows, and the slave again from the RULES at each round's start; a `wins` of zero arriving reads as one |

A reset hangs up before it resets, so it returns `twoPlayerRules` to the ghost piece off and four wins and forgets the other player's profile (`softReset`, [boot.md](boot.md)). The next game's rules are set again by whoever hosts it.

**The shadow.** With `ghost` on, the falling piece casts its shadow on both copies, whatever either player's own ghost setting says; with it off, neither does. `ghostPieceOn` reads the rule in `TWO_PLAYER_GAME` and the player's setting everywhere else. The shadow stands aside while the pause is shown, and the opponent's field is drawn without one. The settings screen's `ghost` row is dimmed and locked while the screen is over a two-player round, because the setting decides nothing there ([settings.md](settings.md#the-drawn-parts)).

**The wins.** A match is first to `wins` round wins, on both copies. The tally that wins it is `winningTally(rules)` (`src/systems/two_player_round.h`): `wins` itself, except at four, where the match is the cartridge's — first to four, the fourth win shown as five ([The screen](#the-screen)). `matchWon(multiplayer, rules)` asks either side's tally. The result screens, their music and their leave, the rematch and `recordMatchEnd` all read the rule from `GameFlowState::twoPlayerRules`. The rule names no statistics set: it decides how long a match is, not how a round is played.

```cpp
[[nodiscard]] constexpr std::uint8_t winningTally(const GameRules& rules) noexcept;
[[nodiscard]] constexpr bool matchWon(const MultiplayerState& multiplayer, const GameRules& rules) noexcept;
```

## Recording

A two-player round is recorded on both copies, into a table of its own (see [`statistics.md`](statistics.md)):

- `beginTwoPlayerRound` opens the round when the bulk transfer finishes, in `StatsState::twoPlayer` at the set its rules name (`twoPlayerRuleSet`, from `twoPlayerHeart` and `twoPlayerRules`) and this side's own start height, and opens the match block, under the same rules, on the match's first round. It arms no achievement round, so a two-player top-out raises no round-end check.
- The round's drops, pieces and clears go to that slice's `play` counts through the calls every round uses. It is closed where play stops: this side's lines done, its top-out (`initGameOver`), or the other side's top-out read in `readRoundStatus`.
- `recordGarbageSent` and `recordGarbageReceived` count each attack, at the compose and at the apply.
- `recordTwoPlayerOutcome` counts the round's result at the round-end barrier.
- `recordMatchEnd` counts a match a side won — its tally at `winningTally` — at the rematch barrier; `recordMatchAbandoned` counts one that ended early — a reset, a quit to the title screen, the end of the run, or a dropped link.
- `recordLinkDropped` counts the other copy leaving.

The table persists in the `stats-2p` save document. The statistics screen shows it on its `2p` row, a branch of pages read by start height and by the ghost rule, and the All Time pages count two-player play as a fourth mode under their `players` and `heart` rows, where `2p ghost` is the rounds played with the ghost piece ([`statistics.md`](statistics.md#the-screens)).

## A dropped link

The other copy can leave a game both have agreed to in two ways, and both arrive through `LinkTransport::drain`. The connection falls when the other copy closes, quits the round to its title screen, does the reset chord (the host's reset closure calls `hangUp` before every reset), or the network between them fails. A LEFT arrives when the other copy calls `announceLeaving`, over a connection that stays up. Either way the transport calls `peerLeft`:

```cpp
struct LinkNoticeWiring {
    NowNanos now{};  // the clock an abandoned round is closed against
};
void peerLeft(GameContext& game, const LinkNoticeWiring& wiring = {});
```

| Where this copy is | What `peerLeft` does |
|---|---|
| On the notice already, or on the notice a removed player sees | Nothing. |
| No role elected, or the title or copyright screens, and not seated in a room | Counts the drop and returns the protocol to boot. Nothing is shown, and the title screen's cursor stays where it was. |
| Anywhere else — the setup screens, a round, the result screens, and any screen of a copy seated in a room (`RoomState::inRoom`) | Counts the drop, closes the round and abandons the match (each does nothing when none is open), closes a settings screen open over the round or over a match this copy watches, and a room host's Room menu open over its round, returns the protocol to boot, forgets the room (`RoomState::reset`), clears the pause, stops the music, and goes to `LINK_DROPPED`. |

A room's member reads its host going this way. A player whose opponent leaves a room mid-match is told by the host instead, and goes on in the room as the winner; a player the host removes from the room is told so, and goes to a notice of its own ([rooms.md](rooms.md#leaving)).

Returning the protocol to boot clears `MultiplayerState` and the cable's protocol fields — `staged`, the handshake wait, the bulk step, the three message flags and the queued bytes — and keeps `LinkState::linked`, `serialEnabled`, `opponentProfile` and `opponentIconPending`, which describe the cable and who is on it rather than the conversation. After a LEFT the connection stays up. After the connection falls nothing is accepted, and two-player Start leads to the connection menu again; a host still listening answers a joiner that dials in as busy until its player hosts again.

`LINK_DROPPED` is the notice: a warning icon and CONNECTION DROPPED on the plain backdrop — or GAME ENDED BY HOST, when the room this copy was seated in was closed by its host (`roomClosedByHost`, `LinkState::roomClosedByHost`, [rooms.md](rooms.md#leaving)), which is not counted as a drop. `returnProtocolToBoot` clears `roomClosedByHost`, so a link that drops afterward reads CONNECTION DROPPED again. Confirm or Start goes to `INIT_TITLE_SCREEN` (`linkNotice`, installed by `installLinkNotice`); every other press does nothing. A handshake byte arriving while it is up changes nothing.

The screen is built from components, as the achievements notice is: `render::LinkNotice(atlas, ramp, roomClosed)` returns a backdrop layer (`link-notice-backdrop`) and a sprite layer (`link-notice`, z `kLinkNoticeZ`) holding the icon and two lines, `WarningNotice(lines, atlas, ramp)` ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)): the icon at (16, 56), and the lines two `Glyphs` runs from x 40, the first on the icon's top line and the second 12 below it — CONNECTION and DROPPED (`kDroppedNoticeLines`), or with `roomClosed` GAME ENDED and BY HOST (`kRoomClosedNoticeLines`, `layout.h`); the program passes `LinkState::roomClosedByHost`; the host's render loop draws the notice whenever `linkNoticeShown(gameState)` holds. `WarningIcon(x, y, atlas, ramp)`, inside it, is four sprites keyed `link-warn-tl`, `link-warn-tr`, `link-warn-bl` and `link-warn-br`: the quarters of a 16 × 16 picture — the settings screen's arrow turned to point up, hollowed to a two-pixel outline, with an exclamation mark inside — drawn in `kWarningIconArt` and uploaded as cells 4–7 of the glyph extras sheet. It inks through the font's object palette, as text does.

`REMOVED_BY_HOST` is the notice a player the room's host removed sees, its sibling: the same icon in the same place and YOU HAVE BEEN, REMOVED BY and THE HOST beside it, from the same column, a line step apart from y 50, half a line above the icon's top, where `WarningNotice` starts three lines (`warningNoticeFirstY`; the words are `kRemovedNoticeLines`, `layout.h`). `render::RemovedNotice(atlas, ramp)` returns its backdrop (`removed-notice-backdrop`) and its sprite layer (`removed-notice`, z `kLinkNoticeZ`), drawn whenever `removedNoticeShown(gameState)` holds. Its presses are this notice's — `installLinkNotice` puts `linkNotice` in both slots — it is in the two-player picture, and a handshake byte changes nothing on it.

## Gotchas

- **The opponent's field is their map, not their board.** The receiver sees the wipe, the flash and the curtain. Anything that needs the opponent's true board cannot read it here.
- **The two copies must speak one wire version.** A copy whose `kLinkWireVersion` differs is refused as a `different version`; the message list is part of that version.
- **A dial holds its tick.** `dial` waits inside the tick for at most `kDialTimeout`, so a dial that finds nobody holds one frame for up to a second. A search spaces its dials with `dialBackoffTicks`; a direct dial is made once per press.
- **An entered field takes the keyboard's lettered keys as text.** While a field is entered, X, Z and Backspace type rather than act as A, B and Select; Tab moves to the next row, Escape leaves the field, and Enter dials or starts hosting. Leaving the field turns text input off on the next tick, and a key returns to its actions once it is released. The cursor standing on a field's row declares nothing.
- **An open host is on the search screen only between dials.** It is dialed as soon as it is heard, and the confirm screen is where its rules are read. A host that wants a password stays on the screen, its rules with it, until the player presses.
- **A joiner with no username is `a player` and nothing more.** Two-player Start asks for a username before it opens the connection menu, so a copy dials without one only when nothing binds the title screen's query. The engine answers no address for a peer accepted on a listening port, so two such joiners are told apart only by their cards' scores. `pairAsHost` fills `joinerName` from `Peer::address()`, and an address there is drawn after the words.
- **A profile is the player's word.** It arrives from the other copy as sent, before either player has accepted. `linkedProfileOf` makes sure it can be drawn, not that it is true.
- **`accepted()` is not an agreement to play.** The host has accepted a joiner that is still reading the rules. `ConnectState::joinerConfirmed` is what the handshake waits for.
- **The password is not secret.** It crosses the network as typed, and the waiting screen shows it.
- **Windows asks the first time.** The first listen and the first search on a Windows machine raise the system's firewall prompt.
- **The one-player config screen turns the cable off until the two-player flag is set again.** Moving the title screen's cursor to two players sets it, and `linkBeat` turns the interrupt back on at the end of that frame. In between, a copy answers the other copy's clocks and reads nothing they carry.
- **Thirty lines and level 1 are the game's own.** A two-player round ignores the levels chosen for one player.
- **`LinkState::outgoing` holds four bytes.** No tick queues more; one that did would be a protocol error, and the vector asserts.
- **`roundStartBlock` reads the board when the transport sends.** The master sets `sendBoard` one tick and moves its own block the next, so the block that goes out is the one the fill laid.
- **An attack lags a frame behind an attack.** A frame that reads the other side's attack sends none of its own; this side's waits in `garbageRowsToSend` for the next exchange.
- **The rows an attack pushes off the top are dropped.** The game writes them into the memory before its board (from `$C7E2` for a two-row attack), which nothing reads; the port's board has no rows there.
- **A opens the settings screen from a two-player pause.** The round is held by the pause, not by the screen: the copy that paused letting go closes whatever the other has open, and both play on.
- **A draw is caught in two places.** `readRoundStatus` marks it when this side has already ended and then reads the other side's matching end code; `twoPlayerRoundEnd` checks the byte that last arrived once more before the barrier. Either one sets `winDoesNotCount`, and the rematch clears it.

- **A stacked title is in two places.** The map holds `vs.` and the frame the two names, so a frame that leaves them out shows `vs.` alone on the row.
- **A result screen with a username has a blank plate in the map.** The name is on the display and in no cell, so anything that reads the map finds five blanks there.
- **A card's record counts the matches since it crossed.** A profile crosses once, as the two pair; the end-of-match screen counts each match after it into `opponentProfile` on this copy alone. The other player's own copy holds their true figures.

## Where to change things

| To change | Edit |
|---|---|
| A code on the wire | `include/kirpich/serial_code.h` — both copies must agree |
| How long a handshake waits for an answer | `kHandshakeWaitTicks` in `src/systems/serial_link.h` |
| Which copy wins a simultaneous Start | the yield at the top of `onClockArrived` in `src/systems/serial_link.cpp` |
| How long each number of the countdown stands | `kGetReadyCountTicks` in `src/render/screens/get_ready/get_ready.h` |
| The countdown's words, their places in a field, and the two fields it is drawn in | `src/render/screens/get_ready/layout.h`; what it draws, `FieldCountdown` in `screen.cpp` beside it; where it is added, the round's sprites in `src/main.cpp` |
| What a click does on the music or height screen | `selectTwoPlayerMusic`, `clickedHeight` and `walkHeightCursor` in `src/systems/two_player_setup.cpp`; where a choice is found, the cursor tables in `src/data/misc.h` through `cursorChoiceAt` and `musicTypeAt` ([menu-screens.md](menu-screens.md#the-mouse)) |
| Which rows the starting garbage comes from, or where it lands | `kBlockTopRow` and `placeRoundStartGarbage` in `src/systems/two_player_setup.cpp` |
| The attack row's hole | `attackRowHoleColumn` in the same file |
| A two-player round's lines, level, or panel cells | the constants at the top of the same file |
| The gauge's objects | `kGaugeFirstObject` and the constants beside it in `src/systems/two_player_round.h` |
| The stack height that plays the danger music | `kDangerHeight` in the same file |
| How many wins take the match | the host's `GameRules::wins` on the Game Rules page Host Game opens, and `kRoomDefaultWins` for a room (`connect_state.h`); its range and default in `src/state/game_rules.h`, and the tally that wins at each in `winningTally` in `src/systems/two_player_round.h` |
| How a tally past four wins is drawn | `ResultTallies` and `kTallyInset` in `src/render/two_player_names.{h,cpp}`; how many face stamps a row holds, `resultStamps` in `src/systems/two_player_names.cpp` |
| What names a side, its default name, or where a name or the WINS line goes | `src/systems/two_player_names.{h,cpp}` |
| How far a stacked title's names stand from its row, where an icon stands, the winner's among them, or how a username is drawn on a result screen | `src/render/two_player_names.{h,cpp}` |
| The stamps' places | `kResultStampsCol` and the constants beside it in `src/systems/two_player_names.h` |
| The stamps' tiles | the constants at the top of `src/systems/two_player_victory.cpp` |
| The animations' beats, bounces and sinks | the same constants |
| What the link carries, or how a message crosses | `linkMessages()` and the frame structs in `src/systems/link_transport.h` |
| What a profile carries, or when it crosses | `LinkedProfile` in `src/state/player_profile.h`; `ProfileFrame`, `profileFrame`, `linkedProfileOf` and the row in `linkMessages()`; `sendHello` and `pairAsHost` in `src/systems/link_transport.cpp`, which send it — raise `kLinkWireVersion` with it |
| What a field carries, or when it crosses | `FieldFrame` in `src/state/link_state.h`, its row in `linkMessages()`, and `src/systems/opponent_field.cpp` — raise `kLinkWireVersion` with it |
| The opponent's field's place, its frame, or its piece's offset | `kOpponentFieldX`, `kFieldFrameLeftCol` and `kOpponentPieceOffsetX` in `src/render/opponent_field.h` |
| What a pause shows | its words and their places in `src/systems/gameplay.{h,cpp}`, shared with the one-player pause; what it covers and when it shows, `src/render/two_player_pause.{h,cpp}` |
| The palette the opponent's field draws through | the `OpponentField` and `OpponentPiece` calls in `src/main.cpp` |
| When the picture widens, its width, and which screens are centered | [rendering.md](rendering.md#where-to-change-things) |
| Whether two copies pair, and what a HELLO carries | `kLinkWireVersion`, `pairingRefusal` and `HelloFrame` in `src/systems/link_transport.h` / `.cpp` — raise the version whenever a message's fields change |
| How long a dial waits | `kDialTimeout` in `src/systems/link_transport.h` |
| How long a refused joiner has to read why | `kRefusedDrains` in the same file |
| When a host is too busy to take a joiner | `LinkTransport::hostBusy` in `src/systems/link_transport.cpp` |
| What the approval and confirm screens' presses do, and what a search passes over | `hostApproval`, `joinConfirm` and `passOverFound` in `src/render/screens/connect/connect.cpp` |
| The notices' lines | `hostApprovalPicture`, `joinWaitingPicture` and `joinConfirmPicture` in `src/render/screens/connect/screen.cpp`; their words and places in `layout.h` beside it |
| The card's place and its border, and how long an address on a notice is | `kCardX` and the constants after it, and `kNoticeAddressLimit`, in the same `layout.h`; what is on the card, `src/render/components/player_card.{h,cpp}` |
| Which waits have dots, and how fast they turn | `statusWaits` and `kWaitDotTicks` in `src/render/screens/connect/layout.h` |
| The port a search listens on, how often a host announces, the announce's bytes | `kDiscoveryPort`, `kAnnounceEveryTicks`, `writeAnnounce` / `readAnnounce` in `src/systems/link_discovery.h` / `.cpp` |
| How far apart a search's dials are | `dialBackoffTicks` in `src/render/screens/connect/connect.cpp` |
| The rules a host can set | a field in `GameRules` (`src/state/game_rules.h`); a row in `GameRulesRow`, whether it stands on the page a game or a room opens in `gameRulesRowShown` (`connect.h`), and its presses in `gameRules` (`src/render/screens/connect/connect.cpp`); the row (`gameRulesPicture`), the search screen's line and the confirm screen's (`gameRulesLine`) in `src/render/screens/connect/screen.cpp`, their words and places (`gameRulesRowY`) in `layout.h`; a bit or a byte in `writeAnnounce` and `readAnnounce`; a field in `WelcomeFrame` and `RulesFrame`, with their rows in `linkMessages()` and the places that fill and read them (`approve`, `pairAsJoiner`, `send`, `onRulesArrived`); `kLinkWireVersion`, raised; and the set its rounds are filed under ([statistics.md](statistics.md#adding-a-rule)) |
| The connect screens' rows and what each press and click does | `src/render/screens/connect/connect.cpp` |
| Which of the menu's rows are dimmed and stepped over | `connectMenuRowSelectable` in `src/render/screens/connect/connect.h` |
| Every word and position on the connect screens, the status words included | `src/render/screens/connect/layout.h` |
| The characters the address and the password take | `kTextFieldWheel` in `src/systems/text_field.h` |
| What a press does in a number, the port's and the wins' | `numberEntryFrame` in `src/systems/number_entry.cpp`; their ranges and places, `openHostSetup` in `src/render/screens/connect/connect.cpp` and the constants in `connect_state.h` |
| What a press does in a field | `textFieldFrame` in `src/systems/text_field.cpp`, which every field in the game shares |
| Where a field stands, its places a line, and what an empty place shows | `fieldAt` and the constants above it in `src/render/screens/connect/layout.h`; where the numbers stand, `portEntry`, `winsEntry`, `kPortRowY`, `kPortFieldX` and `kWinsRowY` in the same file |
| How many places the address, the password, the port and the wins take | `kAddressLimit`, `kPasswordLimit`, `kPortLimit`, `kWinsPlaces` in `src/render/screens/connect/connect_state.h` |
| The keyboard key that moves between a field screen's rows | `kNextFieldKey` in `src/state/controls.h` |
| Where the link meets the frame | the calls around `dispatcher.tick` in `src/main.cpp` |
| What happens when the other copy leaves | `peerLeft` in `src/systems/link_notice.cpp` |
| What the end-of-match screen shows, and its presses | `RoomScreen` in `src/render/screens/room/screen.cpp` and `roomResult` in `room_screens.cpp` beside it; its words and places in `layout.h` there |
| Anything about a room | [rooms.md](rooms.md#where-to-change-things) |
| What quitting to the title screen closes | `leaveRound` in `src/main.cpp`'s settings wiring |
| What the reset chord does to the link | the reset closure in `src/main.cpp`, which calls `LinkTransport::hangUp` |
| Who may pause and unpause | the two-player branch of `handleStartSelect` in `src/systems/gameplay.cpp` |
| Which copy keeps the pause when both press Start at once, and what the end of a pause does to an open settings screen or Room menu | `twoPlayerPauseBeat` in `src/systems/two_player_round.cpp` |
| What a pause shows, and the room hint on a room host's | `PausedField` in `src/render/two_player_pause.cpp`; the hints' words and places, `stampSettingsHint` and `stampRoomHint` in `src/systems/gameplay.cpp` |
| The notices' words | `kDroppedNoticeLines`, `kRoomClosedNoticeLines` and `kRemovedNoticeLines` in `src/render/screens/link_notice/layout.h` |
| Where the icon and the words stand | `WarningNotice` and its constants in `src/render/components/warning_notice.h`, which the icon editor's import notice shares |
| What a removed player's copy does | `removedByHost` in `src/systems/link_notice.cpp` |
| The warning icon's picture | `kWarningIconArt` in `src/render/glyph_extras.h` |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^SerialLink\.|^TwoPlayer|^GetReady\.|^LinkTransport\.|^LinkNotice\.|^StatsTwoPlayer\.|^ConnectScreens\.|^PlayerCard\.|^GameRules\.|^GhostPiece\.|^TextField\.|^LinkDiscovery\.|^OpponentField\.|^Picture\.|^Room\.|^RoomScreens\.|^Spectating\.'
```
