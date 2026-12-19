# Rooms

A room is one copy of the game hosting several players who take turns. The players wait in a queue; the first two play a match; the winner stays first and the loser goes to the back; the next match is the winner against the next player waiting. Every match crosses through the host's copy: when the host plays, the protocol runs between the host and its opponent as in a Host Game, and when two joiners play, the host passes their messages from one to the other.

A room runs over the same link, the same pairing and the same link-cable protocol as a Host Game ([two-player.md](two-player.md)), with the same countdown before every round. This page covers what a room adds: the queue the host holds, its three modes, the messages that keep every member's copy of it, the relay, what the players who are not playing are sent of the match they watch, the five screens — the lobby, the end-of-match screen, Room Updates, the tie-breaker screen and the choice screen — and how a player leaves or is removed.

A room has one of three modes, which the host picks on the Game Rules page:

| Mode | What a match's loser does | How the room ends |
|---|---|---|
| **Series** | goes to the back of the queue | after a set number of games, 2 to 99, won by the player who won the most of them in this room; a tie for the most is settled by tie-breaker matches |
| **Knockout** | is eliminated: stays seated and watches, and is never paired again | when one player is left in play |
| **Endless** | goes to the back of the queue | when the host ends it, its standing winner the winner |

A room that has ended starts no match until the host plays again, which puts every seat back in the order they arrived and clears the scores. A room has no wins rule; its rules carry `GameRules::wins` at `kRoomDefaultWins` (1), so each of its matches ends at the first round won.

## Where it lives

| File | Holds |
|---|---|
| `src/systems/room/room.h` / `.cpp` | `Room`, the queue a host holds and how its mode ends it: `Seat`, `MatchStart`, `admit`, `startMatch`, `matchEnded`, `depart`, `end`, `restart`, `takeDepartures`, `tiedSeats`, `winner`, `afterSeatLeft`, `roomStateOf`, and the limits `kRoomPlayersLow`, `kRoomPlayersHigh`, `kRoomPlayersDefault`, `kGamesLow`, `kGamesHigh`, `kGamesDefault`, `kHostSeat`. |
| `src/state/room_state.h` | `RoomState`, the room as this copy's screens read it (`GameContext::room`); `RoomKind`, `kNoRoomKind`, `kRoomModeOrder`, `roomModeIndex`, `RoomPhase`, `RoomSeatStanding`, `MatchEnd`, `RoomMatchStart`, `WatchedMatch`. |
| `src/state/link_state.h` | `ScreenFrame`, the screen a watcher is sent, with `kScreenCols`, `kScreenRows`, `kScreenCells`, `kScreenObjects` and `kNoCountdown`. |
| `src/systems/spectate.h` / `.cpp` | Watching a match: `screenCrossesThisTick`, `screenFrame`, `onScreenArrived`, `onWatchedFieldArrived`, `setWatching` ([Watching](#watching)). |
| `src/systems/link_transport.h` / `.cpp` | The room's ten messages and the transport's room side: `serveRoom`, `holdOpen`, `startRoomMatch`, `reportResult`, `restartRoom`, `removeFromRoom`, `endRoom`, the relay and the watchers' feed. |
| `src/render/screens/room/` | The five screens: their own state (`room_screen_state.h`, `RoomScreenState`, `GameContext::roomScreen`), their logic and wiring (`room_screens.h`, `RoomWiring`, `enterRoomResult`, `installRoomScreens`), their pictures (`screen.h`, `RoomScreen`, `roomScreenShown`), the roster and the tied players' rows (`roster.h`, `Roster`, `TieBreakRows`, `seriesRecordText`, `rosterScrollLimit`), and `layout.h`, which holds every word and position. |
| `src/render/screens/connect/room_lines.h` / `.cpp` | The room's lines as the search screen, the confirm screen and the lobby write them: `roomCountLine`, `roomKindWord`, `roomRulesLine`. |
| `src/systems/link_notice.h` / `.cpp` | `opponentLeftRoom`, `peerLeft` taking a seated copy to the notice when its host goes, and `removedByHost` taking a removed player's copy to its notice. |
| `src/render/screens/link_notice/` | The removed player's notice, `RemovedNotice` and `removedNoticeShown`, beside the dropped-link notice ([two-player.md](two-player.md#a-dropped-link)). |
| `src/systems/profile_figures.h` / `.cpp` | `countMatch` and `MatchOutcome`, which keep the records the room's cards show. |
| `src/main.cpp` | The `Room` the host holds, `ConnectWiring::hostRoom`, the `RoomWiring`, `holdOpen` before every drain, each seat's icon uploaded (`roomIcons`), and the render branch for the five screens. |
| `tests/test_room.cpp`, `tests/test_room_screens.cpp`, `tests/test_spectating.cpp`, the harness `tests/room_test_support.h`, and the room cases in `tests/test_link_transport.cpp`, `tests/test_connect_screens.cpp`, `tests/test_link_discovery.cpp`, `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp`, `tests/test_link_notice.cpp`, `tests/test_serial_link.cpp`, `tests/test_picture.cpp` | The tests. |

## Hosting a room

**Room** under `host` on the connection menu opens Host Room's page (`HOST_ROOM_SETUP`): `mode`, `password`, `port`, `max players` — a number from 2 to 16, opening at 4 — and `set game rules`. The Game Rules page it opens holds `ghost`; the room's `mode`, which steps `series`, `knockout` and `endless` in that order (`kRoomModeOrder`), opening at `series`; under it, for a Series alone, `games`, a number from 2 to 99 opening at 2; and `start hosting`, which calls `ConnectWiring::hostRoom`:

```cpp
std::function<std::optional<HostStarted>(std::string_view password, std::uint16_t port, int maxPlayers,
                                         RoomKind kind, int games)> hostRoom;
```

The program's wiring listens as a Host Game does, builds the `Room` with the host's own profile in the first seat, and hands it to the transport:

```cpp
.hostRoom = [&transport, &room, &profile, &game, &settings](
                std::string_view, std::uint16_t asked, int maxPlayers, RoomKind kind,
                int games) -> std::optional<HostStarted> {
    const std::optional<std::uint16_t> port = transport.host(asked);
    if (!port) {
        return std::nullopt;
    }
    room = Room{linkedProfile(profile, profileFigures(game.stats, game.achievements),
                              !settings.hideSinglePlayerStats),
                maxPlayers, kind, games};
    transport.serveRoom(room);
    return HostStarted{.port = *port};
},
```

Once the port is taken the page's rules become the game's (`GameFlowState::twoPlayerRules`), `RoomState` is reset with `inRoom`, `hosting`, the mode and the games set, and the host goes to the lobby. The connect screens, the announce and the confirm screen's room line are [two-player.md](two-player.md#connecting)'s.

## The room

```cpp
class Room {
public:
    explicit Room(LinkedProfile host = {}, int maxPlayers = kRoomPlayersDefault,
                  RoomKind kind = RoomKind::ENDLESS, int games = kGamesDefault) noexcept;
    std::optional<int> admit(int peer, const LinkedProfile& profile);
    [[nodiscard]] bool full() const noexcept;
    [[nodiscard]] std::optional<int> seatOf(int peer) const noexcept;
    [[nodiscard]] bool canStart() const noexcept;
    [[nodiscard]] std::optional<int> nextChallenger() const noexcept;
    std::optional<MatchStart> startMatch();
    std::optional<MatchEnd> matchEnded(int winnerSeat);
    std::optional<Departure> depart(int peer);
    bool end();
    void restart();
    [[nodiscard]] std::vector<LinkedProfile> takeDepartures();
    [[nodiscard]] std::vector<int> tiedSeats() const;
    [[nodiscard]] std::optional<int> winner() const noexcept;
    // seats(), match(), lastMatch(), standing(), maxPlayers(), kind(), games(), gamesPlayed(), phase()
};
```

`Room` is plain logic, with no link, no `GameContext` and no drawing type. The host's transport feeds it, and `roomStateOf(room)` is the room as the host's own screens read it.

**The seats** stand in queue order. A seat is `Seat { int peer; LinkedProfile profile; RoomSeatStanding standing; int arrival; }`: the link's peer the player is on, and `kHostSeat` (-1) for the host's own, which the constructor puts first; who holds it; where it stands in the room's mode; and the order it was admitted in, the host 0. `maxPlayers` is held to `kRoomPlayersLow`–`kRoomPlayersHigh` (2–16) and counts the host, and `games` to `kGamesLow`–`kGamesHigh` (2–99). `admit` seats a player at the back and answers the seat, or nothing for a full room or a peer that already has one.

**A match** is always the first two seats, the first the master. `canStart` is no match being played, the room not over, and two players still in play seated; `startMatch` starts one when it can and answers `MatchStart{.masterSeat = 0, .slaveSeat = 1}`. `nextChallenger` is the first seat waiting behind the match that is still in play.

**The end of a match.** `matchEnded(winnerSeat)` takes one of the match's two seats. The winner stands first, the loser goes to the back, and the end is answered in seats of the queue as it now stands:

```cpp
struct MatchEnd {
    int                winner = 0;     // the winner, first
    int                loser  = -1;    // the last seat, or -1 when the loser left the room
    std::optional<int> next{};         // the player the winner meets next, if anyone is waiting;
                                       // none once the room is at its tie-breaker or its end
};
```

It also counts the match in the two seats' figures — the winner's as won, the loser's as lost — as each player's own copy counts it, so the roster and the cards show every record as it stands. Score, play time and the rest are the figures each player brought when they were seated.

**A seat's index changes.** It moves up when a seat ahead of it leaves, to the back when its player loses, and anywhere when the tie-breaker or play again reorders the queue. Every message that names a seat names it by its index in the queue the host sent last, and every member reads it against the queue it holds. `afterSeatLeft(end, erased, seatCount)` is how the last match's seats read once a seat has left: an index past it moves up one, the departed player's reads -1, and the next challenger is the seat behind the first when there is one. The host's `Room` and every member's copy apply it alike.

### The modes

Each seat holds a `RoomSeatStanding`:

```cpp
struct RoomSeatStanding {
    std::uint8_t seriesWins   = 0;      // this room's series, never the lifetime record
    std::uint8_t seriesLosses = 0;
    bool         eliminated   = false;  // out of a Knockout's play
};
```

and the room a phase, where it stands toward its end:

```cpp
enum class RoomPhase : std::uint8_t {
    PLAYING   = 0,  // matches are played as the mode runs them; an Endless room is always here
    TIE_BREAK = 1,  // a Series' games are played with two or more tied for the most wins
    OVER      = 2,  // a Series or a Knockout has ended, or the host ended an Endless room
};
```

After every `matchEnded` and every `depart` the room reads whether its mode has ended it.

**Series.** Every match is a game: the winner's `seriesWins` and the loser's `seriesLosses` go up by one, and so do the games played (`gamesPlayed`). A match a player leaves mid-way is a game played and the other player's series win. When the games played reach `games`, the player alone at the most series wins wins the room: `OVER`, with `winner()` their seat. Two or more tied at the most take the room to `TIE_BREAK`: the tied players move to the front of the queue in queue order, the rest behind them, and the first two play. A tie-breaker match counts in its two players' series wins and losses but is not one of the games. Its loser is out of the tie, and its winner meets the next tied player, until one is left, who wins the room. `tiedSeats()` answers the seats still in the tie.

**The series score is the room's own count.** It starts at zero, is cleared by play again, and is never the players' lifetime won-lost record — which `matchEnded` also counts, for the roster and the cards. A player with the better lifetime record and fewer wins in the series does not win it.

**Knockout.** A match's loser is eliminated: they go to the back, stay seated and on the roster, watch every later match, and are never paired again (`nextChallenger` passes over them). The field is set when the first match starts: a player admitted after that is seated out of play, as an eliminated player is, until the host plays again, so the players still in play always stand ahead of those out of it. Once a match has been played and one player is left in play — the rest eliminated or gone — the room is `OVER` with that player the winner; with nobody left in play it is over with no winner.

**Endless** keeps no score and never ends by itself. The host ends it with `end()`: while a standing winner is seated, no match is being played and the room is not over already, the room is `OVER` with the standing winner its winner, and the last match is kept. `end()` answers whether it ended the room, and changes nothing otherwise — before the first match, during one, or once the standing winner has left.

**Play again.** `restart()` puts every seat back in the order they arrived, clears every standing — no series wins or losses, nobody eliminated — and the games played, and returns the room to `PLAYING` with no winner, no standing winner, no last match and no match. The departures not yet told are kept.

## Admission

A HELLO to a room's host passes `pairingRefusal` with `busy` false — a room's host is never busy — and `full` from the room: the seats, the joiners held and the ones welcomed and not yet seated, against `maxPlayers`. A room that is full refuses `kRefusedFull`, which the joiner reads as `room is full`, before the password is checked.

| Step | What happens |
|---|---|
| The HELLO passes | The joiner is held, at the back of a line, and sent the host's PROFILE. |
| The host's screen can ask | The first joiner in line whose PROFILE has arrived is shown to the host's player: `ConnectState::joinerKnocking`, `LinkState::opponentProfile`, `joinerName`. The approval screen comes up over the room's screen and returns to it. |
| The host's player accepts | WELCOME, carrying the rules, the room's mode, how many are seated and the most it holds. The joiner's confirm screen shows `endless 3 of 8`. |
| The host's player denies | REFUSED, `kRefusedDeclined`, and the next joiner in line is shown. |
| The joiner's player accepts | CONFIRM. The joiner is seated at the back (`Room::admit`) and sent the room (ROOM and a SEAT for every seat), and every other member is sent its SEAT. A room that has filled since refuses it `kRefusedFull`. |

**The alert waits for a match to end.** The host's screen can ask only while it is on one of the room's five screens, or the approval raised over one of them. The program says so before every drain:

```cpp
transport.holdOpen(game.room.hosting &&
                   (state == GameState::ROOM_LOBBY || state == GameState::ROOM_RESULT ||
                    state == GameState::ROOM_UPDATES || state == GameState::ROOM_TIE_BREAK ||
                    state == GameState::ROOM_CHOICE || state == GameState::HOST_APPROVAL));
transport.drain(game);
```

During a match a joiner that has passed waits in line with no answer.

A joiner's confirm screen waits for the ROOM that seats it, and goes to the lobby when it arrives (`RoomState::inRoom`).

## The messages

| Message | Struct | Fields | On the wire |
|---|---|---|---|
| `LinkMessage::SEAT` | `SeatFrame` | `seat`, then the player's profile field by field as a PROFILE carries it, then the seat's `seriesWins`, `seriesLosses` and `eliminated` | 155 bytes |
| `LinkMessage::SEAT_LEFT` | `SeatLeftFrame` | `seat`, whose player has left; every seat behind it moves up one | 4 bytes |
| `LinkMessage::ROOM` | `RoomFrame` | `ownSeat`, `maxPlayers`, `kind`, `standing` — `kNoSeat` (`$FF`) before the first match ends — `games`, `gamesPlayed`, `phase`, and `winner`, `kNoSeat` while the room is not over | 11 bytes |
| `LinkMessage::MATCH_START` | `MatchStartFrame` | `opponentSeat`, `kNoSeat` for a member not playing it; `clocks`, whether this member is the master | 5 bytes |
| `LinkMessage::MATCH_END` | `MatchEndFrame` | `winner`, `loser` and `next`, `kNoSeat` for none | 6 bytes |
| `LinkMessage::DEPARTED` | `DepartedFrame` | `name`, eight characters, all spaces for a player with no username | 11 bytes |
| `LinkMessage::OPPONENT_LEFT` | `OpponentLeftFrame` | `reason`, `kLeftTheRoom` | 4 bytes |
| `LinkMessage::RESULT` | `ResultFrame` | `won`, a player's report of how its match ended | 4 bytes |
| `LinkMessage::SCREEN` | `ScreenFrame` (`src/state/link_state.h`) | `cells`, 360 tile indices, the displayed map's visible window row by row from the top; `objectY`, `objectX`, `objectTile`, `objectXflip`, `objectYflip`, `objectPalette1`, forty each, the object buffer; `sheet`, the `TileSheet` the display reads; `roundOnScreen`; `countdown`, 3, 2 or 1 while the master counts down to a round, `kNoCountdown` (`$FF`) otherwise | 606 bytes |
| `LinkMessage::REMOVED` | `RemovedFrame` | `reason`, `kRemovedByHost` | 4 bytes |

The host sends SEAT through OPPONENT_LEFT and REMOVED; a player sends RESULT; a joiner playing a match as its master sends SCREEN, which the host passes on to the players watching ([Watching](#watching)). A member's roster is the queue as the host last sent it:

| When | The host sends |
|---|---|
| A joiner is seated | it: ROOM, then a SEAT for every seat. Every other member: the new SEAT. |
| A joiner is seated while a match is played | it, after its ROOM and SEATs: MATCH_START with `kNoSeat`, then the match's newest SCREEN and FIELD. |
| A member leaves between matches | every member: SEAT_LEFT, at once. Its name waits for the next match's end. |
| A match starts | every member: MATCH_START — each player its opponent's seat and whether it clocks, everyone else `kNoSeat`. |
| A match is played | every member watching it: the master's SCREEN and the challenger's FIELD, each on a tick it has changed. |
| The host removes a member | it: REMOVED. Every member: as when a member leaves, between matches or mid-match. |
| The host ends an Endless room | every member: ROOM and every SEAT again, the phase `OVER` and the standing winner the winner. |
| A match ends | every member: ROOM and every SEAT again (the queue has moved), a DEPARTED for each player who has left since the last end, then MATCH_END. |
| A player leaves mid-match | every member: SEAT_LEFT; the other player: OPPONENT_LEFT; then every member the queue, the DEPARTED and MATCH_END as at a match's end. |
| A player leaving between matches ends the room or its tie | every member: SEAT_LEFT, then ROOM and every SEAT again, with the room's new phase. |
| The host plays again | every member: ROOM and every SEAT again — the queue in arrival order, every standing cleared, the phase `PLAYING`. |

A joiner applies them in `drain` in the order they were sent, among the rest of what its host sends:

| Arrival | Into `RoomState` |
|---|---|
| ROOM | `inRoom` set; `ownSeat`, `maxPlayers`, `kind`, `standing`, `games`, `gamesPlayed`, `phase`, `winner`; the roster and the standings emptied, the SEATs behind it fill them; the last match's next challenger dropped while the room is not playing |
| SEAT | the roster's seat and its standing (`standings`, parallel to `roster`); the seat queued for its icon when the player has one (`iconsPending`) |
| SEAT_LEFT | the seat and its standing erased; `ownSeat`, `standing`, `winner` and `lastMatch` read as `afterSeatLeft` reads them; every seat that moved up and has an icon queued again |
| MATCH_START | `matchStart`; `departures` and `lastMatch` cleared; `watching` set for a member it names no opponent, cleared otherwise, and `watched` emptied either way |
| MATCH_END | `lastMatch`; `watching` cleared and `watched` emptied |
| DEPARTED | a profile with the name among `departures` |
| OPPONENT_LEFT | `opponentLeftRoom` ([Leaving](#leaving)) |
| SCREEN | `watched.screen` (`onScreenArrived`) |
| FIELD, while `watching` | `watched.field` (`onWatchedFieldArrived`), in place of the opponent's field |
| REMOVED | `removedByHost`, and the link reopened at once ([Leaving](#leaving)) |

The host's own copy fills `RoomState` from its `Room` after every change (`roomStateOf`), and takes `departures`, `matchStart` and `iconsPending` as events, and `watching` and `watched` as the transport keeps them.

## The transport

```cpp
void serveRoom(Room& room);                       // after host(); reopen() ends it
void holdOpen(bool open) noexcept;                // whether the host's screen can ask
bool startRoomMatch(GameContext& game);           // the room's next match
void reportResult(GameContext& game, bool won);   // this copy's match has ended
void restartRoom(GameContext& game);              // play again
void removeFromRoom(GameContext& game, int seat); // the host removes the player at `seat`
void endRoom(GameContext& game);                  // the host ends the room where it stands
```

`serveRoom` makes the transport the room's host. The caller holds the `Room` for as long as the transport serves it. From then `drain` runs the room in place of a Host Game's pairing: HELLOs held or refused, PROFILEs kept, a CONFIRM seated, a member whose LEFT arrives or whose connection falls departed, a RESULT read, the relay run, the watchers fed, the front joiner shown, and the host's `RoomState` brought up to date.

`startRoomMatch` starts the room's next match, when one can start, and sends MATCH_START. When the host plays it, its opponent becomes the transport's accepted peer, and the host's own protocol talks to it as it would to a Host Game's joiner; `RoomState::matchStart` tells the host's screen. When two joiners play, the host relays. Either way, anything the two players sent of the round's messages before the match began is dropped, so a late reply to an earlier clock never reaches the new match.

`restartRoom` plays the room again (`Room::restart`) and sends every member the room as it now stands — ROOM and every SEAT, the phase `PLAYING` — and brings the host's own `RoomState` up to date. It does nothing while the transport serves no room.

`removeFromRoom(game, seat)` removes the player at `seat`: their copy is sent REMOVED, and the player leaves the room at once by every path a leaving player takes (`departRoom`) — every member is sent SEAT_LEFT, a match they were playing ends with the other player the winner, and their name is told with the next match's end. Their connection is not closed with the departure: the host hangs up on them after `kRefusedDrains`, as on a refused joiner, so the REMOVED reaches them first, and their connection falling then is not read as a second departure. It does nothing for the host's own seat, for a seat the room does not hold, or while the transport serves no room.

`endRoom(game)` ends the room where it stands (`Room::end`) and, when it did, sends every member the room as it now stands — ROOM and every SEAT, the phase `OVER` — and brings the host's own `RoomState` up to date. Every copy's room screens take it on to the choice screen, as a Series' end does ([The choice screen](#the-choice-screen)).

`reportResult` is how a copy tells the room its match is over. A joiner sends RESULT to its host; the host, playing, ends its room's match directly. **The first report of a match ends it**, and the other player's report is used up when it arrives. A report still owed when the next match starts is late, and is dropped when it arrives, so it never ends that match.

### The relay

While two joiners play, each drain reads from each player every CLOCK, SHIFT, BOARD, PIECE_LIST, RULES, PAUSE and FIELD it sent, and sends them to the other player in the order they were sent, by each arrival's `sequence`, unchanged. The host's own protocol reads none of them. A CONFIRM is the pairing's and a LEFT is a departure, so neither is passed on. The master's SCREEN is read and never passed on: the newest is the watched match's screen. The challenger's newest FIELD is the watched match's field, as well as passed on.

The master clocks the handshake from its room screen; the CLOCK reaches the slave through the relay, whose room screen answers it, and the SHIFT that comes back elects the master. Both copies then go to the music screen and play the match as any other.

### Watching

Every seated member who is not playing the match being played watches it — the players waiting, a Knockout's eliminated players, a player seated during the match, and the host's own copy while two joiners play. A watcher is sent the master's own screen and the challenger's field, which make the match as the master sees it: the master's screen, with the challenger's field beside it while the round is up.

```cpp
struct ScreenFrame {                                              // src/state/link_state.h
    std::array<std::uint8_t, kScreenCells>   cells;               // 360, every one a space by default
    std::array<std::uint8_t, kScreenObjects> objectY{}, objectX{}, objectTile{};
    std::array<bool, kScreenObjects>         objectXflip{}, objectYflip{}, objectPalette1{};
    std::uint8_t                             sheet         = 0;   // the TileSheet the display reads
    bool                                     roundOnScreen = false;
    std::uint8_t                             countdown     = kNoCountdown;
};
struct WatchedMatch {                                             // src/state/room_state.h
    ScreenFrame screen{};
    FieldFrame  field{};
};

[[nodiscard]] bool        screenCrossesThisTick(const GameContext& game) noexcept;  // src/systems/spectate.h
[[nodiscard]] ScreenFrame screenFrame(const GameContext& game);
void onScreenArrived(GameContext& game, const ScreenFrame& frame);
void onWatchedFieldArrived(GameContext& game, const FieldFrame& frame);
void setWatching(RoomState& room, bool watching);
```

`screenFrame` reads the displayed map's top-left 20 × 18 cells — the map the display shows, so a pause's second map when it is up — every entry of the object buffer's place, tile and three flags, `DisplayState::sheet`, `twoPlayerRoundOnScreen`, and the countdown's number while the copy is on `GET_READY`. `screenCrossesThisTick` holds on a copy in a room that plays a match as its master while the match is up (`twoPlayerMatchOnScreen`, `src/systems/picture.h`): from the music screen through the countdown and the round to the result screens, and not on the end-of-match screen or the settings over a pause, where the watchers keep the last screen they were sent. The challenger's field is the round's own FIELD ([two-player.md](two-player.md#the-opponents-field)).

**Who sends what.** A joiner playing a match as its master sends SCREEN to the host from `send`, on a tick it crosses and differs from the last one it sent; a send that would block is tried again on the next tick. The host keeps the match's newest screen and field in its own `RoomState::watched`: its own `screenFrame` when it plays the master, its own `fieldFrame` when it plays the challenger, and otherwise the newest that arrived from the player — through the relay, or as its accepted peer's. Each drain, after the relay, `feedWatchers` sends the screen and the field to every seated member but the match's two players, each when it differs from what the watchers were last sent. A match's start empties every copy's `watched`, so the feed starts from the defaults and sends only what has changed. A player seated during a match is sent the match's newest screen and field with its MATCH_START, so it watches from where the match stands.

**What a watcher keeps.** `RoomState::watching` is set when a match starts that does not name this copy and cleared when one starts that does and when a match ends; `setWatching` empties `watched` either way. While it is set, a FIELD goes to `watched.field` rather than to the opponent's field. A SCREEN goes to `watched.screen`.

## The screens

```cpp
struct RoomWiring {
    std::function<bool()> startMatch;             // the room's host: start the next match
    std::function<void(bool won)> report;         // this copy's match has ended
    std::function<void()> restart;                // the room's host: play again
    std::function<void()> closeRoom;              // the room's host: close the room
    std::function<void(int seat)> removePlayer;   // the room's host: remove the player at `seat`
    std::function<void()> endGame;                // the room's host: end an Endless room
};
void installRoomScreens(GameStateDispatcher& dispatcher, RoomWiring room, ConnectWiring connect);
```

The screens reach the room only through `RoomWiring`, and the network through `ConnectWiring`, so a test drives them with stand-ins. An unset member reads as nothing having happened. The program wires them over the transport:

```cpp
const RoomWiring roomWiring{
    .startMatch = [&transport, &game] { return transport.startRoomMatch(game); },
    .report     = [&transport, &game](bool won) { transport.reportResult(game, won); },
    .restart    = [&transport, &game] { transport.restartRoom(game); },
    .closeRoom  = [&game, &connectWiring] { stopHostingToGameRules(game, connectWiring); },
    .removePlayer = [&transport, &game](int seat) { transport.removeFromRoom(game, seat); },
    .endGame      = [&transport, &game] { transport.endRoom(game); },
};
```

| State | Screen | What it shows |
|---|---|---|
| `ROOM_LOBBY` | the lobby | `hosting room` on the host's, `room` on a joiner's; the mode and count, `endless  3 of 8`, at 32; the rules a match is played by, `ghost on` or `ghost off`, at 40; the roster from 56; the presses at 132 |
| `ROOM_RESULT` | the end-of-match screen | what the match came to for this copy ([The end-of-match screen](#the-end-of-match-screen)) |
| `ROOM_UPDATES` | Room Updates | `room updates`, and `<name> has left the room` for each player who has left since the last match ended |
| `ROOM_TIE_BREAK` | the tie-breaker screen | the series is tied, and the two tied players who play next ([The tie-breaker screen](#the-tie-breaker-screen)) |
| `ROOM_CHOICE` | the choice screen | who won the room, and the host's choice to play again or close it ([The choice screen](#the-choice-screen)) |

Every frame of each, the screen blinks the shared cursor, keeps the back arrow, offers the SLAVE code while this copy is in a room — so the next match's master finds its answer staged, as a connect screen's does — takes up a match the host has started, and raises the host's approval when a joiner is asking. The lobby is drawn in the Game Boy's picture; the other four are centered in the two-player picture, which follows the result screens.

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

**A room that has stopped playing.** When the room reaches its tie-breaker or its end without a match ending on this copy — a waiting player's leaving settled a Knockout or a tie, or this copy was seated after the room stopped — the lobby takes the copy on to the tie-breaker screen or the choice screen, once (`RoomScreenState::endShown`). A seated player who does not play the tie-breaker waits for it on the lobby rather than being sent back.

The host's lobby announces the room on the local network every `kAnnounceEveryTicks` (30) frames, with its mode, count and maximum in the announce's last three bytes ([two-player.md](two-player.md#the-announce)).

### The end-of-match screen

A player reaches it from its match's last result screen. `twoPlayerRematch` calls `enterRoomResult(game, won, /*report=*/true)` once the match is won ([two-player.md](two-player.md#the-end-of-match-screen)); in a room it owes the host its report, which it sends on the first frame of the end-of-match screen or of Room Updates, whichever comes up first. That same frame returns the protocol to boot (`returnProtocolToBoot`), keeping the two-player flag, so the next match's handshake finds it waiting — not before, because the master's last barrier code goes out on the frame the screen is entered. A seated player who watched the match on the lobby is brought here by MATCH_END, once a match.

| This copy | The screen |
|---|---|
| won | `you won!` at 32; once the host has named the next challenger, `the next challenger` at 72 and their card in its border at (4, 92) |
| lost | `you lost!` at 32, and `you will return to the back of the queue` from 64, wrapped to 20 — in a Knockout, `you have been eliminated` |
| watched | `<winner> has defeated <loser>!` from 32, wrapped to 20 — `<winner> has won!` when the loser has left the room — and, once named, `next challenger` at 72 over the card |

The card's face is Luigi's, the role the challenger takes. The host's screen shows `start next match` at 132 while a match can start and the room is playing, and its Start, or a click on that line, starts it. B, the back arrow and the right button go to the lobby, where the host can close the room and a joiner leave it. A joiner's screen holds until the host starts the next match.

**When the match has brought the room to its tie-breaker or its end** (`RoomState::phase` not `PLAYING`), the screen shows no `start next match` and names no next challenger, and A, Start, B, a click anywhere, the right button or the back arrow move every copy on to the tie-breaker screen or the choice screen. The lobby is not reached from it until the room plays again.

### Room Updates

While anyone has left since the last match ended, Room Updates comes up by itself as a match ends, ahead of the end-of-match screen — for a player, a watcher and the host alike — once a match. Each departure is a passage from y 32, wrapped to 20 characters, a blank line between two, as many as fit above the presses. A, B, Start, a click, the right button or the back arrow moves on to the end-of-match screen. Nothing on it starts a match.

### The tie-breaker screen

The heading is the lobby's — `hosting room` on the host's, `room` on a joiner's. `the series is tied!` stands at 32 and `tie breaker` at 56, and under it the two tied players who play next — the first two seats, which the room has moved to the front — as roster rows from y 72, 16 apart, each ending with the player's series wins and losses (`2-1`) in place of the won-lost record:

```cpp
[[nodiscard]] Sprites TieBreakRows(const std::vector<LinkedProfile>& roster,
                                   const std::vector<RoomSeatStanding>& standings,
                                   std::span<const IconSheet> sheets, const TileAtlas& atlas,
                                   std::uint8_t ramp);
[[nodiscard]] std::string seriesRecordText(const RoomSeatStanding& standing);
```

| Press | Host | Joiner |
|---|---|---|
| Start, or a click on the presses' line | begin the tie-breaker | nothing |
| B, the back arrow, the right button | asks `close` / `the room` | asks `leave` / `the room` |

The host's presses read `start begin` at 132; a joiner's screen has none and waits. The question is the lobby's, and its "yes" does what the lobby's does. A tie that a departure settles takes every copy on to the choice screen.

### The choice screen

The heading is the lobby's. Who won the room stands from y 32, wrapped to 20 — `<name> wins the series!` for a Series, `<name> is the last one standing!` for a Knockout, `<name> has won!` for an Endless room the host ended, and nothing when nobody seated won it.

The host's screen has two rows at x 24, `play again` at 72 and `close room` at 88, with the blinking cursor before the chosen one at x 8, opening on `play again`:

| Press | What it does |
|---|---|
| Up, Down | the cursor between the two, with TINK, stopping at either end |
| A, or a click on a row | takes it: `play again` calls `RoomWiring::restart`, and every copy goes to the lobby as the room returns to `PLAYING`; `close room` calls `RoomWiring::closeRoom`, which hangs up on everyone and returns the host to the Game Rules page on `start hosting`, with no question first, and the room is forgotten |
| The mouse moving onto a row | puts the cursor there |

The host's choice screen has no back arrow; its B and right button do nothing, its two rows being its ways out.

A joiner's screen reads `waiting for the host` at 72 and waits. Its B, the back arrow and the right button ask `leave` / `the room`, as the lobby does.

Both screens follow the room: once the host plays again, every copy goes to the lobby with the roster from its front.

### The next match

The host's Start, from the lobby, the end-of-match screen or the tie-breaker screen, calls `startMatch`. Each member's screen takes up the MATCH_START (`RoomState::matchStart`):

- a copy not playing goes to the lobby to wait;
- a player names its opponent from the roster (the host's transport names the host's own) and clears its role; the master clocks the handshake and the slave waits for the clock;
- once the answer elects the role the host gave, the copy goes to the music screen. An answer that elects nothing has the master clock again.

Every round of the match then begins after the countdown, `get ready` over 3, 2 and 1 inside both fields, on both players' copies ([two-player.md](two-player.md#the-countdown)).

## Leaving

| Who leaves, and how | What happens |
|---|---|
| A member, between matches — B on the lobby, the quit to the title screen, the reset chord, closing the game | Its connection falls or its LEFT arrives; the host departs it from the room and sends SEAT_LEFT at once. Its name is told with the next match's end. |
| A player, mid-match | The host departs it, and the match ends with the other player the winner. That player is sent OPPONENT_LEFT — or, when it is the host, `opponentLeftRoom` runs on the host's own copy — and every member the queue, the departure and the end. |
| The host — B on the lobby, its quit, its reset, closing the game | Every member's connection falls. `peerLeft` takes a copy seated in a room to the dropped-link notice from any screen, whether or not a role was elected, and forgets the room ([two-player.md](two-player.md#a-dropped-link)). |
| A member the host removes (`removeFromRoom`) | The host sends it REMOVED and departs it at once, as a member leaving between matches or mid-match. Its copy goes to the removed notice and hangs up; the host hangs up on it after `kRefusedDrains`. |

```cpp
void opponentLeftRoom(GameContext& game, const LinkNoticeWiring& wiring = {});
void removedByHost(GameContext& game, const LinkNoticeWiring& wiring = {});
```

`opponentLeftRoom` ends the round and the match as abandoned, closes a settings screen open over the round, returns the protocol to boot with the two-player flag kept, clears the pause and stops the music. Then the copy goes to the end-of-match screen as the winner, with nothing to report: the host ended the match when the other player left. The match is recorded as abandoned on this copy, and counted as abandoned — a match, neither won nor lost — in its seat's figures.

`removedByHost` is what a removed player's copy does when its REMOVED arrives, from any screen: a round and a match under way end as abandoned, a settings screen open over the round is closed, the protocol returns to boot, the room and its screens' state are forgotten, the pause is cleared and the music stops, and the copy goes to `REMOVED_BY_HOST`, the notice YOU HAVE BEEN REMOVED BY THE HOST ([two-player.md](two-player.md#a-dropped-link)). It is not a dropped link and is not counted as one. The transport reopens the link in the same drain, so the host's hang-up that follows is never read; Confirm or Start on the notice goes to the title screen.

## Recording

Each copy records a room's match as it records any match, whatever the room's mode: `recordMatchEnd` at the rematch barrier, or `recordMatchAbandoned` when the opponent leaves ([two-player.md](two-player.md#recording)). Its rounds are filed under the round's heart rule and the room's ghost piece, as any two-player round is. Nothing about the room itself is saved — not its mode, its series score or who won it.

## Gotchas

- **A seat is an index, and indices move.** Read any seat a message names against the roster this copy holds; never keep a seat number across a match's end or a departure.
- **The roster's records are the host's count.** A player's card in a room shows the figures they brought, with every match played in the room since counted in. Their own copy holds their true figures.
- **The host plays one seat and serves all of them.** While two joiners play, the host's own copy stays on its lobby with `b close`, and its protocol reads nothing; the match is on the two joiners' copies.
- **A joiner that confirms into a full room is refused then.** The count at the WELCOME is the one its confirm screen shows; seats taken while it decides can fill the room first.
- **The two reports of a match are both expected.** The first ends the match; the second is used up quietly. A test or a tool that reports once for a match leaves one owed, which the next match marks late and drops.
- **A Series is won in the room, not on the record.** The series score is `RoomSeatStanding::seriesWins`, counted from zero when the series starts; `LinkedProfile::figures.matchesWon` is the player's lifetime record and decides nothing.
- **The tie-breaker reorders the queue.** The tied players move to the front, so every seat index can change at a match's end; the roster that comes with the MATCH_END carries the new order.
- **An eliminated player is still seated.** They count toward `maxPlayers`, appear on the roster, and are brought to every later match's end as a watcher.
- **A room shows no wins.** Its rules carry `GameRules::wins` at 1 so each match ends at its first round won, and no screen of a room shows it.
- **A watcher's screen is the master's map, not its board.** It shows what the master's player sees, the wipe, the flash and the pause included; the usernames and icons the master's frame draws as sprites over its own screens are not in it.
- **A watched screen crosses only when it changes.** A watcher that misses one — a send that would block — keeps the last it was sent until the next change.
- **A removed player stays connected for a moment.** The host departs them at once but hangs up only after `kRefusedDrains`, so the REMOVED reaches them; anything they send meanwhile is not read as theirs.

## Where to change things

| To change | Edit |
|---|---|
| How many players a room holds, and where Max Players opens | `kRoomPlayersLow`, `kRoomPlayersHigh`, `kRoomPlayersDefault` in `src/systems/room/room.h` |
| Who plays the next match, and where the loser goes | `Room::startMatch`, `Room::matchEnded` and `Room::nextChallenger` in `src/systems/room/room.cpp` |
| How a Series, a Knockout or a tie ends the room | `Room::settle`, `settleSeries`, `settleKnockout` and `endWith` in the same file |
| When the host can end the room, and who wins it then | `Room::end` in the same file; what it sends, `LinkTransport::endRoom` |
| How many games a Series can play, and where Games opens | `kGamesLow`, `kGamesHigh`, `kGamesDefault` in `src/systems/room/room.h` |
| The modes' order on the Game Rules page | `kRoomModeOrder` in `src/state/room_state.h`; their words, `roomKindWord` in `src/render/screens/connect/room_lines.cpp` |
| What play again resets | `Room::restart`; what it sends, `LinkTransport::restartRoom` |
| How a player leaving moves the queue | `Room::depart` and `afterSeatLeft` in the same file, and `LinkTransport::applySeatLeft` in `src/systems/link_transport.cpp` |
| What a room's card counts | `countMatch` in `src/systems/profile_figures.cpp`, called by `Room::matchEnded` and `Room::depart` |
| When a room is full, and when the host is asked about a joiner | `LinkTransport::roomFull` and `showFrontJoiner` in `src/systems/link_transport.cpp`; the screens `holdOpen` lists, in `src/main.cpp` |
| What the room's messages carry, or when they cross | the frame structs and their rows in `linkMessages()` in `src/systems/link_transport.h` / `.cpp`; `seat`, `startRoomMatch`, `finishMatch`, `departRoom`, `sendRoster` and `sendMatchEnd` — raise `kLinkWireVersion` with any field |
| What a relayed match passes on | `relayFrom` and `discardProtocol` in `src/systems/link_transport.cpp` |
| What a watcher is sent of a match, and when | `ScreenFrame` in `src/state/link_state.h`, its row in `linkMessages()`, and `src/systems/spectate.cpp`; who is sent it and how often, `feedWatchers` in `src/systems/link_transport.cpp`; a master's own send, `send` there — raise `kLinkWireVersion` with any field |
| What removing a player does | `LinkTransport::removeFromRoom` in `src/systems/link_transport.cpp`; on the removed copy, `removedByHost` in `src/systems/link_notice.cpp`; its notice's words and places, `src/render/screens/link_notice/` |
| When a match's report counts | `takeReport` in the same file |
| What a room's screens do on each press | `roomLobby`, `roomResult`, `roomUpdates`, `roomTieBreak` and `roomChoice` in `src/render/screens/room/room_screens.cpp` |
| What they show | `RoomScreen` in `src/render/screens/room/screen.cpp`; the roster and the tied players' rows, `Roster` and `TieBreakRows` in `roster.cpp` |
| Every word and place on them | `src/render/screens/room/layout.h` |
| The room's lines on the search, confirm and lobby screens | `src/render/screens/connect/room_lines.{h,cpp}` |
| Host Room's page and the room's Game Rules | [two-player.md](two-player.md#where-to-change-things) |
| What a seated copy does when its host goes | `peerLeft` in `src/systems/link_notice.cpp`; when its opponent goes, `opponentLeftRoom` |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^Room\.|^RoomScreens\.|^LinkTransport\.|^Spectating\.|^ConnectScreens\.|^LinkDiscovery\.|^TwoPlayerVictory\.|^TwoPlayerMatch\.|^LinkNotice\.'
```

`tests/test_room.cpp` drives `Room` alone, every mode to its end. `tests/test_room_screens.cpp` drives the five screens through a stand-in `RoomWiring` and reads their pictures back. The room cases in `tests/test_link_transport.cpp` run a host and two or three joiners over the engine's in-process pairs — a host transport opening one pair per joiner, through the harness in `tests/room_test_support.h` — through admission, matches with the host and between joiners, the relay, a Series run to its end, play again, every way of leaving, removing a player and ending an Endless room. `tests/test_spectating.cpp` reads the screen frame and when it crosses, and runs the watchers' feed with the host as the master, as the challenger and watching a relayed match, and a player seated mid-match.
