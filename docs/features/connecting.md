# Connecting

**Date:** 2026-12-15
**Status:** Complete

## Concept

Two copies of the game find each other and link, from the title screen's two-player Start to the music screen. One copy hosts and the other joins it — by typing the host's address, or by finding it on the local network. The host sets the rules of the game before it starts. When a joiner dials in, the host sees who wants to join and accepts or denies them; the joiner then sees whose game it has joined, and by what rules, and accepts or denies that. Each sees the other's player card while they decide. With both agreed, the two copies go on into the match as two Game Boys with a cable between them would.

The requests behind it. Two-player Start with nobody linked opens a screen for this rather than a notice: *"2P start should bring you to a connection screen"*. A player who has not set a username is asked for one on the way ([`player-profile.md`](player-profile.md#a-username-is-required-for-two-player-play)). Direct connection *"lets you either enter an address or let the thing find the other player on the network"*. Pairing works *"like wifi or bluetooth, where you pair either open with no keycode, or you broadcast and only accept a key"*. And it reaches past the local network: *"we need it to allow direct lan and the internet. The goal is for this to be able to host tournaments and stuff over the network. Even if we end up having to create a server application for hosting Kirpich games remotely without the app being required, we can do that"*.

The guide is [`../engine/two-player.md`](../engine/two-player.md#connecting).

## Design decisions

### The menu: three groups, and rows for later

The screen two-player Start opens is *"(Header: Connect) Direct | Search (Header: Host) Game | Room"*. **Direct** dials an address the player types; **Search** finds a host on the local network and dials it; **Game** hosts a game for one other player; **Room** hosts several in a queue, the winner staying on. A three-row menu — *"Direct Connect | Find Player | Host Room"* — was rejected for the two groups because a room and a single game are different things: *"we need Host Room to be where you can have multiples in that queue, and then we need a Host Game one that's just for a single other player to join"*.

Room waited on the player profile: *"the room stuff is going to require functionality where each Kirpich player creates a profile in their game, and their stats come across and can be shown in the rooms in another UI that shows player profiles"*. Until it could be opened it stood on the menu dimmed, by a rule for every unfinished row: *"Future functionality that is not complete yet will show as dimmed text in the root menu it appears"*. It now opens Host Room's page; what is decided for rooms and what is built so far is [`rooms.md`](rooms.md).

**Tournament** stands dimmed under both **Connect** and **Host**, for joining one and for hosting one, under the same rule; the cursor passes over both.

A third group, **User**, holds the player's own rows rather than a way to connect: **Profile** opens their profile ([`player-profile.md`](player-profile.md)). A **Settings** row stood dimmed under it until its one setting went to the profile's Edit Profile menu, and then came off the menu: *"just remove the settings thing there for now"* ([`player-profile.md`](player-profile.md#a-third-group-on-the-connection-menu)).

### Every screen takes the mouse

*"and then give the 2P connect / host screen the same treatment, with the back button"*, then *"Host game screen needs the same treatment (back button and mouse support), and the Connect screens do too"*. The cursor follows the mouse onto a row and a click does what A does there. The dimmed rows take no click, as the cursor takes no stand on them. The back arrow stands at the top left while the mouse is in the window, and *"the Right click is the same as the back action"*. The two differ in a field being written: *"the right click is a BACK IN HISTORY not an EXPLICIT LEAVE THIS PAGE BUTTON"*, so a right click there leaves the field and keeps the screen, as B or Escape does, and a second leaves the screen; the arrow leaves the screen at once.

A field being written stays entered while the mouse moves: the keys go on writing in it, and the cursor moves onto the row under the mouse to show where the next click will land. Only a click decides — a click in the field stays in it, a click anywhere else leaves it and acts there. A click in a field enters it at the place clicked, and past the end of the text at its end, so a click never leaves a hole in an address. **Mode** and **Ghost** are selectors: a click anywhere on the row turns to the next value, from the last back to the first, so a click on one of two gives the other.

Going back from the two screens that ask is a no, as B is.

### The screens stand in the two-player picture

Every screen here, from the connection menu to the music screen, is centered in two-player play's wider picture with black margins, as the music screen is, so the window widens once as two-player Start leaves the title and keeps that size until the title comes back ([`multiplayer.md`](multiplayer.md#the-opponents-field-in-a-wider-picture)).

### Hosting opens a setup screen first

Picking Game opens a setup screen, and the waiting screen comes after it: *"when you select 'host ___' the screen that configures it should be the one that has this stuff … the waiting screen comes AFTER that"*. The setup screen began as *"'Open | Password' with entry, and a 'Start hosting' button"* — a `mode` row reading `open` or `password`, the password field (dimmed while open), and `start hosting` last. The on-screen word is **password**. Starting to host has since moved to the Game Rules page, which the setup screen's last row opens ([below](#game-rules-a-page-of-their-own-where-hosting-starts)). The waiting screen shows the address and port another copy dials, and the password while the host wants one, so the host can read them out.

### The host chooses its port, or leaves it to the system

*"At the moment, the "Host Game" page randomizes the port for you. The host should be allowed to specify a port, and if they don't, it randomizes, with blank / random being teh default"*. Asked where the row goes: *"under password, above game options"*. So Host Game read **Mode**, **Password**, **Port**, **Game Options**, **Start Hosting**, and reads **Mode**, **Password**, **Port**, **Set Game Rules** now. **Port** is a number of five digits beside its label, in the column the mode's value stands in, and it reads `00000` each time Host Game opens. `00000` leaves the port to the operating system, as before; any other number is the port the host listens on, so a port forwarded on a router can be kept from game to game. The waiting screen shows whichever port was taken.

The port is entered as every number the game takes is: *"you need to take the numeric input in *all* of the application and use the palette editors kind, where it has specific rules for incrementing by 10 with the arrows/dpad/etc, but make it a reusable component for entering numbers that gives it the range clamping automatically by representing the number that the input is changing"*, and *"numeric input still needs to accept keyboard input, but just the numbers"*. A or a click enters it; Up and Down step the picked digit, Left and Right move the pick, and a typed digit replaces the picked one. The number is held to 0-65535, so no value it holds is a bad port, and the **Bad Port** status the port field had is gone. A port the system will not give — one another program holds, or one it keeps for itself — reads **Cannot Host Here**, as a failed listen always has. The row is a number whatever the mode, so it is never dimmed. Start from inside it goes on to the Game Rules page, as it does from every other row. Like the password, the port is forgotten when Host Game opens from the menu; a port kept as a setting would be a change of its own. Host Room's setup page, being Host Game's with **Max Players**, carries the same row.

### Game Rules: a page of their own, where hosting starts

The rules began on a **Game Options** screen opened from Host Game: *"I want there to be another option on the "Host Game" page, to open a "Game Options" screen, that will be shared with the Host Room stuff later, that allows you to configure game rules and stuff. For now, the first rule will be "Ghost Piece""*. It held `ghost`, at `off` or `on` under the word the settings screen's own row has, and later `wins` under it, and Host Game kept `start hosting` as its last row.

Rooms changed it. Wins does not belong to a room: *"the "Game Options" thing in Host Room shouldn't show "Wins" in there. In fact, "Wins" doesn't belong in Game Options, it belongs on the Host Game page in the main menu there"*. Then, asked how Host Room's page would take another line: *"I think it's better to have the game's RULES on their own page, like have Game Options turn into Game Rules, and consolidate the ghost stuff with the specific rule sets each game has, and only show what's relevat"*. Two pictures were turned down — the first had Wins on Host Room's rules page, the second on both setup pages: *"Wins is A GAME RULE, belongs in the right place in Host Game. ALSO, now that we have the ruleset on a different screen, when you "Start Hosting" there needs to be an additional screen that presents you with the game rules and asks for confirmation before hosting"*. That extra screen was then folded into the rules page itself: *"even better idea! "Start Hosting" changes to text that indicates it's now taking you to the page that selects rules"*. The setup pages' last row went through **Next: Game Rules** (*"awkward wording"*), **Game Rules ->** (*"now it looks like you can select items like up there in the Mode selector"*) and **Set Up Game**, to **Set Game Rules**. And the page takes the mouse: *"remember that these need to be mouse capable, so they need the back arrow when the mouse is there"*. Approved as drawn: *"yep that's all planned"*.

So:

- **Host Game's page** keeps its lines — **Mode**, **Password** and its field, **Port** — and its last row, on the line **Start Hosting** had at the bottom, reads **Set Game Rules**, with no arrow.
- **Host Room's page** is **Mode**, **Password** and its field, **Port** and **Max Players** a line apart, and the same **Set Game Rules** at the bottom. It has no wins, no room and no games.
- **Set Game Rules** opens the **Game Rules** page; so does Start from any row of a setup page. Nothing is hosted from a setup page.
- **The Game Rules page** holds only the rules that apply. From Host Game: **Ghost** and **Wins**. From Host Room: **Ghost** and **Mode**, the room's mode, with **Games** under it only for a series. Rules stand 16 pixels apart from the top line, as the game options screen's did. A rule a game does not have is left out rather than dimmed.
- **Start Hosting** is the page's last row, on the line **Set Game Rules** stands on, and it is where hosting starts; Start hosts from any row of the page, from inside **Wins** or **Games** too. A port that cannot be taken keeps the page, which reads **Cannot Host Here** at the bottom.
- **B** on the page goes back to the setup page with the cursor on **Set Game Rules**; the page opens with the cursor on its first rule. B on the waiting screen goes back to the page hosting started from, the cursor on **Start Hosting**.
- **The mouse** works there as on every connect screen: the shared back arrow while the mouse is over the picture, a click on a row doing what A does, a click on the ghost rule giving it its other value, a click on **Wins** entering it, and the right button going back.

A room's **Mode** steps **Series**, **Knockout** and **Endless**, opening at Series, and a Series has **Games** under it, from 2 to 99, opening at 2; Mode is a selector, as **Ghost** is, and stepping it off Series while the cursor is on Games takes the cursor up to Mode. What each mode does is [`rooms.md`](rooms.md#three-modes-series-knockout-and-endless)'s. What a rule does to a round is [`multiplayer.md`](multiplayer.md#the-hosts-rules-level-the-field)'s.

**Wins** is how many round wins take the match in a hosted game, up to 255, one byte, entered *"with the mouse, the arrows, the pad and the keyboard"* — a number, three digits, `004` as Host Game opens it, held to 1-255. At four the match is the game's own; any other number plays to that many wins ([`multiplayer.md`](multiplayer.md), [`victory-defeat-screens.md`](victory-defeat-screens.md)). A room is decided by its mode, never by wins.

The rules are not kept between games. They start from the ghost piece off, and four wins for a game, each time a setup page opens from the menu, as its mode and password do: they belong to the game being hosted, and are no setting of the player's. A host who wants them sets them.

**Every joiner is shown them before it plays.** The confirm screen lists them, whichever way the joiner found the host: `game rules:`, and under it, for a game, the ghost piece while it is on and always the wins, `ghost | wins 4`; for a room, the ghost piece alone, `ghost on` or `ghost off`, and under that the room's mode and count, `series 3 of 8`, `knockout 3 of 8` or `endless 3 of 8`. A host's announce carries them too, so the search screen reads `ghost on` or `ghost off` under the found host's port, and under that a game's `wins` and its number, or in their place a room's count, `room 3 of 8`.

### The cursor shows where the next click lands

An entered field or number first held the cursor where it was until a click: *"The number thing, while activated, prevents the other menu options from taking the cursor under the mouse"*, and the same for the text boxes. Letting the mouse leave the entry when it moved was wrong too: *"the cursor doesn't DEACTIVE THE BOX WHEN IT MOVES, it SHOWS YOU WHERE YOUR NEXT CLICK WILL LAND AND ACTIVATE, which IF OUTSIDE, will deactivate entry"*. So moving the mouse never leaves what is entered — it goes on taking the keys — and the cursor is drawn on the row under the mouse; a click on the entry stays in it, and a click anywhere else leaves it and acts where it landed. An entry's arrows can stand on the next row's line, and over them the cursor stays on the entry's own row. The palette editor and the name screen work the same way.

### Both players confirm before the game starts

A connection does not start a game by itself: *"The connect screens currently jump RIGHT INTO a game, when that's not the best UX. On the host side, when a connection comes in, the host should see an alert that they have to approve, and the joiner gets a notice as well that says they've joined ____, with ____ rules, and they also confirm."*

The words are the request's: *"____ wants to join"* for the host; *"Host ________ Connnected" "Game rules: Ghost | etc"* for the joiner; *"A accept B deny"* under each; *"and while the guest is waiting for the host to approve (host hasn't accepted the connection yet), another screen will say "Awaiting approval from host _______""*.

- **The host answers first, then the joiner.** Both notices at once was rejected: it would have a joiner read and accept the rules of a game its host then refused.
- **A accepts and B denies, on both screens, and nothing else does.** B on the joiner's waiting screen gives the dial up.
- **A no sends the other player back, not out.** A denied joiner returns to the screen it dialed from, reading `host declined`, with its fields as they were. A host whose joiner says no goes on waiting for the next. So does either when the other simply goes.
- **A search leaves alone an open host that either side has turned down.** It dials an open host the moment it hears one, and a waiting host is heard every half second, so a host that had just said no would be asked again at once. Opening the search again gives the host another chance.
- **A host takes a joiner only while it waits for one.** It goes on listening after a match, when no screen would show its player who is asking, so a joiner that dials then reads `host is busy`.
- **Each joiner gives its own yes.** One that accepts and then drops has not accepted for the next.
- **A no is not a dropped link.** The statistics count the other copy leaving only once both players have accepted.
- **The joiner is shown the host as the search shows one**, its address and then its port, under the heading of the screen it came from.
- **The host sees the joiner's username.** Two-player Start asks for one before the connection menu opens, so a joiner has one. The line for one without is *"A player (IP address) wants to join"*, the address telling one such joiner from another; the engine does not name a copy that dials in, so it reads `a player wants to join`. Having the joiner say its own address was the alternative: over the internet that is not the address the host sees, and it is only the joiner's word for who is asking.
- **Each sees the other's card while they decide**, under the words on all three screens, the joiner's waiting screen among them: the other player's icon, name, all-time score and won-lost record. What is on it, and why, is [`player-profile.md`](player-profile.md#a-card-says-who-the-other-player-is)'s.

### The host clocks the handshake, and nobody goes back to the title

On the cartridge, whoever presses Start on two players first clocks the handshake and is Mario. Over a network nobody can be asked to return to the title screen and press again: *"we can't go back to the title screen and expect them to press a button again, that looks like broken"*. The host's Start hosting was the first press, so the host clocks the handshake when the joiner accepts the game, and both copies go straight to the music screen. Who is Mario was never a separate question — *"Who is the host in the cartridge?"* — the first press decides, as it does on the cartridge.

### Every wait shows its dots

*"there's progress animation from the period dots, so like "Awaiting approval from host ____ ..." and those dots animate, like . then .. then ... then . then .. then ..., and that loading paradigm is the same for teh Searching screen, so it's "Searching." "Searching.." "Searching..." so we always follow the Apple HIG of always providing feedback, so there's no mystery work"*. So every wait carries them — the search, the joiner waiting for the host's answer, the host waiting for a joiner, and the host waiting for the joiner's answer. The words are centered without their dots, so they stay still while the dots grow.

### One field for the pad and the keyboard

*"I want it to be able to let you use the controller but *also* use the keyboard, like you can enter part of it as the controller then start typing and it's seamless"*. So the address and the password are one field each, written by both: the pad turns the picked place's wheel and moves the pick, and the keyboard's typed text lands at the pick and moves it on. There is no mode to switch. A typed letter is written in lowercase — the font draws capitals, host names are case-insensitive, and a password is compared in lowercase on both copies. The same field names a saved rotation in the rotation editor ([`palette-rotation.md`](palette-rotation.md)).

A field is entered, not landed on: *"the text input fields shouldn't automatically activate because you've selected them with up / down. You should have to activate it with a confirm press or a click"*. So a field's row is a row like any other — Up and Down walk past it, and the keyboard's keys act as buttons there — until A or a click enters the field. An entered field takes the pad and the keyboard as below, and leaving it keeps the cursor on its row, so B there then leaves the screen as from any other row. The rotation editor's name screen and the username screen are a field and nothing else, and open into it.

An entered field takes the buttons its own way: *"up/down do the wheel, A/Right forward B/Left backward, Select moves between the fields"*. While a field is entered the keyboard's lettered keys type rather than act, and Select's key is Backspace, so the keyboard needed a key of its own for moving between rows: *"yes, tab for keyboard"*, as an action of its own rather than a second key for Select — *"use the Actions system the engine provides to define a field move action just for that, and assign it to tab and the same button as select"*. Select's key does not carry it, so a Backspace on a row with nothing entered does nothing. Three presses leave a field, keeping the cursor on its row: B with nowhere further back to go, Backspace with nothing left to delete, and Escape from anywhere in it: *"the escape key needs to back out of text entry as well"*. A Backspace held through an emptied field stops there: entered again at once, the field drops it until it is let go. The keyboard is why all three are needed: B's key types a letter in a field, so a player in the host's password with no pad had only Tab to leave by.

Each empty place shows an underscore, so the field's length shows before anything is typed. The first request was for *"those underlines like the name entry does for high score"*, then *"honestly would *really* prefer underscores instead though"*, and of the line first tried — the title screen's underline, which inks its cell's whole width — *"there needs to be a space between each one, you know, like an UNDERSCORE actually does"*. So the underscore is a glyph of its own in the port's extras sheet, beside the asterisk and the colon: the place's bottom row, inked short of both edges, in the same ink as the letters.

The address takes forty places, three lines of sixteen. A field keeps the same margins the rest of the screen's words keep — *"everything else gets nice margins"* — so a line is sixteen places from x 16, not the screen's whole width. The font has no brackets, so a v6 literal — written `[::1]:7654` — cannot be typed; a v4 address or a host name can.

### The local network, and across it

Search hears a host's announce: twenty bytes of the game's own — the port, whether it wants a password, and its rules, the wins among them — sent every half second by a host waiting for a joiner to every network's broadcast address and to its own machine. A searcher binds a port both copies know; the host sends from a port the operating system picks, so a host and a searcher on one machine never contend, and the announce to the machine's own address reaches a search running beside the host — two copies on one machine work for trying it out.

Across the internet, Direct dials the host's public address, and the host's router has to forward the port the waiting screen shows — the one the host typed on Host Game, when it typed one. *"That's fine, not unexpected either, and is pretty standard."* A server that hosts games with no player's copy running, so nobody needs a forward, is a later piece of the same work.

### Pairing: open, or a password

A joiner that has dialed sends its password and the game's wire version. The host refuses a joiner whose version differs first — two copies whose messages differ cannot play — then any joiner while it is busy with another or is not waiting for one, then, only when it wants one, a joiner whose password is not its own. An open host lets a joiner through whatever it sends. A refused joiner sees why — `wrong password`, `different version` or `host is busy` — and can change its fields and try again. One let through waits for the host's player.

The password decides which joiner reaches the host's player. It crosses the network as typed and the waiting screen shows it, so it keeps nothing secret, and is not meant to.

### The menu starts from a closed link

A host goes on listening after its joiner leaves, and while it listens it cannot join anyone. So opening the connection menu gives up whatever an earlier match left, and a player who hosted the last match can join the next one.

### Waiting on the network

A dial waits inside the frame for at most a second. A search dials an open host the moment it hears it, and a host that does not answer is tried again less and less often — the engine's growing wait, seeded so two copies retry apart. Direct dials once per press, because a failed dial there usually means a mistyped address.

### The status words

The status lines are the engine's networking example's words where none were given — `searching`, `linked`, `waiting`, `no answer` and the rest — and `host declined` beside them, each in one place in the layout, to be kept or changed when they are seen on screen.

## Implementation details

| What | Where |
|---|---|
| The ten states | `CONNECT_MENU` (`$63`), `CONNECT_DIRECT` (`$64`), `CONNECT_SEARCH` (`$65`), `HOST_SETUP` (`$66`), `HOST_WAITING` (`$67`), `GAME_RULES` (`$68`), `HOST_APPROVAL` (`$69`), `JOIN_WAITING` (`$6A`), `JOIN_CONFIRM` (`$6B`), `HOST_ROOM_SETUP` (`$72`) in `include/kirpich/game_state.h` |
| The screens' state | `ConnectState`, `src/render/screens/connect/connect_state.h`, a member of `GameContext` |
| The logic and the network wiring | `src/render/screens/connect/connect.{h,cpp}` — `openConnectMenu`, `connectFieldFocused`, the nine handlers (`hostSetup` draws both setup pages), `ConnectWiring`, `installConnectScreens` |
| The pictures, every word and position | `src/render/screens/connect/screen.{h,cpp}`, `layout.h`, and the components `MenuRows` and `StatusLine`; the notices' lines, `NoticeLines`, and the card, `PlayerCard` in a `BoxBorder` (`src/render/components/`) |
| The two confirmations | `hostApproval`, `joinWaiting` and `joinConfirm` (`connect.cpp`); the joiner asking, the host dialed and each side's answer in `ConnectState`; `LinkTransport::approve`, `decline` and `confirm`, and the CONFIRM message |
| What a search passes over | `ConnectState::passedOver`, `passOverFound` in `connect.cpp` |
| The dots | `statusWaits` and `waitDots` in `layout.h` |
| The rules a host sets | `GameRules` (`src/state/game_rules.h`); `HostSetupRow::RULES`, `GameRulesRow`, `ConnectState::rules`, `ConnectState::wins` and `kRoomDefaultWins` (`connect_state.h`); `gameRulesRowShown` and `gameRulesRowSelectable` (`connect.h`); `openGameRules`, `gameRules` and `startHosting` (`connect.cpp`); `gameRulesPicture` (`screen.cpp`); `gameRulesRowY`, `winsEntry` and `kLastRowY` (`layout.h`) |
| The text field | `src/systems/text_field.{h,cpp}` — `TextField`, `textFieldFrame`; `src/render/components/text_field.{h,cpp}`, its picture; `fieldAt` in `layout.h` |
| The host's port | `HostSetupRow::PORT`, `ConnectState::port`, `kPortLimit` (5) and `kHighestPort` (`connect_state.h`); `startHosting` (`connect.cpp`); `portEntry` and `kPortRowY` (`layout.h`) |
| Host Room's page | `ConnectState::hostingRoom` and `maxPlayers`, `kMaxPlayersPlaces` (`connect_state.h`); `openHostSetup(game, room)` (`connect.cpp`); `hostRowY`, `kRoomRowPitch` (12), `maxPlayersEntry` and `kMaxPlayersEntryX` (128) (`layout.h`) |
| The numbers | `src/systems/number_entry.{h,cpp}` — `NumberEntry`, `numberEntryFrame`, `clickNumberEntry`; `src/render/components/number_entry.{h,cpp}`, its picture; the row calls `enterEntryRow`, `clickEntryRow`, `clickEnteredEntry` in `src/systems/field_row.{h,cpp}`; where the cursor is drawn while something is entered, `pointAtRow`'s `pointed` and `drawnRow` |
| The typed text's way into the frame | `JoypadState::typed` (`src/systems/input.h`), `GameStateDispatcher::tick`'s third argument, `textFieldFocused` (`src/systems/text_input.h`) |
| The field move | `Action::NextField` (`include/kirpich/action.h`), on Tab (`kNextFieldKey`, `src/state/controls.h`) and a controller's Select button |
| Backing out of a field | `Action::LeaveField`, on Escape (`kCancelKey`); `TextFieldResult::BACKED_OUT`, which B and Backspace answer too |
| The announce | `src/systems/link_discovery.{h,cpp}` — port 47629, every 30 ticks, header `KIRPICH2`, twenty bytes; the rules byte and the wins byte after it, read back into `FoundHost::rules`, and the room's mode, count and maximum, all zero for a game, into `FoundHost::room` |
| Listening, dialing and the pairing | `LinkTransport::host(port)` — the port asked for, or the system's pick for 0 — `dial`, `reopen` and `pairingRefusal` in `src/systems/link_transport.{h,cpp}` — the HELLO, WELCOME (which carries the rules), REFUSED and PROFILE (which carries the player) messages, wire version 13, a one-second dial |
| The host's wiring | `src/main.cpp` |
| Tests | `tests/test_connect_screens.cpp`, `tests/test_text_field.cpp`, `tests/test_number_entry.cpp`, `tests/test_link_discovery.cpp`, `tests/test_player_card.cpp`, the pairing cases in `tests/test_link_transport.cpp` |

No test opens a socket. Listening and dialing over TCP, the announce on a real network, two machines, and the Windows firewall prompt the first listen and the first search raise are checked by hand on each platform: a search on a local network, a direct link by address (two copies on one machine through `127.0.0.1` and the port the waiting screen shows), a game hosted on a port typed on Host Game and dialed by it, a game hosted to one, four and seven wins, every field walked past with Up and Down and entered by A and by a click, a host that wants a password given a wrong and then a right one, a host's rules on the search and confirm screens, the notice a player with no username sees first, the alert's words and the card on each of the three notices, for a player with an icon and one without, each side denying the other, each side backing out or closing while the other waits, a network pulled mid-round, a soft reset mid-round, and the words and places on every connect screen.

## Open questions / future work

- **An unnamed joiner's address on the host's approval screen**, after `a player`, once the engine names the address a joiner connected from.
- **More rules** on the Game Rules page, each standing only on the pages it applies to.
- **A server application** that hosts games with no player's copy running, so no player needs a port forward; tournaments on top of it.
- **The status words**, to be kept or changed once seen on screen.
- **Windows' firewall prompt** on the first listen and the first search.
