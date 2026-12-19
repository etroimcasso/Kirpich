# Rooms

**Date:** 2026-12-18
**Status:** Partially implemented

## Concept

A room is one copy of the game hosting several players at once: *"we need Host Room to be where you can have multiples in that queue, and then we need a Host Game one that's just for a single other player to join"*. Players join the host's copy and wait their turn in a first-come-first-served queue; two of them play a match, and the winner stays on to face the next challenger. Every match crosses through the host's copy, whoever is playing, so nobody but the host needs a way in from the internet. It is the first step of a larger aim: *"I'm kinda turning this into a whole multiplayer experience eventually"*.

It is reached from **Room**, the second row under **Host** on the connection menu, which opens Host Room's page ([`connecting.md`](connecting.md#the-menu-three-groups-and-rows-for-later)). It rests on the [player profile](player-profile.md): *"the room stuff is going to require functionality where each Kirpich player creates a profile in their game, and their stats come across and can be shown in the rooms in another UI that shows player profiles"*.

Built so far: what a room stands on and Host Game can use alone — the **Wins** rule, the number entry every number in the game is entered through, and the two-player record that crosses with a player's profile — and Host Room's page with its **Game Rules** page. [Not built yet](#not-built-yet) is what the owner has decided for the rest.

## Design decisions

### Wins is a rule of a hosted game

The match the game plays was first to four round wins, and that was fixed. It is now a rule a host sets for a game, under the word **Wins**, on the **Game Rules** page Host Game opens, beside the ghost piece: *"Wins is A GAME RULE, belongs in the right place in Host Game"*.

A room has no wins rule. Its play is decided by its mode — **Knockout**, **Series**, which is how many games are played, or **Endless** — each with what it needs and nothing else; wins is part of none of them: *"the "Game Options" thing in Host Room shouldn't show "Wins" in there"*. A room's rules carry the wins at one, so each of its games ends at the first round won.

It runs from 1 to 255: *"no one is gonna want to sit there and play an unsigned 32bit range to its max, do an 8 bit max, it's an 8 bit game after all"*. One byte, so it crosses as one.

At four the match is exactly the game's own. The cartridge shows its fourth win as a fifth stamp and ends the match there, and that is kept whole: the screens, the stamps, the music and the records at four are what they were. At any other number the match is won at that number.

Like the ghost piece, Wins belongs to the game being hosted and is not kept: Host Game opens at four each time.

### The joiner and the search are told the wins

Every joiner of a game sees the rules before it plays, and the wins are always among them: the confirm screen reads `game rules:` and under it `ghost | wins 4`, or `wins 4` alone while the ghost piece is off. A host's announce on the local network carries the wins too, so the search screen shows them under the found host's rules, and the round's own rules carry them, so both copies end the match on the same win. A room shows no wins on either screen: its confirm screen's rules are the ghost piece alone, `ghost on` or `ghost off`, and its search line holds the room's count where a game's wins would be.

The announce grew to twenty bytes for it, with three more for the room's mode, its count of players and its maximum, all zero for a game, so the search screen tells a room from a game and shows how many are in it. Copies from before this change neither pair with this one nor show up in its search.

### A tally past four: a face, then digits

The result screens' strip has four boxes, one stamp a win. A match of seven wins does not fit four stamps. Two forms were drawn over the game's own art; the owner chose the face and digits: *"form A is the better one, so we can have a max of [face][9][9][9]"*. Past four wins, a side's strip holds its face, or its player's icon, in the first box and the tally's digits in the boxes after it, a digit to a box, so every number Wins allows fits. At four or fewer the strip is the game's stamps.

### Every number is entered the same way

The Wins row was first drawn as a field of free digits, like the port's. The owner's correction: *"the number this one is representing, it is latched it, and it has a limit, so you need to take the numeric input in *all* of the application and use the palette editors kind, where it has specific rules for incrementing by 10 with the arrows/dpad/etc, but make it a reusable component for entering numbers that gives it the range clamping automatically by representing the number that the input is changing"*, and *"numeric input still needs to accept keyboard input, but just the numbers"*.

So a number is one component: a value held to a range and shown in every place of it, `004`, entered with A or a click. Up and Down step the picked place, Left and Right move the pick, a typed digit replaces the picked digit, and A keeps the value while B or Escape puts it back. Arrows stand only where a step or a move exists, and the mouse clicks them. It can never hold a value outside its range, so the port, entered the same way, can no longer be a bad one. The palette editor's color channels were the game's one numeric entry before, and are this component now; the rotation editor's number is a place on the walk through the palettes, not a value with a range, and is left as it is: *"I think the rotation editor isn't numeric, yeah"*.

### The palette editor takes the mouse

*"we might as well make the palette editors (both of them) mouse-capable with the back button when moused over while we're at it"*. Its channels being numbers, the palette editor got the mouse with them ([`custom-palette.md`](custom-palette.md)).

### Host Room's page, and the Game Rules page

Host Room's page is Host Game's with **Max Players**, a number from 2 to 16, opening at 4: *"max players 16 default 4"*. Its first form, approved first, stood nine lines a pitch of 12 apart — **Mode**, **Password** and its field, **Port**, **Max Players**, **Room**, **Games**, **Game Options**, **Start Hosting** — with the room's mode and its games on the page itself.

Taking Wins off the room's screens moved the rules to a page of their own: *"I think it's better to have the game's RULES on their own page, like have Game Options turn into Game Rules, and consolidate the ghost stuff with the specific rule sets each game has, and only show what's relevat"*, and starting to host moved there with them, the setup page's last row reading **Set Game Rules** ([`connecting.md`](connecting.md#game-rules-a-page-of-their-own-where-hosting-starts), where the whole exchange is recorded). So Host Room's page is six lines: **Mode**, **Password** and its field, **Port** and **Max Players** a line apart, and **Set Game Rules** at the bottom. Its Game Rules page is **Ghost** and **Mode** — **Knockout**, **Series** with **Games** under it, or **Endless** — and **Start Hosting**, which opens the room's lobby. Mode reads **Endless** for now, the one mode built, and takes no press; Knockout, Series and Games come with the rest of the modes.

### The two-player record crosses with the profile

A room will show who is in it, and the profile is what it shows. The card two connecting players see gained the record: *"a Win/Lose ratio in the cards now, if it fits"*, and *"won-lost is better. Win rate has no actual meaning"*. The Profile screen gained three pages, **Single Player**, **All-Time** and **Multiplayer**, and a player can keep their one-player figures from others with **Hide My 1P Stats**. All of it is [`player-profile.md`](player-profile.md#three-pages-single-player-all-time-multiplayer)'s.

## Not built yet

What the owner has decided for the room itself, each to be shown as a picture for approval before it is built:

- **The host plays the first seat.** *"Host plays first seat."* The host is the first in the queue and plays the first match against the second, and the host starts that first match from the lobby when it is ready, so friends can gather first. After that the room pairs on its own.
- **Arrivals wait; a full room refuses.** *"Alert waits, and search screen tells count, yes."* A player who dials a room while a match is on waits, and the host's alert comes up between matches. The search screen tells a room from a game and shows how many are in it.
- **The room's modes.** The Game Rules page's **Mode** row steps through **Knockout** (a loser is out), **Series** (a set number of games, with a **Games** row under it) and **Endless** (the queue never ends): *"Room / Knockout / Series / Endless"* — the room, and its three modes.
- **After a match.** *"it'll say "You won!" or "You lost!" and then "the next challenger" and shows the user card, or "You will return to the back of the queue" or "You have been eliminated""*. A player who leaves is announced to everyone then, not mid-match: *"So it'll be like "Player has defeated Player2!" "Next challenger": Player3 card, "SoreLoser has left the room""*. In Host Game the same screen offers the rematch.
- **The host's player list.** The list of the players in the room has a form for the host with more in it: *"we need to have a host version of that player list UI for the room. Like right now there's the plan for the player list -- that same list needs to have expanded functionality only for the host, so they can remove people, and also decide the game has ended if it's endless, so a winner is declared, etc"*. The host can remove a player, and can end an Endless room's game so a winner is declared.
- **How a Knockout or a Series ends.** *"1. Player with most matches 2. Host chooses what happens next"*.
- **Watching.** *"waiting players see the playing screens, with the winner on the left and the challenger on the right, and they can press pause to open up their own menu, and pressing select in spectator mode shows the Room menu, which will let you scroll through a list of cards for the people in the room, and when you press A / Click on one, you can view their profile."* The picture is the two-player one, with the challenger's portrait where the next piece would be and a mark in the center bar that says the player is watching: *"we don't get to see "next piece" when spectating, instead, that spot holds the portrait of the challenger"*.

## Implementation details

| What | Where |
|---|---|
| The rule | `GameRules::wins`, `kDefaultWins` 4, `kWinsLow` 1, `kWinsHigh` 255 (`src/state/game_rules.h`) |
| When a match is won | `winningTally` (5 at four wins, the number otherwise) and `matchWon` (`src/systems/two_player_round.h`), read by the result screens (`src/systems/two_player_victory.cpp`) and the records (`recordMatchEnd`, `src/systems/stats.cpp`) |
| The strip past four | `resultStamps` (`src/systems/two_player_names.{h,cpp}`) and `ResultTallies` (`src/render/two_player_names.{h,cpp}`) |
| The Wins row | `GameRulesRow::WINS` and `ConnectState::wins` (`src/render/screens/connect/connect_state.h`); `gameRulesRowShown` (`connect.h`), on Host Game's page alone; `kWinsLabel`, `gameRulesRowY` and `winsEntry` (`layout.h`) |
| A room's rules | `kRoomDefaultWins` (`connect_state.h`); `GameRulesRow::ROOM`, `gameRulesRowSelectable` (`connect.h`); `gameRulesPicture` (`screen.cpp`) |
| Host Room's page | `HOST_ROOM_SETUP` (`include/kirpich/game_state.h`); `ConnectState::hostingRoom` and `maxPlayers`; `hostRowY` and `maxPlayersEntry` (`layout.h`); `ConnectWiring::hostRoom` (`connect.h`) |
| The search and confirm lines | `kFoundWinsY` (`src/render/screens/connect/layout.h`); the rules line in `src/render/screens/connect/screen.cpp` |
| The wire | `RulesFrame::wins`, `WelcomeFrame::wins`, `kLinkWireVersion` 9 (`src/systems/link_transport.{h,cpp}`); `Announce`, `kAnnounceSize` 20, `KIRPICH2` (`src/systems/link_discovery.{h,cpp}`) |
| The number entry | `src/systems/number_entry.{h,cpp}` — `NumberEntry`, `numberEntryFrame`, `typeIntoNumberEntry`, `clickNumberEntry`; its picture `src/render/components/number_entry.{h,cpp}`; a number among a screen's rows, `src/systems/field_row.{h,cpp}` |
| Tests | `tests/test_game_rules.cpp`, `tests/test_number_entry.cpp`, the wins cases in `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp`, `tests/test_two_player_names.cpp`, `tests/test_connect_screens.cpp`, `tests/test_link_transport.cpp` and `tests/test_link_discovery.cpp` |

The guide pages are [`../engine/two-player.md`](../engine/two-player.md) (the rule, the wire, the announce, the result screens) and [`../engine/input.md`](../engine/input.md) (the number entry).

## Open questions / future work

- **The room itself**, as [Not built yet](#not-built-yet) lists it: the lobby, the relay, the queue, the room's three modes, watching, and the Room menu that opens another player's profile.
- **A Series tie, and an eliminated player.** Who wins a Series that ends level, and whether a player knocked out stays to watch, are to be settled when they are built.
- **Rooms without a playing host.** A server application that hosts a room with no game running, and tournaments on top of it, come after rooms.
