# Rooms

**Date:** 2026-12-19
**Status:** Complete

## Concept

A room is one copy of the game hosting several players at once: *"we need Host Room to be where you can have multiples in that queue, and then we need a Host Game one that's just for a single other player to join"*. Players join the host's copy and wait their turn in a first-come-first-served queue; two of them play a match, and the winner stays on to face the next challenger. Every match crosses through the host's copy, whoever is playing, so nobody but the host needs a way in from the internet. It is the first step of a larger aim: *"I'm kinda turning this into a whole multiplayer experience eventually"*.

It is reached from **Room**, the second row under **Host** on the connection menu, which opens Host Room's page ([`connecting.md`](connecting.md#the-menu-three-groups-and-rows-for-later)). It rests on the [player profile](player-profile.md): *"the room stuff is going to require functionality where each Kirpich player creates a profile in their game, and their stats come across and can be shown in the rooms in another UI that shows player profiles"*.

What a room is made of: what it stands on, which Host Game uses alone — the **Wins** rule, the number entry every number in the game is entered through, and the two-player record that crosses with a player's profile — Host Room's page with its **Game Rules** page, and the room itself in its three modes — **Series**, **Knockout** and **Endless** — with the queue, the lobby and the page above it holding where the room can be reached, every match crossing through the host, the end-of-match screens, **Room Updates**, the tie-breaker's screen and the host's choice when a Series or a Knockout ends. A seated player who is not playing watches the match's play field, and **Select** opens the **Room** menu: every player's card, and their profile from it. The host's form of the menu removes a player and ends an Endless room, and the host reaches it from its own paused round too. Before every two-player round, a Host Game's as well, both copies count down **Get Ready** inside both fields. In Host Game the end-of-match screen is the rematch screen. How a room works in code is [`../engine/rooms.md`](../engine/rooms.md).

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

Taking Wins off the room's screens moved the rules to a page of their own: *"I think it's better to have the game's RULES on their own page, like have Game Options turn into Game Rules, and consolidate the ghost stuff with the specific rule sets each game has, and only show what's relevat"*, and starting to host moved there with them, the setup page's last row reading **Set Game Rules** ([`connecting.md`](connecting.md#game-rules-a-page-of-their-own-where-hosting-starts), where the whole exchange is recorded). So Host Room's page is six lines: **Mode**, **Password** and its field, **Port** and **Max Players** a line apart, and **Set Game Rules** at the bottom. Its Game Rules page is **Ghost** and **Mode** — **Series** with **Games** under it, **Knockout**, or **Endless** — and **Start Hosting**, which opens the room's lobby.

### The two-player record crosses with the profile

A room will show who is in it, and the profile is what it shows. The card two connecting players see gained the record: *"a Win/Lose ratio in the cards now, if it fits"*, and *"won-lost is better. Win rate has no actual meaning"*. The Profile screen gained three pages, **Single Player**, **All-Time** and **Multiplayer**, and a player can keep their one-player figures from others with **Hide My 1P Stats**. All of it is [`player-profile.md`](player-profile.md#three-pages-single-player-all-time-multiplayer)'s.

### The host plays the first seat, and starts the first match

*"Host plays first seat."* The host is first in the queue and plays the first match against the first player to join. The host starts that match from the lobby, with Start, when it is ready, so friends can gather first: *"host starts from the lobby"*. After it, the host starts each match from the lobby or the end-of-match screen. The first of the two players in the queue is the master and clocks the handshake, and is drawn with Mario's face; everyone behind is drawn with Luigi's.

### Arrivals wait; a full room refuses

*"Alert waits, and search screen tells count, yes."* A player who dials a room while a match is on waits in line with no answer, and the host's alert comes up between matches — on the lobby, the end-of-match screen or Room Updates — one joiner at a time. A joiner is seated when it accepts the room on its confirm screen, which shows the room's mode and count, `endless 3 of 8`. A room with every seat taken, or promised to joiners already let in, refuses the next with **Room Is Full**, before its password is read.

### The Endless queue, through the host

The room built is **Endless**: the winner stays first and the loser goes to the back of the queue, and the next match is the winner against the first player waiting. Every match crosses through the host's copy, as the owner set it from the start: when the host plays, the match runs between the host and its opponent; when two joiners play, the host passes every message of their match from one to the other, unchanged and in order, and plays no part in it. While two joiners play, the host's lobby reads **B Close** alone.

### Three modes: Series, Knockout and Endless

A room is decided by its mode: *"Room / Knockout / Series / Endless"* — the room, and its three modes. The Game Rules page's **Mode** row steps through them in the owner's order, *"The order should be series, knockout, then endless"*, *"OPENING AT SERIES"*. A **Series** has **Games** under it, from 2 to 99, opening at 2. Left and Right step the mode, stopping at either end, a click on one of its arrows steps it that way, and a click on its words cycles it, from Endless back to Series — the row is the shared selector, after the owner found the first one would not take the mouse: *"THE GOD DAMN MODE THING IN HOST ROOM IS YOUR FUCKING SELECTOR BASE. IT SUPPORTS HOWEVER GOD DAMN MANY ITEMS YOU WANT, AND WHEN YU CLICK ON IT, IT CYCLES THROUGH"*. The lobby and the joiner's confirm screen name the mode with the count — **Series 3 Of 8**, **Knockout 3 Of 8**, **Endless 3 Of 8** — and the search screen reads **Room 3 Of 8**.

**A Series is won in the room.** It plays its games, and the player who won the most of them wins it: *"1. Player with most matches 2. Host chooses what happens next"*. The count is the room's own: *"the "most wins wins the room after the set number of games" means the wins in THAT ROOM and not the player's W-L ratio overall"*. Each player's series wins and losses count from zero when the series starts; the won-lost record on their card and profile plays no part, and a player with the better record and fewer wins in the series does not win it. A match a player leaves mid-way is a game played and the other player's win.

**A tied Series goes to a tie-breaker**, announced by a screen of its own: *"tie breaker round, special screen annoiunces it"*. The tied players move to the front of the queue and the first two play; the screen reads **The Series Is Tied!** and **Tie Breaker** over the two players' rows, each with their wins and losses in the series, and the host starts the match with **Start Begin** while everyone else waits. The tie-breaker is not one of the games. Its loser is out of the tie, and with three or more tied its winner meets the next, until one is left.

**A Knockout's loser is eliminated.** Their end-of-match screen reads **You Have Been Eliminated**: *"or "You will return to the back of the queue" or "You have been eliminated""*. They stay seated and watch, and are never paired again. A player who joins after the first match has started waits out of play until the host plays again: asked, the owner chose that over joining the knockout — *"I want 1, but this functionality of joining mid-game isn't currently implemented"*. The last player left in play wins.

**When a Series or a Knockout ends, the host chooses.** Every copy sees who won — **<Name> Wins The Series!** or **<Name> Is The Last One Standing!** — and the host picks **Play Again**, which puts every player back in the order they arrived with the scores cleared and everyone in the lobby, or **Close Room**; every other player's screen reads **Waiting For The Host**. From the end-of-match screen any press goes on to the tie-breaker or the choice; no match starts there and the lobby is not reached until the room plays again.

**Endless** keeps no score and never ends.

### Get Ready before every round

Before every two-player round, in a Host Game and a room alike, both copies count down **Get Ready** over 3, 2 and 1, and the round begins: *"when a game starts, there needs to be a new screen that counts down from like 3, so the two players can be prepared"*, *"This goes for *all* games. Since it's not in person, we have to do stuff like this"*. It was first built as a screen of its own, the words centered on a blank page, at a second a step and with **Go!** after the 1; then *"instead of waiting 1 second for each number to pass, make it 500ms"*.

**The countdown is drawn inside the fields.** Deciding what a watcher sees of it, the owner moved it for everyone: *"the spectator sees the numerical countdown on the two fields they'd be seeing in the spectating thing. In fact, I want to see how this will look, and then we can make *that* the actual way the participants see the countdown too. So the text will go inside each side's field, like how the pause text is inserted in the single player game"*. Two forms were drawn; the owner chose the pause message's shape, *"B"*: **Get** and **Ready** each over a dotted rule, and the count under them, in both fields of the two-player picture. The round's screen is laid first, so the count stands over the round's own backdrop with the fields still empty, and each copy's field crosses to the other while it counts. Over the built form: *"ok so we can get rid of the "go""*. So it is 3, 2 and 1, half a second each, a second and a half in all, and the pieces fall after the 1. No press acts on it, and the pause cannot be taken during it. Each copy draws its own count in both fields; a watcher draws the master's.

### The lobby

The lobby, approved in the rows form, is the heading, the room's mode and count against its maximum, the rules its matches are played by, and the roster: a row a player, in queue order — their picture, their name and their won-lost record — with an arrow at the standing winner's row and arrows to scroll when more than four are seated. The host's heading reads **Hosting Room** and a joiner's **Room**, and the host's lobby offers **Start Begin  B Close** but only **B Close** while a match is being played. In the owner's hand check: *"the Host's thing needs to say "Hosting Room" instead of Room, AND it needs to *not* show "Start Begin" after the game has started, because teh host is sitting on the Room list screen right now and it says "Start Begin" at the bottom, when the Host is just "spectating""*.

**Leaving asks first.** *"There needs to be a confirmation for leaving / right clicking / back buttoning out of a room, because it's too easy to do accidentally."* Every way out of the lobby — B, the right button, the back arrow, a click on B — asks **Close / The Room** on the host's and **Leave / The Room** on a joiner's, opening on No. The host closing the room hangs up on everyone in it ([The room closed by its host](#the-room-closed-by-its-host)).

**Select opens the Room menu** from the lobby, the host's and a joiner's alike ([The Room menu](#the-room-menu)).

**The lobby is in the match's picture.** The lobby, the Room menu and another player's profile are centered in two-player play's wider picture, as the end-of-match screens are, so the window keeps its size between the lobby and a match: *"2P mode needs to have a fixed viewport size, it's really annoying how it keeps changing like this"* ([`multiplayer.md`](multiplayer.md#the-opponents-field-in-a-wider-picture)).

**The page above the host's lobby.** Hosting a room, the host had nowhere to read what the joiners need: *"the "Host ROom" waiting page on the host side ... doesn't show you what the connection info is, needs an up arrow and a second page"*. Drawn and approved (*"yep that's all good"*), the host's lobby has a page above the roster holding the address, the port and the password as Host Game's waiting screen shows them, drawn by the same lines. Up from the roster's top, or a click on the page arrow, goes to it; Down, or the arrow under it, comes back. The page arrow stands above the heading: *"up arrow is in the wrong spot dude. It goes ABOVE the page header, like EVERYWHERE ELSE"*. The roster keeps its own arrows for scrolling when it overflows: *"the arrow you've placed above the user list is actualy something that should appear though, like up and down arrows for that list to scroll through it when it overflows"*.

**A room shows no wins** on the lobby, the search screen or the confirm screen: a room has none.

### The end-of-match screens

One screen per role, with the card on the winner's: *"it'll say "You won!" or "You lost!" and then "the next challenger" and shows the user card, or "You will return to the back of the queue""*, then, over a first summary that had put the card on a notice of its own: *"THE FUCKING WIN AND LOSE SCREENS ARE TWO DIFFERENT SCREENS, YES, BUT THE FUCKING CARD GOES ON THAT FUCKING SCREEN"*. The winner's reads **You Won!** and **The Next Challenger** over that player's card. The loser's reads **You Lost!** and **You Will Return To The Back Of The Queue**. A player who watched the match reads **<Winner> Has Defeated <Loser>!** — *"So it'll be like "Player has defeated Player2!" "Next challenger": Player3 card"* — and **Next Challenger** over the card. Nobody waiting, the words and the card are left off. The host starts the next match from here with Start (**Start Next Match**); B goes back to the lobby, where the host can close the room — without it, a host left alone in a room had no way out: *"if everyone but the host leaves, the host is stuck in a loop they cannot leave"*.

**In Host Game the same screen is the rematch screen**: *"the screen to play the next opponent can be reused as a rematch / replay screen"*. The same opponent is the next challenger, and the host presses Start for the next match, which begins from the height screen with the tallies cleared.

**The records keep up.** In the hand check: *"these games aren't affecting the Won-Lost stats AT ALL"*. Each player's own copy recorded every match; the room's queue and cards showed the records players brought when they arrived. Now the room counts every match in its two players' records, a match left mid-way as neither won nor lost, and a Host Game's card counts each match in the other player's, so every record shown keeps up.

### Room Updates, first after a match

Who has left is told after a match, not during it: *"an announcement is made to everyone *after* the game has ended, as part of the end round notices ... "SoreLoser has left the room""*, on a page of its own: *"the "has left the room" notifications is its own page captioned "Room Info""*, then *"or maybe "Room Updates""*. When the winner, the host, saw nothing of a player who left (*"the winner didn't get the "___ has left" notification"*), the owner ruled: *"show room updates first after the match"*. So when anyone has left since the last match ended, **Room Updates** comes up by itself as a match ends, before the end-of-match screen, for every player and watcher alike, once; any press or click moves on. It starts no match — the owner, when it first did: *"why the hell do you think the flow has exceptions"* — and the end-of-match screen does not return to it.

### A player who leaves mid-match loses it

A player who leaves in the middle of a match ends it, and the other player wins, goes to their end-of-match screen as the winner and stays first in the queue. The match is recorded on the remaining player's copy as abandoned, not won.

### Watching: the play field only

A seated player who is not playing watches the match: *"waiting players see the playing screens, with the winner on the left and the challenger on the right, and they can press pause to open up their own menu, and pressing select in spectator mode shows the Room menu, which will let you scroll through a list of cards for the people in the room, and when you press A / Click on one, you can view their profile."* That covers everyone seated and not playing: the players waiting their turn, a Knockout's eliminated players, and the host while two joiners play — *"the Host is just "spectating""*.

The watched picture is the two-player one, the standing player's screen at the left and the challenger's field at the right, as the standing player sees the round. It was first built to show the standing player's whole screen through the match; over the music and height screens the owner said *"Nope. This is what the spectator sees when the two players are selecting their shit"*, and over the victory screen *"You spectate ONLY. THE. PLAY FIELD."* Asked what a watcher sees while no round is up: *"no music, no height, but the result screen yes, but only the winner's celebration screen. And A yes"* — form A being that the watcher stays on the room screen it is on until the round appears. So a watcher sees the round, the countdown inside both fields included, and then the winner's victory screen, whichever player won, and never the music screen, the height screen or the loser's defeat screen. After the round, the final board stands until the match ends; the match's end then brings the end-of-match screens as it does on the lobby.

A player seated while a match is being played goes to the match where it stands, once the round reaches it.

**Start opens the watcher's own settings** over the match, which goes on underneath; leaving them returns to it. **Select opens the Room menu.** Nothing else acts on a watched match — no B, no back arrow, no click: a watched round is a round, and the mouse never takes one.

### The glasses, and the challenger's portrait

*"when you're a spectator, we're gonna need to figure out an indicator. The best place for it, I feel, is in the bar in the center of the screen"*, and *"the bar in the center is basically your hud that's usually on the right side, with your portrait, and the piece. The spectator icon can go there. In fact, we don't get to see "next piece" when spectating, instead, that spot holds the portrait of the challenger"*. Two marks were drawn, a pair of glasses and an eye; the owner chose *"glasses"*. So the bar between the two fields shows a pair of glasses where PAUSE would be written, giving way to PAUSE while the round is paused, and the next-piece box holds the challenger's picture — their own icon, or Luigi's face for a player who has not drawn one — with no next piece. The standing player's own icon is in the face box above, as on their own copy.

### The Room menu

**Select**, on a watched match or the lobby, opens the **Room** menu: every seated player's card, two to a screen, in queue order, with the standing winner's arrow beside theirs. Up and Down move between them, the view following, with arrows to scroll when there are more than two; the cursor's card is framed by the corners the icon library's cursor uses. The mouse moving onto a card puts the cursor on it, and a click acts as A. A on another player's card opens their profile — the Profile screen's pages, with no edit row ([`player-profile.md`](player-profile.md)) — and B there comes back to the menu. B, the right button or the back arrow leaves the menu for where it was opened. Opened from a watched match the menu stays up while the match goes on; opened from the lobby it gives way to the watched match once its round arrives, as the lobby does.

### The host's form of the menu

*"we need to have a host version of that player list UI for the room. Like right now there's the plan for the player list -- that same list needs to have expanded functionality only for the host, so they can remove people, and also decide the game has ended if it's endless, so a winner is declared, etc"*. On the host's copy, A on a card opens the card's menu, **View Profile** and **Remove Player** (View Profile alone on the host's own card), and Start opens the room's own menu, **End Game** and **Close Room**; the presses read **Start Menu  B Back**. The first drawing had **Declare Winner** on the card's menu; the owner struck it: *""Declare Winner" doesn't make sense. The host needs a menu that allows them to declare the game concluded"*, and approved the redrawn menus, *"yes"*.

**Remove Player** asks **Remove <Name> / From The Room?**, and on yes the player leaves the room as a leaving player does: a match they were playing ends with the other player the winner, and their name is told among the departures after the next match. The removed player sees a notice of their own: *"when a player is removed by the host, they need to have a screen that says "You have been removed by the host""*. Two forms were drawn; the owner chose *"A"*: **You Have Been / Removed By / The Host** around the warning icon, the dropped-link notice's sibling, which Confirm or Start leaves for the title screen. It is not counted as a dropped link.

**Close Room** asks as the lobby does, and closes the room on yes.

### Ending an Endless room

An Endless room never ends by itself, so its host ends it with **End Game**, offered in an Endless room alone, once a match has been won. Between matches it asks **End The Game? / <Name> Has Won**, the standing winner's name, and on yes the room is over with the standing winner its winner: every copy goes to the choice screen as at a Series' end, where the host picks **Play Again** or **Close Room**.

During a match it does not end the room at once: *"You can signal "this is the last game" with that "End Game" thing and then the game concludes, but no suddenly ending the contest like that"*. It asks **End The Game / After This Match?** — *"Yes"* — and on yes the match being played is marked the room's last. The row then reads **Cancel End Game**, which takes the mark back at once: *"the menu item that announces the close should change to "Cancel End Game""*. Nobody else is told during the match: *"There's really no room for this unless we change the notification system to also have a ticker mid-game, but I don't want to feature creep here. record possibility, but for now, no one is alerted. They find out when the game ends. Like the notification batch can say it "The host has ended the game early" then the winner."* When the marked match ends, or a player leaves it, the room is over with that match's winner its winner. An Endless room's choice screen reads **The Host Has Ended The Game Early** and then **<Name> Has Won!**, whichever way the host ended it (*"yep, that sounds good"*).

### The Room menu from the host's pause

The host plays too, and needs the menu while it does: *"the host should be able to open the room menu during the pause menu by pressing select, so on the host's screen when they pause the game at any time during gameplay they are involved in, they get the pause menu that also says "Select Room"."* Two forms were drawn; the owner chose *"B."*: on the host's copy a paused round it plays shows **Hit Select** over **Room** at the foot of the field, under **Hit A** / **Settings**, whoever paused; a joiner's pause is unchanged. Select there opens the Room menu over the paused round, centered in the two-player picture as the settings over a round are, and B returns to the round, still paused — *"Correct."* If the other player ends the pause, the menu comes down and the round goes on.

Over the host's own match the menu is smaller: *"no remove player, no close room, only "End Game" in the middle of a game as the host"*. Each card's menu holds **View Profile** alone, and the room's own menu **End Game** alone, in an Endless room only (*"Endless only"*); in a Series or a Knockout Start does nothing there.

### The room closed by its host

A member whose host closed the room read **Connection Dropped**, the same as a lost connection. The owner: *"when the host closes the room, the "Connection dropped" screen should say "Host Ended Game""*, then *"what about "Game Ended \n By Host""*. So closing the room — **Close Room** on the choice screen or the Room menu, or closing from the lobby — tells every member first, and their notice reads **Game Ended / By Host**, not counted as a dropped link. A lost connection, and the host quitting, resetting or closing the game, still read **Connection Dropped**.

## Implementation details

| What | Where |
|---|---|
| The rule | `GameRules::wins`, `kDefaultWins` 4, `kWinsLow` 1, `kWinsHigh` 255 (`src/state/game_rules.h`) |
| When a match is won | `winningTally` (5 at four wins, the number otherwise) and `matchWon` (`src/systems/two_player_round.h`), read by the result screens (`src/systems/two_player_victory.cpp`) and the records (`recordMatchEnd`, `src/systems/stats.cpp`) |
| The strip past four | `resultStamps` (`src/systems/two_player_names.{h,cpp}`) and `ResultTallies` (`src/render/two_player_names.{h,cpp}`) |
| The Wins row | `GameRulesRow::WINS` and `ConnectState::wins` (`src/render/screens/connect/connect_state.h`); `gameRulesRowShown` (`connect.h`), on Host Game's page alone; `kWinsLabel`, `gameRulesRowY` and `winsEntry` (`layout.h`) |
| A room's rules | `kRoomDefaultWins` (`connect_state.h`); `GameRulesRow::MODE` and `GAMES`, `ConnectState::roomKind` and `games`, `gameRulesRowShown` and `gameRulesRowSelectable` (`connect.h`); `gameRulesPicture` (`screen.cpp`); the mode's row, the shared `Selector` (`src/render/components/selector.h`, `src/systems/selector.h`) |
| The modes | `RoomKind`, `kRoomModeOrder`, `RoomPhase`, `RoomSeatStanding` (`src/state/room_state.h`); `Room::settleSeries`, `settleKnockout`, `restart`, `tiedSeats`, `winner`, `kGamesLow`/`kGamesHigh`/`kGamesDefault` (`src/systems/room/room.{h,cpp}`); `LinkTransport::restartRoom`; their words, `roomKindWord` (`src/render/screens/connect/room_lines.cpp`) |
| Host Room's page | `HOST_ROOM_SETUP` (`include/kirpich/game_state.h`); `ConnectState::hostingRoom` and `maxPlayers`; `hostRowY` and `maxPlayersEntry` (`layout.h`); `ConnectWiring::hostRoom` (`connect.h`) |
| The search and confirm lines | `kFoundWinsY` (`src/render/screens/connect/layout.h`); the rules line in `src/render/screens/connect/screen.cpp` |
| The wire | `RulesFrame::wins`, `WelcomeFrame::wins`, `kLinkWireVersion` 13 (`src/systems/link_transport.{h,cpp}`); `Announce`, `kAnnounceSize` 20, `KIRPICH2` (`src/systems/link_discovery.{h,cpp}`) |
| The number entry | `src/systems/number_entry.{h,cpp}` — `NumberEntry`, `numberEntryFrame`, `typeIntoNumberEntry`, `clickNumberEntry`; its picture `src/render/components/number_entry.{h,cpp}`; a number among a screen's rows, `src/systems/field_row.{h,cpp}` |
| The room | `Room` (`src/systems/room/room.{h,cpp}`): the seats, the queue, a match's start and end, departures; `RoomState` (`src/state/room_state.h`), the room as each copy's screens read it |
| Serving a room | `LinkTransport::serveRoom`, `holdOpen`, `startRoomMatch`, `reportResult`, and the room's messages (`src/systems/link_transport.{h,cpp}`) |
| The lobby, the end-of-match screen, Room Updates, the tie-breaker and the choice | `src/render/screens/room/` — `ROOM_LOBBY`, `ROOM_RESULT`, `ROOM_UPDATES`, `ROOM_TIE_BREAK`, `ROOM_CHOICE` (`include/kirpich/game_state.h`); the tied players' rows, `TieBreakRows` (`roster.{h,cpp}`); the room's lines on every screen, `src/render/screens/connect/room_lines.{h,cpp}` |
| The page above the host's lobby | `RoomScreenState::connectionShown` (`src/render/screens/room/room_screen_state.h`); its lines, shared with Host Game's waiting screen, `ConnectionInfo` (`src/render/screens/connect/connection_info.{h,cpp}`) |
| Watching | `SPECTATING` (`include/kirpich/game_state.h`); the screen that crosses, `ScreenFrame` (`src/state/link_state.h`), `screenCrossesThisTick`, `screenFrame`, `celebrationShown`, `onScreenArrived`, `onWatchedFieldArrived`, `watchedMatchShown`, `leaveSettingsForMatch` (`src/systems/spectate.{h,cpp}`); what a copy keeps, `RoomState::watching` and `watched` (`src/state/room_state.h`); the host passing it on, `LinkTransport::feedWatchers`; the handler, `spectate` (`src/render/screens/room/room_screens.{h,cpp}`); the settings over it, `settingsOverSpectating` (`src/systems/picture.{h,cpp}`) |
| The watched picture | `SpectateScreen`, `spectateShown` (`src/render/screens/room/spectate_screen.{h,cpp}`); the relayed cells and objects, `WatchedScreen`, `WatchedObjects`, `watchedSheet` (`src/render/watched.{h,cpp}`); the glasses, `kGlassesArt`, extras cells 41 and 42 (`src/render/glyph_extras.h`) |
| The Room menu | `ROOM_MENU`; `roomMenu`, `openRoomMenu`, `closeRoomMenuOverRound` (`room_screens.{h,cpp}`); `RoomMenuState`, `RoomMenuView`, `RoomMenuAsk`, `RoomCardMenuRow`, `RoomHostMenuRow`, `cardMenuOffersRemove`, `hostMenuOffersEnd`, `hostMenuOffersClose` (`room_screen_state.h`); the cards, `CardList` (`card_list.{h,cpp}`); another player's profile, `ProfileScreenState::viewingSeat` and `openProfileOf` (`src/render/screens/profile/`) |
| Removing a player | `LinkTransport::removeFromRoom`, `LinkMessage::REMOVED`, `RemovedFrame`, `kRemovedByHost`; the removed copy, `removedByHost` (`src/systems/link_notice.{h,cpp}`) and `REMOVED_BY_HOST`; its words, `kRemovedNoticeLines` (`src/render/screens/link_notice/layout.h`) |
| Ending an Endless room | `Room::end`, `markLast`, `lastGame`, `endIfLast` (`src/systems/room/room.{h,cpp}`); `LinkTransport::endRoom`, `markLastGame`; `RoomState::lastGame`; the words, `kCancelEndGame`, `kHostEndedEarly` (`src/render/screens/room/layout.h`) |
| The Room menu from the host's pause | `hostsRoomRound`, `roomMenuOverTwoPlayerRound` (`src/systems/picture.{h,cpp}`); Select in `handleStartSelect` and the pause's line, `stampRoomHint`, `kRoomHintRow` (`src/systems/gameplay.{h,cpp}`); the menu taken down when the pause ends, `twoPlayerPauseBeat` (`src/systems/two_player_round.{h,cpp}`) |
| The room closed by its host | `LinkTransport::stopHosting`, `kRoomClosed`; `roomClosedByHost` (`link_notice.{h,cpp}`); its words, `kRoomClosedNoticeLines` |
| A player whose opponent leaves | `opponentLeftRoom` (`src/systems/link_notice.{h,cpp}`) |
| The records a card shows | `countMatch` (`src/systems/profile_figures.{h,cpp}`) |
| The countdown | `src/render/screens/get_ready/` — `GET_READY`, `GetReadyState`, `getReadyFrame`, `kGetReadyCountTicks` (`get_ready.{h,cpp}`); the words in the fields, `FieldCountdown` and `countdownShown` (`screen.{h,cpp}`), the two fields' places `kOwnFieldX` and `kOtherFieldX` (`layout.h`); the round laid before it, `initTwoPlayerRound` (`src/systems/two_player_setup.{h,cpp}`) |
| The `!` the screens write | `kExclamationArt`, extras cell 40 (`src/render/glyph_extras.h`) |
| Tests | `tests/test_room.cpp`, `tests/test_room_screens.cpp`, `tests/test_room_menu.cpp`, `tests/test_spectating.cpp`, `tests/test_get_ready.cpp`, `tests/test_game_rules.cpp`, `tests/test_number_entry.cpp`, the wins cases in `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp`, `tests/test_two_player_names.cpp`, `tests/test_two_player_pause_screen.cpp`, `tests/test_connect_screens.cpp`, `tests/test_link_transport.cpp`, `tests/test_link_notice.cpp`, `tests/test_profile_screens.cpp` and `tests/test_link_discovery.cpp`; the room harness the transport and watching tests share, `tests/room_test_support.h` |

The guide pages are [`../engine/rooms.md`](../engine/rooms.md) (the room, its modes, its messages, the relay, watching, the Room menu and its screens), [`../engine/two-player.md`](../engine/two-player.md) (the rule, the wire, the announce, the countdown, the pause, the result screens, the end-of-match screen and the notices), [`../engine/player-profile.md`](../engine/player-profile.md) (another player's profile) and [`../engine/input.md`](../engine/input.md) (the number entry).

## Open questions / future work

- **A notice during a match.** Nobody is told while a match plays that the host has marked it the room's last; a ticker of room notices during a match was named as a possibility and not built: *"record possibility, but for now, no one is alerted"*.
- **A host in a menu when a match ends.** From the owner's hand check, logged and not decided: *"if the host is in the middle of a menu while a game concludes, they could remain in that menu and lock the game flow if they are next, until they leave the menu they are on. This is a complex issue I need to understand better myself to explain better, and might not even be a real issue, so log this for later"*. Only the host starts a match, and a joiner a match names is taken off the Room menu, another player's profile and the settings over a watched match when it starts.
- **Rooms without a playing host.** A server application that hosts a room with no game running, and tournaments on top of it, come after rooms.
