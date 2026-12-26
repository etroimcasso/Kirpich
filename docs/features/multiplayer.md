# Multiplayer

**Date:** 2026-12-15
**Status:** Complete

## Concept

Two-player play as the game plays it: two copies, each playing its own field, racing to thirty lines. Clearing two or more rows at once sends garbage up the other player's field; the first to clear their lines, or the last not to top out, wins the round, and the first to four rounds — or as many as the host set — wins the match. Each player sees the other's field beside their own, and the other's stack as the game's own gauge, pauses together when either of them pauses, and sees the result on a victory or defeat screen ([`victory-defeat-screens.md`](victory-defeat-screens.md)) before the next round starts.

The requests behind it: *"make sure you understand the game's original serial protocol for connections, because that needs to be implemented and sent over the network"*; *"for 2 player mode, I want it to be like modern tetris, so basically a second instance of the game field running next to yours, showing your opponent's play"*; and *"we do the original as the base, and add the opponent board on top"*. So the round and the match are the game's own, byte for byte over the link ([`serial-protocol.md`](serial-protocol.md)), and the opponent's field is drawn beside it from a message of its own, without changing a byte of the game's protocol.

Two-player play is recorded too: *"stats for the two player need to be kept as well, with things like 'garbage dropped / received' 'Games won / lost / dropped / etc' and other relevant ones"* ([`statistics.md`](statistics.md)).

## Design decisions

### The frame is built from the one-player frame's own steps

The game's two-player frame moves, drops, scans, locks and closes up the rows exactly as the one-player frame does, then measures the stack, tests for the round's end, reads the other side and raises any garbage. It does not award a score — a two-player round has none — and it has no demo steps. The port calls the same five piece and line-clear functions in the same order rather than calling the one-player frame, so the score award and the demo steps are absent rather than skipped.

### One status byte, read by value

Every exchange each side sends one byte: its stack height, an attack, or the end of its round. The receiver tells them apart by value — `$AA` and `$77` first, then zero, then bit 7 for an attack, then a height. The port keeps the byte as the game has it; a richer message was not needed, and would have meant two different protocols for one game.

### The end codes read backwards

A side that finishes its lines sends `$77` and remembers `$AA` as its outcome; a side that tops out sends `$AA` and remembers `$77`. The stored value means "how this round went for me" and the sent value means "what happened on my side". The port keeps both bytes, names the stored value `RoundOutcome::WE_WON` / `WE_LOST`, and writes the sent bytes as those two values read as bytes, so neither is a hand-typed constant.

### An attack waits a frame

A frame that reads the other side's attack composes none of its own: the game skips straight to sending the byte it already had, and this side's attack goes out on the next exchange. The port keeps the delay. Composing both in one frame was the alternative; it would change when an attack lands, which a player can feel in a close round.

### A received attack rises at the next spawn

An attack read from the wire is staged, and the next piece to spawn marks it; the frame that sees the mark raises the field. So garbage never rises under a falling piece. The rows pushed off the top are lost — the game writes them into memory before its board, which nothing reads, and the port's board has no rows there.

### The pause looks like the one-player pause

The one-player pause switches to the paused screen; the cartridge's two-player pause does not, and only prints PAUSE into the panel's blank strip on both copies. The port keeps that word and shows the one-player pause's screen over the field as well: the field blank, HIT START TO CONTINUE GAME, HIT A / SETTINGS under it, and no pieces. Only the player who paused can end the pause, so the other copy leaves out the part about Start. The words alone, over a field still showing, was tried first and did not look like a pause. The other player goes on seeing the field, not the pause. A opens the settings screen from a two-player pause as it does from a one-player one: the exchange is polled, and the slave answers clocks whatever screen is up, so the pause holds underneath it.

### The settings screen is the options screen

Two-player play has no options screen of its own. Everything there is to change is on the settings screen, which either player opens with A during a pause, and the pause says so. HIT A / SETTINGS is on it, as on the one-player pause.

In a room, the host's pause also reads HIT SELECT / ROOM under it, and Select opens the room's **Room** menu over the paused round ([`rooms.md`](rooms.md#the-room-menu-from-the-hosts-pause)). Everywhere else Select toggles the next piece, paused or not.

There is no garbage option either, because the cartridge's own attack is one: clearing two or more rows at once sends garbage to the other player.

### Either player can pause, and only that player can unpause

*"anyone should be able to pause, but only who paused should be able to unpause"*. On the cartridge the pause belongs to Mario, who holds Luigi paused by sending a pause byte every frame; Luigi has no way to ask for one. Here each copy tells the other when it starts and stops holding the pause, in a message of its own, and the round is paused while either of them does. If both press Start at once, the host's pause is the one that counts. Escape is the pause's press as Start is, on either copy ([`gameplay.md`](gameplay.md)).

The round's exchange stands still while it is paused, so an attack already on its way lands when play resumes rather than being lost. Keeping the cartridge's byte and sending it both ways was the alternative: the exchange only moves when the host moves it, and a pause byte overwrites whatever was about to be read.

### Ending the pause closes the other player's settings

Either player can open the settings screen during a pause. The player who paused ending it closes whatever the other has open, and both play on. Leaving that screen up would freeze one field while the other played, and a round finished in that time would end without the other player hearing it.

### Quitting to the title screen disconnects

*"I was able to still open the pause menu, then quit to the title in the middle of a game *as the host* and it didn't disconnect"*. Quitting to the title screen from the pause closes the connection, whichever player does it. The round and the match end as abandoned on both copies, the other player sees CONNECTION DROPPED, and two-player Start opens the connection menu on both. The four-button reset keeps the connection of a match, so two players who reset can start again from their title screens.

### Recording opens with the pieces and closes where play stops

A two-player round is opened for recording at the end of the round start's bulk transfer, on both copies — the first moment the start height and the rules are settled on both — and closed where play stops: this side's lines done, its top-out, or the other side's top-out read off the wire. Its result, its attacks and the match are counted by their own calls, which find their slice through a match block that stays open for the whole match, because the round block is already closed when they arrive.

### No achievement round

The achievement set has nothing for two-player play, so a two-player round arms no achievement round, and a two-player top-out raises no round-end check. *"we can figure out some achievements for 2P"* — later.

### Two-player is a fourth mode in the all-time figures

*"All Time will include the pieces count of 2P, and whatever is separated from All Time in like mode a/b/c gets its own 2P row."* The all-time totals take two-player rounds in, the `2p` row on the statistics screen opens pages of every two-player count read by start height and by the ghost rule, and the All Time pages carry a `players` row and a `heart` row ([`statistics.md`](statistics.md)).

### The master's heart setting governs the round

*"2P should get heart stats too."* The master's heart setting decides the round's gravity on both copies and crosses the link at the round's start, so both copies play one speed and record the round under one heart flag.

### The host's rules level the field

*"which will enable the ghost piece for all players regardless of their settings, just as it disables it now despite their settings. This way, the playing field is level, everyone plays the same rules, etc."* The host sets the game's rules on the Game Options screen ([`connecting.md`](connecting.md#game-options-on-host-game)), and they are the round's for everyone in it. The first is the ghost piece, off by default.

- **On, both copies draw the falling piece's shadow; off, neither does.** Neither player's own ghost setting counts in a two-player round, so the settings screen's `ghost` row is dimmed and locked while it is open over one.
- **The rules cross twice.** The host's welcome gives them to the joiner, whose player accepts them before the match, and the master's rules message restates them at every round's start beside the heart rule, so a round can never be played by two sets.
- **They last as long as the link.** A rematch keeps them: whichever copy starts the next match, it is still the host's game. They were first kept through a reset on either copy while the two stayed linked, because a joiner that reset and started first would otherwise have turned the host's rule off for both. A reset now always hangs up (*"yes, always hang up on reset"*), so it ends the game and its rules with it, and the next game's rules are the next host's.
- **The shadow steps aside for the pause**, as it does in a one-player round.
- **The opponent's field is drawn without one.** It shows their field and their piece, and a shadow there would say nothing the player can use.

The second is **Wins**, how many round wins take the match, four by default: *"Wins is a game setting for all modes"*. At four the match is the game's own, its fourth win shown as five; any other number, one to 255, is won at that number, and the result screens show a tally past four as digits ([`victory-defeat-screens.md`](victory-defeat-screens.md)). It crosses as the ghost piece does, in the welcome and in every round's rules message.

Each round and match is recorded under the ghost rule, so the statistics tell a game with the ghost piece on from one without it ([`statistics.md`](statistics.md)). The wins name no table of their own: they decide how long a match is, not how a round is played, and a match is counted won or lost by whichever side reached them.

Heart is not one of these rules. It is the master's own title-screen setting, read as each round is laid, as on the cartridge.

### The opponent's field, in a wider picture

*"a second instance of the game field running next to yours, showing your opponent's play"*. The picture widens from the Game Boy's 160 × 144 to 256 × 144, and the added 96 pixels are exactly a field in its frame: the two frame columns of the round's own backdrop and the ten cells between them. The player's own screen is not moved, scaled or redrawn, and the gauge stays beside it, because *"we do the original as the base, and add the opponent board on top"*.

- **The picture is wide for all of two-player play**, from the moment two-player Start leaves the title to the moment the title comes back: *"2P mode needs to have a fixed viewport size … when it's a screen that was on the smaller size, make it centered like it already is when you're selecting music"*. It begins at the connection menu, or at the notice that asks for a username in its place, and takes in the connect screens, the profile screens, a room's lobby and the Room menu as well as the match, so the window changes size once as two-player play starts and once as it ends, and never between a room's screens and its matches. The screens with no opponent's field beside them are centered, with black margins. The wide picture first began at the music screen, which left the connect screens, the lobby and the profile screens in the Game Boy's picture and resized the window every time play crossed between them and a match.
- **The settings screen over a pause is centered**, *"like the rest"*, and the round returns to the left with both fields when it closes. Leaving the settings where the round was, with the opponent's side black, was built and tried first.
- **The round's layout holds until the result screen is drawn.** The final board stays up for forty frames after a round ends, and both fields stay with it.
- **What crosses is the displayed map and the falling piece**, not the board. The other player then sees the wipe, the flash and the curtain with no code of their own for any of them, and the game's protocol is untouched.
- **One field a frame, only while the round is on screen.** A field that does not get through is replaced by the next one. Sending changes alone was not needed: a field is 199 bytes.
- **A new round opens on an empty field.** The last round's final board is forgotten on the result screen, so it is never what a player sees while the next round's first field is on its way.
- **The opponent's field draws through the player's own palette**, so the two fields look alike.
- **The aspect has nothing to choose**, because the picture is 16:9 with square pixels ([`fullscreen-scaling.md`](fullscreen-scaling.md)).

### A won match ends on the end-of-match screen

A match that has been won goes on, past the victory or defeat screen, to one more screen: **You Won!** or **You Lost!**, and the other player's card under **The Next Challenger**. It is the room's end-of-match screen, which the owner meant to serve both: *"the screen to play the next opponent can be reused as a rematch / replay screen"*. In Host Game the next challenger is the same opponent; the host's copy shows **Push Start**, and its Start begins the next match from the height screen, the tallies cleared, as the victory screen's Start once did. The card's won-lost record counts the match just played. A room's form of the screen is [`rooms.md`](rooms.md#the-end-of-match-screens)'s.

### Get Ready before every round

Two players who are not in one room cannot see each other get ready, so every two-player round begins with a countdown on both copies, in a Host Game and in a room: **Get Ready** over 3, 2 and 1, half a second each, and then the pieces fall. *"when a game starts, there needs to be a new screen that counts down from like 3, so the two players can be prepared"*, *"This goes for *all* games. Since it's not in person, we have to do stuff like this"*. It is drawn inside both fields, over the round's own screen, in the shape of the pause message: *"So the text will go inside each side's field, like how the pause text is inserted in the single player game"*. It comes after the height screen on a first round and before every rematch round; no press acts on it, the pause cannot be taken during it, and each copy's field crosses to the other while it counts. How it fits the setup's flow is [`../engine/two-player.md`](../engine/two-player.md#the-countdown)'s; the decision, and the **Go!** that was taken out of it, is recorded with the rooms it was made for ([`rooms.md`](rooms.md#get-ready-before-every-round)).

### A dropped link is shown, not followed silently

See [`serial-protocol.md`](serial-protocol.md) § The other copy leaving shows a notice. A copy whose opponent leaves mid-match ends its round and its match as abandoned and shows CONNECTION DROPPED until the player presses Confirm or Start. In a room, a member whose host closed the room reads GAME ENDED BY HOST in its place, and a player the host removed reads YOU HAVE BEEN REMOVED BY THE HOST; neither is counted as a dropped link ([`rooms.md`](rooms.md#the-hosts-form-of-the-menu)).

## Implementation details

| What | Where |
|---|---|
| The frame, the stack measure, the status byte, the gauge, the attack's apply | `src/systems/two_player_round.{h,cpp}` |
| The round's end, the victory and defeat screens, the rematch | `src/systems/two_player_victory.{h,cpp}` |
| The end-of-match screen | `enterRoomResult` and `roomResult` in `src/render/screens/room/room_screens.{h,cpp}`, drawn by `RoomScreen` (`screen.{h,cpp}` beside it) |
| The players' usernames on the setup and result screens, and their icons in the boxes | `src/systems/two_player_names.{h,cpp}`, `src/render/two_player_names.{h,cpp}` ([`player-profile.md`](player-profile.md#the-username-replaces-mario-and-luigi)) |
| What is sent of a field and what is kept | `src/systems/opponent_field.{h,cpp}`, `FieldFrame` and `LinkState::opponent` (`src/state/link_state.h`) |
| The opponent's field and piece | `src/render/opponent_field.{h,cpp}`, on a layer from `src/render/components/tile_layer.{h,cpp}` |
| Which picture is up, and where a screen sits in it | `src/systems/picture.{h,cpp}`, `src/render/picture.{h,cpp}` |
| The pause: Start, its effect, the word | `handleStartSelect`, `applyTwoPlayerPause`, `printTwoPlayerPause` (`src/systems/gameplay.{h,cpp}`) |
| One pause between two copies, and the settings it closes | `twoPlayerPauseBeat`, `onPauseArrived` (`src/systems/two_player_round.{h,cpp}`), `LinkMessage::PAUSE` (`src/systems/link_transport.{h,cpp}`) |
| The pause screen | `src/render/two_player_pause.{h,cpp}`; its words, `stampPauseMessage`, `stampSettingsHint` and, on a room host's copy, `stampRoomHint` (`src/systems/gameplay.{h,cpp}`) |
| Quitting to the title screen | `resetConfirmScreen` (`src/systems/settings_screen.cpp`) and `SettingsWiring::leaveRound`, filled in `src/main.cpp` |
| The heart rule | `GameFlowState::twoPlayerHeart` (`src/state/game_flow_state.h`), `initTwoPlayerRound` and `onRulesArrived` (`src/systems/two_player_setup.{h,cpp}`) |
| The host's rules | `GameRules` (`src/state/game_rules.h`), `GameFlowState::twoPlayerRules`; `WelcomeFrame` and `RulesFrame` (`src/systems/link_transport.{h,cpp}`), `onRulesArrived`; kept through a reset by `softReset` (`src/systems/boot.cpp`) |
| The shadow in a round | `ghostPieceOn`, `ghostVisible` (`src/render/ghost_piece.{h,cpp}`) |
| The locked `ghost` row | `settingsRowLocked` (`src/systems/settings_screen.{h,cpp}`), drawn dimmed by `SettingsScreen` (`src/render/screens/settings/screen.{h,cpp}`) |
| The recording | `src/systems/stats.{h,cpp}`; the table by rules and start height, `StatsState::twoPlayer` (`src/state/stats_state.h`); `src/state/stats_persistence.{h,cpp}` |
| The other copy leaving, and the notice | `src/systems/link_notice.{h,cpp}`, `src/render/screens/link_notice/` |
| Connecting two copies | [`connecting.md`](connecting.md) |
| The host's wiring | `src/main.cpp` |
| Tests | `tests/test_two_player_round.cpp`, `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp`, `tests/test_two_player_names.cpp`, `tests/test_two_player_pause_menu.cpp`, `tests/test_opponent_field.cpp`, `tests/test_picture.cpp`, `tests/test_two_player_pause_screen.cpp`, `tests/test_stats_two_player.cpp`, `tests/test_link_notice.cpp`, `tests/test_game_rules.cpp`, `tests/test_ghost_piece.cpp` |

A round is thirty lines at level 1, Type B. The danger music plays at a stack of twelve rows. An attack of five rows or more is ignored on receipt. A match is first to the wins the host set, four unless it set another number; at four it is the game's own, shown as five. The guide is [`../engine/two-player.md`](../engine/two-player.md).

## Open questions / future work

- **Two-player achievements.**
- **A server.** A room runs in all three modes, with watching and the Room menu ([`rooms.md`](rooms.md)); a server application that hosts games without the game running is still to come.
