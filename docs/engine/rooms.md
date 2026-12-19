# Rooms

A room is one copy of the game hosting several players who take turns. The players wait in a queue; the first two play a match; the winner stays first and the loser goes to the back; the next match is the winner against the next player waiting. Every match crosses through the host's copy: when the host plays, the protocol runs between the host and its opponent as in a Host Game, and when two joiners play, the host passes their messages from one to the other.

A room runs over the same link, the same pairing and the same link-cable protocol as a Host Game ([two-player.md](two-player.md)). This page covers what a room adds: the queue the host holds, the messages that keep every member's copy of it, the relay, the three screens — the lobby, the end-of-match screen and Room Updates — and how a player leaves.

A room has one mode, **Endless**: the queue never ends. It has no wins rule; its rules carry `GameRules::wins` at `kRoomDefaultWins` (1), so each of its matches ends at the first round won.

## Where it lives

| File | Holds |
|---|---|
| `src/systems/room/room.h` / `.cpp` | `Room`, the queue a host holds: `Seat`, `MatchStart`, `admit`, `startMatch`, `matchEnded`, `depart`, `takeDepartures`, `afterSeatLeft`, `roomStateOf`, and the limits `kRoomPlayersLow`, `kRoomPlayersHigh`, `kRoomPlayersDefault`, `kHostSeat`. |
| `src/state/room_state.h` | `RoomState`, the room as this copy's screens read it (`GameContext::room`); `RoomKind`, `kNoRoomKind`, `MatchEnd`, `RoomMatchStart`. |
| `src/systems/link_transport.h` / `.cpp` | The room's eight messages and the transport's room side: `serveRoom`, `holdOpen`, `startRoomMatch`, `reportResult`, the relay. |
| `src/render/screens/room/` | The three screens: their own state (`room_screen_state.h`, `RoomScreenState`, `GameContext::roomScreen`), their logic and wiring (`room_screens.h`, `RoomWiring`, `enterRoomResult`, `installRoomScreens`), their pictures (`screen.h`, `RoomScreen`, `roomScreenShown`), the roster (`roster.h`, `Roster`, `rosterScrollLimit`), and `layout.h`, which holds every word and position. |
| `src/render/screens/connect/room_lines.h` / `.cpp` | The room's lines as the search screen, the confirm screen and the lobby write them: `roomCountLine`, `roomKindWord`, `roomRulesLine`. |
| `src/systems/link_notice.h` / `.cpp` | `opponentLeftRoom`, and `peerLeft` taking a seated copy to the notice when its host goes. |
| `src/systems/profile_figures.h` / `.cpp` | `countMatch` and `MatchOutcome`, which keep the records the room's cards show. |
| `src/main.cpp` | The `Room` the host holds, `ConnectWiring::hostRoom`, the `RoomWiring`, `holdOpen` before every drain, each seat's icon uploaded (`roomIcons`), and the render branch for the three screens. |
| `tests/test_room.cpp`, `tests/test_room_screens.cpp`, and the room cases in `tests/test_link_transport.cpp`, `tests/test_connect_screens.cpp`, `tests/test_link_discovery.cpp`, `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp`, `tests/test_link_notice.cpp`, `tests/test_serial_link.cpp`, `tests/test_picture.cpp` | The tests. |

## Hosting a room

**Room** under `host` on the connection menu opens Host Room's page (`HOST_ROOM_SETUP`): `mode`, `password`, `port`, `max players` — a number from 2 to 16, opening at 4 — and `set game rules`. The Game Rules page it opens holds `ghost` and the room's `mode`, which reads `endless`, and `start hosting` calls `ConnectWiring::hostRoom`:

```cpp
std::function<std::optional<HostStarted>(std::string_view password, std::uint16_t port,
                                         int maxPlayers)> hostRoom;
```

The program's wiring listens as a Host Game does, builds the `Room` with the host's own profile in the first seat, and hands it to the transport:

```cpp
.hostRoom = [&transport, &room, &profile, &game, &settings](
                std::string_view, std::uint16_t asked,
                int maxPlayers) -> std::optional<HostStarted> {
    const std::optional<std::uint16_t> port = transport.host(asked);
    if (!port) {
        return std::nullopt;
    }
    room = Room{linkedProfile(profile, profileFigures(game.stats, game.achievements),
                              !settings.hideSinglePlayerStats),
                maxPlayers};
    transport.serveRoom(room);
    return HostStarted{.port = *port};
},
```

Once the port is taken the page's rules become the game's (`GameFlowState::twoPlayerRules`), `RoomState` is reset with `inRoom` and `hosting` set, and the host goes to the lobby. The connect screens, the announce and the confirm screen's room line are [two-player.md](two-player.md#connecting)'s.

## The room

```cpp
class Room {
public:
    explicit Room(LinkedProfile host = {}, int maxPlayers = kRoomPlayersDefault,
                  RoomKind kind = RoomKind::ENDLESS) noexcept;
    std::optional<int> admit(int peer, const LinkedProfile& profile);
    [[nodiscard]] bool full() const noexcept;
    [[nodiscard]] std::optional<int> seatOf(int peer) const noexcept;
    [[nodiscard]] bool canStart() const noexcept;
    [[nodiscard]] std::optional<int> nextChallenger() const noexcept;
    std::optional<MatchStart> startMatch();
    std::optional<MatchEnd> matchEnded(int winnerSeat);
    std::optional<Departure> depart(int peer);
    [[nodiscard]] std::vector<LinkedProfile> takeDepartures();
    // seats(), match(), lastMatch(), standing(), maxPlayers(), kind()
};
```

`Room` is plain logic, with no link, no `GameContext` and no drawing type. The host's transport feeds it, and `roomStateOf(room)` is the room as the host's own screens read it.

**The seats** stand in queue order. A seat is `Seat { int peer; LinkedProfile profile; }`: the link's peer the player is on, and `kHostSeat` (-1) for the host's own, which the constructor puts first. `maxPlayers` is held to `kRoomPlayersLow`–`kRoomPlayersHigh` (2–16) and counts the host. `admit` seats a player at the back and answers the seat, or nothing for a full room or a peer that already has one.

**A match** is always the first two seats, the first the master. `canStart` is two seats and no match being played; `startMatch` starts one when it can and answers `MatchStart{.masterSeat = 0, .slaveSeat = 1}`. `nextChallenger` is the first seat waiting behind the match.

**The end of a match.** `matchEnded(winnerSeat)` takes one of the match's two seats. The winner stands first, the loser goes to the back, and the end is answered in seats of the queue as it now stands:

```cpp
struct MatchEnd {
    int                winner = 0;     // the winner, first
    int                loser  = -1;    // the last seat, or -1 when the loser left the room
    std::optional<int> next{};         // the player the winner meets next, if anyone is waiting
};
```

It also counts the match in the two seats' figures — the winner's as won, the loser's as lost — as each player's own copy counts it, so the roster and the cards show every record as it stands. Score, play time and the rest are the figures each player brought when they were seated.

**A seat's index changes.** It moves up when a seat ahead of it leaves, and to the back when its player loses. Every message that names a seat names it by its index in the queue the host sent last, and every member reads it against the queue it holds. `afterSeatLeft(end, erased, seatCount)` is how the last match's seats read once a seat has left: an index past it moves up one, the departed player's reads -1, and the next challenger is the seat behind the first when there is one. The host's `Room` and every member's copy apply it alike.

## Admission

A HELLO to a room's host passes `pairingRefusal` with `busy` false — a room's host is never busy — and `full` from the room: the seats, the joiners held and the ones welcomed and not yet seated, against `maxPlayers`. A room that is full refuses `kRefusedFull`, which the joiner reads as `room is full`, before the password is checked.

| Step | What happens |
|---|---|
| The HELLO passes | The joiner is held, at the back of a line, and sent the host's PROFILE. |
| The host's screen can ask | The first joiner in line whose PROFILE has arrived is shown to the host's player: `ConnectState::joinerKnocking`, `LinkState::opponentProfile`, `joinerName`. The approval screen comes up over the room's screen and returns to it. |
| The host's player accepts | WELCOME, carrying the rules, the room's mode, how many are seated and the most it holds. The joiner's confirm screen shows `endless 3 of 8`. |
| The host's player denies | REFUSED, `kRefusedDeclined`, and the next joiner in line is shown. |
| The joiner's player accepts | CONFIRM. The joiner is seated at the back (`Room::admit`) and sent the room (ROOM and a SEAT for every seat), and every other member is sent its SEAT. A room that has filled since refuses it `kRefusedFull`. |

**The alert waits for a match to end.** The host's screen can ask only while it is on the lobby, the end-of-match screen or Room Updates, or the approval raised over one of them. The program says so before every drain:

```cpp
transport.holdOpen(game.room.hosting &&
                   (state == GameState::ROOM_LOBBY || state == GameState::ROOM_RESULT ||
                    state == GameState::ROOM_UPDATES || state == GameState::HOST_APPROVAL));
transport.drain(game);
```

During a match a joiner that has passed waits in line with no answer.

A joiner's confirm screen waits for the ROOM that seats it, and goes to the lobby when it arrives (`RoomState::inRoom`).

## The messages

| Message | Struct | Fields | On the wire |
|---|---|---|---|
| `LinkMessage::SEAT` | `SeatFrame` | `seat`, then the player's profile field by field as a PROFILE carries it | 152 bytes |
| `LinkMessage::SEAT_LEFT` | `SeatLeftFrame` | `seat`, whose player has left; every seat behind it moves up one | 4 bytes |
| `LinkMessage::ROOM` | `RoomFrame` | `ownSeat`, `maxPlayers`, `kind`, and `standing` — `kNoSeat` (`$FF`) before the first match ends | 7 bytes |
| `LinkMessage::MATCH_START` | `MatchStartFrame` | `opponentSeat`, `kNoSeat` for a member not playing it; `clocks`, whether this member is the master | 5 bytes |
| `LinkMessage::MATCH_END` | `MatchEndFrame` | `winner`, `loser` and `next`, `kNoSeat` for none | 6 bytes |
| `LinkMessage::DEPARTED` | `DepartedFrame` | `name`, eight characters, all spaces for a player with no username | 11 bytes |
| `LinkMessage::OPPONENT_LEFT` | `OpponentLeftFrame` | `reason`, `kLeftTheRoom` | 4 bytes |
| `LinkMessage::RESULT` | `ResultFrame` | `won`, a player's report of how its match ended | 4 bytes |

The host sends the first seven; a player sends RESULT. A member's roster is the queue as the host last sent it:

| When | The host sends |
|---|---|
| A joiner is seated | it: ROOM, then a SEAT for every seat. Every other member: the new SEAT. |
| A member leaves between matches | every member: SEAT_LEFT, at once. Its name waits for the next match's end. |
| A match starts | every member: MATCH_START — each player its opponent's seat and whether it clocks, everyone else `kNoSeat`. |
| A match ends | every member: ROOM and every SEAT again (the queue has moved), a DEPARTED for each player who has left since the last end, then MATCH_END. |
| A player leaves mid-match | every member: SEAT_LEFT; the other player: OPPONENT_LEFT; then every member the queue, the DEPARTED and MATCH_END as at a match's end. |

A joiner applies them in `drain` in the order they were sent, among the rest of what its host sends:

| Arrival | Into `RoomState` |
|---|---|
| ROOM | `inRoom` set; `ownSeat`, `maxPlayers`, `kind`, `standing`; the roster emptied, the SEATs behind it fill it |
| SEAT | the roster's seat; the seat queued for its icon when the player has one (`iconsPending`) |
| SEAT_LEFT | the seat erased; `ownSeat`, `standing` and `lastMatch` read as `afterSeatLeft` reads them; every seat that moved up and has an icon queued again |
| MATCH_START | `matchStart`; `departures` and `lastMatch` cleared |
| MATCH_END | `lastMatch` |
| DEPARTED | a profile with the name among `departures` |
| OPPONENT_LEFT | `opponentLeftRoom` ([Leaving](#leaving)) |

The host's own copy fills `RoomState` from its `Room` after every change (`roomStateOf`), and takes `departures`, `matchStart` and `iconsPending` as events.

## The transport

```cpp
void serveRoom(Room& room);                       // after host(); reopen() ends it
void holdOpen(bool open) noexcept;                // whether the host's screen can ask
bool startRoomMatch(GameContext& game);           // the room's next match
void reportResult(GameContext& game, bool won);   // this copy's match has ended
```

`serveRoom` makes the transport the room's host. The caller holds the `Room` for as long as the transport serves it. From then `drain` runs the room in place of a Host Game's pairing: HELLOs held or refused, PROFILEs kept, a CONFIRM seated, a member whose LEFT arrives or whose connection falls departed, a RESULT read, the relay run, the front joiner shown, and the host's `RoomState` brought up to date.

`startRoomMatch` starts the room's next match, when one can start, and sends MATCH_START. When the host plays it, its opponent becomes the transport's accepted peer, and the host's own protocol talks to it as it would to a Host Game's joiner; `RoomState::matchStart` tells the host's screen. When two joiners play, the host relays. Either way, anything the two players sent of the round's messages before the match began is dropped, so a late reply to an earlier clock never reaches the new match.

`reportResult` is how a copy tells the room its match is over. A joiner sends RESULT to its host; the host, playing, ends its room's match directly. **The first report of a match ends it**, and the other player's report is used up when it arrives. A report still owed when the next match starts is late, and is dropped when it arrives, so it never ends that match.

### The relay

While two joiners play, each drain reads from each player every CLOCK, SHIFT, BOARD, PIECE_LIST, RULES, PAUSE and FIELD it sent, and sends them to the other player in the order they were sent, by each arrival's `sequence`, unchanged. The host's own protocol reads none of them. A CONFIRM is the pairing's and a LEFT is a departure, so neither is passed on.

The master clocks the handshake from its room screen; the CLOCK reaches the slave through the relay, whose room screen answers it, and the SHIFT that comes back elects the master. Both copies then go to the music screen and play the match as any other.

## The screens

```cpp
struct RoomWiring {
    std::function<bool()> startMatch;             // the room's host: start the next match
    std::function<void(bool won)> report;         // this copy's match has ended
};
void installRoomScreens(GameStateDispatcher& dispatcher, RoomWiring room, ConnectWiring connect);
```

The screens reach the room only through `RoomWiring`, and the network through `ConnectWiring`, so a test drives them with stand-ins. An unset member reads as nothing having happened. The program wires them over the transport:

```cpp
const RoomWiring roomWiring{
    .startMatch = [&transport, &game] { return transport.startRoomMatch(game); },
    .report     = [&transport, &game](bool won) { transport.reportResult(game, won); },
};
```

| State | Screen | What it shows |
|---|---|---|
| `ROOM_LOBBY` | the lobby | `hosting room` on the host's, `room` on a joiner's; the mode and count, `endless  3 of 8`, at 32; the rules a match is played by, `ghost on` or `ghost off`, at 40; the roster from 56; the presses at 132 |
| `ROOM_RESULT` | the end-of-match screen | what the match came to for this copy ([The end-of-match screen](#the-end-of-match-screen)) |
| `ROOM_UPDATES` | Room Updates | `room updates`, and `<name> has left the room` for each player who has left since the last match ended |

Every frame of each, the screen blinks the shared cursor, keeps the back arrow, offers the SLAVE code while this copy is in a room — so the next match's master finds its answer staged, as a connect screen's does — takes up a match the host has started, and raises the host's approval when a joiner is asking. The lobby is drawn in the Game Boy's picture; the end-of-match screen and Room Updates are centered in the two-player picture, which follows the result screens.

### The lobby

**The roster** is a row a seat, `kRosterRows` (4) at a time from `kRosterFirstY` (56), `kRosterPitch` (16) apart:

```cpp
[[nodiscard]] Sprites Roster(const std::vector<LinkedProfile>& roster, std::optional<int> standing,
                             int scroll, std::span<const IconSheet> sheets, const TileAtlas& atlas,
                             std::uint8_t ramp);
[[nodiscard]] int rosterScrollLimit(int seats) noexcept;
```

A row is the seat's picture at x 8 (`PlayerPicture`, [player-profile.md](player-profile.md#the-player-card)) — the player's own icon, the face of the role the seat plays next, or a question mark for a player with no username — the name at x 28, `player` for none, and the won-lost record ending at x 152. The first seat plays its next match as the master and has Mario's face; every other seat has Luigi's. The standing winner's row carries an arrow at x 0, four below its line; there is none before the first match. An arrow at (76, 120) points down while seats lie below the rows shown, and one at (76, 48) points up while seats lie above. `sheets` holds each seat's uploaded icon (`roomIcons` in the program).

| Press | Host | Joiner |
|---|---|---|
| Up, Down | scroll a row, with TINK, stopping at either end | the same |
| Start | begin the next match, when two are seated and none is being played | nothing |
| B, the back arrow, the right button | asks `close` / `the room` | asks `leave` / `the room` |
| A click on a scroll arrow | scrolls | scrolls |
| A click on the presses' line | the left half is Start, the right half B | either half is B |

The presses read `start begin  b close` on the host's lobby, `b close` alone while a match is being played — when either half asks to close — and `b leave` on a joiner's. Every way out asks first, through the shared yes/no question (`YesNoQuestion`, `systems/yes_no_question.h`) under the lobby's heading, opening on "no". On "yes" the host stops hosting — every member's connection falls, and each goes to the dropped-link notice — and returns to the Game Rules page on `start hosting`; a joiner hangs up and returns to the screen it dialed from. Either way the room is forgotten. A match that this copy plays, started while the question is up, takes it off the lobby, and the question with it; a copy that does not play the match keeps the question.

The host's lobby announces the room on the local network every `kAnnounceEveryTicks` (30) frames, with its mode, count and maximum in the announce's last three bytes ([two-player.md](two-player.md#the-announce)).

### The end-of-match screen

A player reaches it from its match's last result screen. `twoPlayerRematch` calls `enterRoomResult(game, won, /*report=*/true)` once the match is won ([two-player.md](two-player.md#the-end-of-match-screen)); in a room it owes the host its report, which it sends on the first frame of the end-of-match screen or of Room Updates, whichever comes up first. That same frame returns the protocol to boot (`returnProtocolToBoot`), keeping the two-player flag, so the next match's handshake finds it waiting — not before, because the master's last barrier code goes out on the frame the screen is entered. A seated player who watched the match on the lobby is brought here by MATCH_END, once a match.

| This copy | The screen |
|---|---|
| won | `you won!` at 32; once the host has named the next challenger, `the next challenger` at 72 and their card in its border at (4, 92) |
| lost | `you lost!` at 32, and `you will return to the back of the queue` from 64, wrapped to 20 |
| watched | `<winner> has defeated <loser>!` from 32, wrapped to 20 — `<winner> has won!` when the loser has left the room — and, once named, `next challenger` at 72 over the card |

The card's face is Luigi's, the role the challenger takes. The host's screen shows `start next match` at 132 while a match can start, and its Start, or a click on that line, starts it. B, the back arrow and the right button go to the lobby, where the host can close the room and a joiner leave it. A joiner's screen holds until the host starts the next match.

### Room Updates

While anyone has left since the last match ended, Room Updates comes up by itself as a match ends, ahead of the end-of-match screen — for a player, a watcher and the host alike — once a match. Each departure is a passage from y 32, wrapped to 20 characters, a blank line between two, as many as fit above the presses. A, B, Start, a click, the right button or the back arrow moves on to the end-of-match screen. Nothing on it starts a match.

### The next match

The host's Start, from the lobby or the end-of-match screen, calls `startMatch`. Each member's screen takes up the MATCH_START (`RoomState::matchStart`):

- a copy not playing goes to the lobby to wait;
- a player names its opponent from the roster (the host's transport names the host's own) and clears its role; the master clocks the handshake and the slave waits for the clock;
- once the answer elects the role the host gave, the copy goes to the music screen. An answer that elects nothing has the master clock again.

## Leaving

| Who leaves, and how | What happens |
|---|---|
| A member, between matches — B on the lobby, the quit to the title screen, the reset chord, closing the game | Its connection falls or its LEFT arrives; the host departs it from the room and sends SEAT_LEFT at once. Its name is told with the next match's end. |
| A player, mid-match | The host departs it, and the match ends with the other player the winner. That player is sent OPPONENT_LEFT — or, when it is the host, `opponentLeftRoom` runs on the host's own copy — and every member the queue, the departure and the end. |
| The host — B on the lobby, its quit, its reset, closing the game | Every member's connection falls. `peerLeft` takes a copy seated in a room to the dropped-link notice from any screen, whether or not a role was elected, and forgets the room ([two-player.md](two-player.md#a-dropped-link)). |

```cpp
void opponentLeftRoom(GameContext& game, const LinkNoticeWiring& wiring = {});
```

`opponentLeftRoom` ends the round and the match as abandoned, closes a settings screen open over the round, returns the protocol to boot with the two-player flag kept, clears the pause and stops the music. Then the copy goes to the end-of-match screen as the winner, with nothing to report: the host ended the match when the other player left. The match is recorded as abandoned on this copy, and counted as abandoned — a match, neither won nor lost — in its seat's figures.

## Recording

Each copy records a room's match as it records any match: `recordMatchEnd` at the rematch barrier, or `recordMatchAbandoned` when the opponent leaves ([two-player.md](two-player.md#recording)). Its rounds are filed under the round's heart rule and the room's ghost piece, as any two-player round is. Nothing about the room itself is saved.

## Gotchas

- **A seat is an index, and indices move.** Read any seat a message names against the roster this copy holds; never keep a seat number across a match's end or a departure.
- **The roster's records are the host's count.** A player's card in a room shows the figures they brought, with every match played in the room since counted in. Their own copy holds their true figures.
- **The host plays one seat and serves all of them.** While two joiners play, the host's own copy stays on its lobby with `b close`, and its protocol reads nothing; the match is on the two joiners' copies.
- **A joiner that confirms into a full room is refused then.** The count at the WELCOME is the one its confirm screen shows; seats taken while it decides can fill the room first.
- **The two reports of a match are both expected.** The first ends the match; the second is used up quietly. A test or a tool that reports once for a match leaves one owed, which the next match marks late and drops.
- **A room shows no wins.** Its rules carry `GameRules::wins` at 1 so each match ends at its first round won, and no screen of a room shows it.

## Where to change things

| To change | Edit |
|---|---|
| How many players a room holds, and where Max Players opens | `kRoomPlayersLow`, `kRoomPlayersHigh`, `kRoomPlayersDefault` in `src/systems/room/room.h` |
| Who plays the next match, and where the loser goes | `Room::startMatch`, `Room::matchEnded` and `Room::nextChallenger` in `src/systems/room/room.cpp` |
| How a player leaving moves the queue | `Room::depart` and `afterSeatLeft` in the same file, and `LinkTransport::applySeatLeft` in `src/systems/link_transport.cpp` |
| What a room's card counts | `countMatch` in `src/systems/profile_figures.cpp`, called by `Room::matchEnded` and `Room::depart` |
| When a room is full, and when the host is asked about a joiner | `LinkTransport::roomFull` and `showFrontJoiner` in `src/systems/link_transport.cpp`; the screens `holdOpen` lists, in `src/main.cpp` |
| What the room's messages carry, or when they cross | the frame structs and their rows in `linkMessages()` in `src/systems/link_transport.h` / `.cpp`; `seat`, `startRoomMatch`, `finishMatch`, `departRoom`, `sendRoster` and `sendMatchEnd` — raise `kLinkWireVersion` with any field |
| What a relayed match passes on | `relayFrom` and `discardProtocol` in `src/systems/link_transport.cpp` |
| When a match's report counts | `takeReport` in the same file |
| What a room's screens do on each press | `roomLobby`, `roomResult` and `roomUpdates` in `src/render/screens/room/room_screens.cpp` |
| What they show | `RoomScreen` in `src/render/screens/room/screen.cpp`; the roster, `Roster` in `roster.cpp` |
| Every word and place on them | `src/render/screens/room/layout.h` |
| The room's lines on the search, confirm and lobby screens | `src/render/screens/connect/room_lines.{h,cpp}` |
| Host Room's page and the room's Game Rules | [two-player.md](two-player.md#where-to-change-things) |
| What a seated copy does when its host goes | `peerLeft` in `src/systems/link_notice.cpp`; when its opponent goes, `opponentLeftRoom` |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^Room\.|^RoomScreens\.|^LinkTransport\.|^ConnectScreens\.|^LinkDiscovery\.|^TwoPlayerVictory\.|^TwoPlayerMatch\.|^LinkNotice\.'
```

`tests/test_room.cpp` drives `Room` alone. `tests/test_room_screens.cpp` drives the three screens through a stand-in `RoomWiring` and reads their pictures back. The room cases in `tests/test_link_transport.cpp` run a host and two or three joiners over the engine's in-process pairs — a host transport opening one pair per joiner — through admission, matches with the host and between joiners, the relay, and every way of leaving.
