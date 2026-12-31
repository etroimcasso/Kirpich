# Features Changelog

Chronological log of feature status transitions, newest first. Entries are not edited after they
are written. `../FEATURES.md` holds current status; this file holds history.

**Format:** `<feature> <old status> → <new status>` with a one-line reason. Glyphs match
`../FEATURES.md`: ⬜ pending · 🟡 in progress · ✅ delivered · 🟫 dropped · ❌ rejected.

---

## 2026-12-30

- **Application icon** 🟡 → 🟡 — on macOS the bundle carries the icon's `.icns` alone, without the asset catalog, so macOS 26 shows the flat picture.
- **Application icon** ⬜ → 🟡 — Kirpich has its own icon on macOS, drawn with its glass on macOS 26 and later, on Windows on the executable, the window and the taskbar, and on Linux on the window. Android shows the system's default until the engine can give an APK an icon.
- **Android support** 🟡 → 🟡 — the icon editor's **Import Icon** and **Export Icon** read and write the file the system's picker hands back.

## 2026-12-29

- **Continuous Integration** ✅ → ✅ — a seventh job builds the Android APK and runs the whole suite on an emulator, between the Linux and the Windows ARM64 jobs on the Apple Silicon machine.
- **Android support** 🟡 → 🟡 — the suite runs on Android, every case expecting what that platform does.
- **Android support** 🟡 → 🟡 — a keyboard with arrow keys is a keyboard, not a controller, so **Controls** stays dimmed with no controller connected, and the device's keyboard rises while a text field or a number entry is being written.
- **Android support** 🟡 → 🟡 — an object partly past the picture's edge is cut there, as on the handheld, and the room around the picture holds the on-screen buttons alone. The whole-screen frame is the canvas on every platform; on the desktop the screen is the picture with bars around it, as before.

## 2026-12-28

- **Android support** ⬜ → 🟡 — the game builds as an Android application. The window is the screen: the picture fills it at the player's scaling, **Fullscreen** reads **On** and is locked with **Wndw Size** beside it, and **Scaling** and **Aspect** lock and unlock as they do fullscreen. The first finger is the mouse, so every screen that takes the mouse takes a finger, with the back arrow and the other arrows shown from the frame a screen opens. The ROM is chosen through the system's own picker. **Controls** is dimmed while no controller is connected. Leaving the screen writes the statistics, and coming back pauses a one-player round in play. Play by touch comes next.
- **Android support** 🟡 → 🟡 — play by touch. The Game Boy's buttons are drawn on the screen while a finger is in use, below the picture upright and beside it turned, each doing everything its button does. The frame covers the whole screen on Android so the buttons have room, and the DMG look keeps to the picture. On the desktop nothing changes.

## 2026-12-27

- **Multiplayer**, **Connecting**, **Rooms** and **Player profile** ✅ → ✅ — the one picture size for two-player play is withdrawn. The connection menu, the connect screens, the profile screens, the icon editor and library, a room's lobby and the Room menu over it are drawn in the Game Boy's picture again, and the wider picture begins at the music screen, as before.

## 2026-12-26

- **Multiplayer**, **Connecting**, **Rooms** and **Player profile** ✅ → ✅ — two-player play keeps one picture size from start to finish. The window widens once as two-player Start leaves the title and stays that size until the title comes back: the connection menu, every connect screen, the profile screens, the icon editor and library, a room's lobby and the Room menu are centered in it with black margins, as the music screen is, so the window no longer changes size between a room's screens and its matches.
- **Palette rotation** ✅ → ✅ — the rotation editor's open level number and the **Level** item under every held preview are the selector every option row is. With a level's number open, a click anywhere on its cell away from its arrows moves it to the next palette, from the last back to the first ramp, as a click on any selector's words does; a click under its left or right arrow, beside the level's colors, steps it that way as the arrow does.

## 2026-12-25

- **Player profile** ✅ → ✅ — **Hide My 1P Stats** and the Profile screen's page word are the selector every option row is. A click where **Hide My 1P Stats** has no arrow does nothing; a click on its drawn arrow steps it, and a click on its words gives it its other value as before.
- **Player profile** ✅ → ✅ — both answers to **Import Where?** ask first while the canvas is not saved: **Your Icon Is Not Saved**, under **Import Icon**; **No** returns to the question.

## 2026-12-24

- **Player profile** ✅ → ✅ — the icon editor's **Import Icon** reads a 16 × 16 PNG and asks **Import Where?**: **Icon Editor** puts it on the canvas, **Icon Library** keeps it and opens the custom icons on it. **Export Icon** writes the canvas as a 16 × 16 PNG. Both use the platform's own file dialog, offering PNG files; a file that cannot be read shows **Could Not Read That Icon**. Grayscale pictures with an alpha channel or a transparent grey are not read yet.
- **Player profile** ✅ → ✅ — **Icon Library** opens a screen of its two sets, **Built-In** and **Custom**, each opening its own grid. A set has no limit: its grid shows twenty-four icons to a page, with an arrow over the icons and one under them where another page lies. Both screens take the mouse and have the back arrow.

## 2026-12-23

- **Player profile** ✅ → ✅ — the icon editor's menu has a second page, **Library**, reached by Right and left by Left, whose **Save To Library** keeps the canvas; the icon library shows **Built-In** or **Custom** under a selector, the custom one holding the icons kept, and **Start** on a kept icon asks **Delete Icon?**. A cleared canvas cannot be kept.
- **Player profile** ✅ → ✅ — **Reset Icon** is gone from the Edit Profile menu: Mario's face is in the icon library and **Clear** empties the canvas. **Hide My 1P Stats** and **Exit** move up a line.
- **Connecting** and **Rooms** ✅ → ✅ — a joiner is always shown to the host that has its request. When the joiner's profile reached the host just before its request, the host could miss it and never show the joiner, who was left waiting.

## 2026-12-20

- **Settings screen** ✅ → ✅ — an **About** page stands above the first page: **Kirpich**, its version, **(c) 2026 etroimcasso** and its license. Up on **Display**, or a click on the up arrow above **Settings 1**, opens it; Down, B, its down arrow and the right button go back.
- **Gameplay session** and **Achievements** ✅ → ✅ — a left click anywhere over the picture leaves the game-over screen, as A and Start do, and steps through the achievements a round earned.
- **High-score recording** and **Name entry digits** ✅ → ✅ — the top-score name entry takes the keyboard and the mouse. Typing writes the name, its characters the letter wheel's alone (the digits only with **Name digits** on), Backspace empties the last letter written and Enter submits; Left and Right move along the name. While the mouse is over the picture an up and a down arrow stand over and under the letter being entered and a click on one turns it; a click on another letter moves there, a click on the letter being entered goes on as A does, and the right button goes back as B does. A name with a `0` in it is shown whole on the difficulty screen; it was cut at the `0`.
- **Title / config / menu screens**, **Type-C gameplay** and **Multiplayer** ✅ → ✅ — the selection screens take the mouse. On the game-type, music, level, height and rise screens a click on another choice moves the cursor there as the pad does, with the same sound, the same top scores and on the music screen the same music; a click on the cursor's own choice is Start; a click on the screen's other box goes to it with that choice made; the right button is Back, from the game type to the title screen. On the two-player music screen the master's click on its choice confirms it, and on the height screen each player clicks their own heights.
- **Title / config / menu screens** ✅ → ✅ — the one-player game-type and music screen and the level, height and rise screens show a back arrow at the top left and a forward arrow at the bottom right while the mouse is over them. The forward arrow grows and shrinks so it is easy to see, and goes on with whatever is chosen — Type A and music A if nothing has been picked. A click on the choice already picked does nothing.
- **Gameplay session** and **Multiplayer** ✅ → ✅ — on a paused round, with the mouse over the picture, the message reads **Click Here To Continue Game** and the hint **Click Here** over **Settings**: a click on the message continues the round as Start does, and a click on the hint opens the settings screen, as A does.
- **Player profile** ✅ → ✅ — a click on the Profile screen's page name moves to the next page, round from **Multiplayer** to the first, as every selector does.
- **Palette rotation** and **Custom palettes** ✅ → ✅ — a rotation or a palette saved into two slots no longer traps the selector: the selector keeps its own place in the list, every saved slot its own stop, so a click on the rotation's words reaches every slot and cycles round to **Off** again, and the Palette screen's selector reaches every saved palette and back.
- **Custom palettes** ✅ → ✅ — the palette editor's preset row is the same selector as every other option row: a click on its number or its name moves to the next slot, round from 99 to 1.
- **Gameplay session** and **Multiplayer** ✅ → ✅ — Escape pauses and unpauses a round, as Start does, in one-player and two-player play.
- **Settings screen**, **Custom palettes**, **Palette rotation**, **Rebindable controls** and **Achievements** ✅ → ✅ — the screens drawn as layers take the mouse. On the Display and Palette screens moving onto a row puts the cursor there, a click on a row's arrow steps it and a click on its words moves it to the next value, and a click on a page arrow opens the screen that way; the palette editor's up arrow takes a click. The rotation screen's selector takes clicks the same way and `edit rotation` opens on one; in the rotation editor the preset row, the actions and the levels take clicks, an open level's four arrows step it, and moving the mouse shows where the next click lands. On the Controls screen a click on a cell waits for its press and a click on **restore defaults** asks. On the achievements screen a click opens a badge, and page arrows above the heading and below the grid turn the section. Each draws the back arrow at the top left while the mouse is over it, and the back arrow and the right button go back.
- **Settings screen**, **Ghost piece**, **Type C**, **Fixes screen**, **Name digits** and **Statistics** ✅ → ✅ — the screens the settings screen's enhancement rows open and the statistics screens take the mouse. On the ghost, new modes, fixes, stats and name digits screens a click on the switch's row turns it, and a click on a fixes option's arrow moves to it; on the statistics screen a click on a row opens it; on a branch's pages a click on the up or down arrow turns the page, moving onto a picker row puts the cursor there, and a click on it changes its value to the next one, wrapping round to `all`. On every one of them the right button and the back arrow at the top left go back. Every port screen is now drawn as layers over the screen it is opened from and writes nothing into it, so nothing is copied and put back on the way out, and no screen opened from the settings screen shows another for a frame as it opens. Every option row is the one shared option row: the settings, Display, Palette and statistics rows and the enhancement screens' switch draw and step exactly as the connect screens' rows do. On every option row that takes the mouse, a click on one of its arrows steps it that way, and a click on its words moves it to the next option, wrapping round.

## 2026-12-19

- **Settings screen** ✅ → ✅ — the settings screen takes the mouse: moving onto a row puts the cursor there, a click on a row opens its screen or asks its question, a click on a page's up or down arrow turns to that page, and the back arrow at the top left, shown while the mouse is over the picture, leaves it, as the right button does. The screen is up from the frame it is opened on.
- **Rooms** 🟡 → ✅ — the room is whole. A seated player who is not playing watches the match: its play field and the winner's victory screen, the challenger's picture where the next piece would be and a pair of glasses in the center bar; Start opens their settings over it. **Select**, on the watched match or the lobby, opens the **Room** menu: every player's card, and A on one opens that player's profile. On the host's copy a card's menu holds **View Profile** and **Remove Player**, and Start opens **End Game** and **Close Room**. A removed player reads **You Have Been Removed By The Host**. **End Game** ends an Endless room between matches, or makes the match being played its last, **Cancel End Game** taking that back; the choice screen then reads **The Host Has Ended The Game Early** before the winner. The host's own pause reads **Hit Select / Room**, and Select there opens the menu over the paused round. A room's members read **Game Ended By Host** when the host closes it. The host's lobby has a page above it with the address, the port and the password.
- **Multiplayer** ✅ → ✅ — the **Get Ready** countdown is drawn inside both fields, over the round's screen, and is 3, 2 and 1 without **Go!**, a second and a half in all.
- **Player profile** ✅ → ✅ — another player's profile opens from a room's **Room** menu.
- **Rooms** 🟡 → 🟡 — a room has three modes, picked on its Game Rules page: **Series**, opening there, with **Games** from 2 to 99, won by the most wins in that room; **Knockout**, whose losers are eliminated and watch until one player is left standing; and **Endless**. A tied Series is settled by a tie-breaker, announced by **The Series Is Tied!**, which the host starts. When a Series or a Knockout ends every player sees who won it, and the host chooses **Play Again** or **Close Room** while everyone else waits.
- **Multiplayer** ✅ → ✅ — every two-player round, in a Host Game or a room, begins with **Get Ready** over 3, 2 and 1 and then **Go!**, half a second each, on both copies.
- **Connecting** ✅ → ✅ — the room's **Mode** on the Game Rules page steps **Series**, **Knockout** and **Endless**, with **Games** under a Series; the confirm screen names the room's mode with its count.

## 2026-12-18

- **Rooms** 🟡 → 🟡 — an **Endless** room runs: **Start Hosting** opens the lobby, where the host starts each match and the players wait in queue order; arrivals wait for a match to end and a full room refuses with **Room Is Full**; every match crosses through the host; after a match each player sees **You Won!** with the next challenger's card or **You Lost!**, a player who watched sees who defeated whom, and **Room Updates** comes up first when anyone has left. Leaving the lobby asks first. The room keeps every player's won-lost record up to date.
- **Multiplayer** ✅ → ✅ — a won Host Game match ends on the end-of-match screen, **You Won!** or **You Lost!** with the other player's card under **The Next Challenger**, where the host's Start begins the next match.
- **Connecting** ✅ → ✅ — Game Options becomes **Game Rules**, a page of its own where hosting starts. Host Game's last row reads **Set Game Rules** and opens it, and so does Start from any row; the page holds only the rules that apply — **Ghost** and **Wins** for a game — then **Start Hosting**, takes the mouse, and reads **Cannot Host Here** when the port is not taken. B on the waiting screen returns to it.
- **Rooms** 🟡 → 🟡 — Host Room's page is six lines, **Mode**, **Password**, **Port**, **Max Players** and **Set Game Rules**; its Game Rules page holds **Ghost** and **Mode**, which reads **Endless**, and no **Wins**: a room is decided by its mode, not by wins.
- **Rooms** ⬜ → 🟡 — what a room stands on, usable in Host Game alone: the host sets how many round wins take the match, **Wins**, 1 to 255 and opening at 4, on Game Options; at four the match is the game's own, and at any other number it is won there. The joiner's confirm screen and the search screen show the wins. Copies from before this change no longer pair with this one. The room itself is not built.
- **Multiplayer** ✅ → ✅ — a match is played to the host's **Wins**, four the game's own.
- **Victory / defeat screens** ✅ → ✅ — past four wins a side's strip holds its face or its player's icon in the first box and the tally's digits after it, a digit to a box.
- **Connecting** ✅ → ✅ — Host Game's **Port** is a five-digit number entered as every number in the game is, `00000` leaving it to the system, so it can no longer be a bad port. With a field or a number entered, the mouse moving keeps it entered and the cursor shows the row the next click lands on. The **Settings** row under **User** is off the menu.
- **Custom palettes** ✅ → ✅ — a channel takes the keyboard's digits, and the palette editor takes the mouse: the cursor follows it onto a row and a channel, a click acts as A does there, the arrows take clicks, and the back arrow stands at the top left while the mouse is over the picture.
- **Player profile** ✅ → ✅ — the Profile screen's figures stand on three pages, **Single Player**, **All-Time** and **Multiplayer**, stepped with Left and Right or a click on the arrows; All-Time gains the won-lost record, and so does the card. **Hide My 1P Stats**, on the Edit Profile menu, keeps the one-player figures from the other player.

## 2026-12-17

- **Player profile** ✅ → ✅ — the name screen has **Confirm** and **Cancel** under the name and takes the mouse on both, on the name's places and on the arrows, and Left and Right step through the name; the name is a field among the screen's rows, as on the connect screens: the mouse brings the cursor to it and a press or a click enters it; the notice that a username is required goes on with a click anywhere but **B Back**; and in the icon editor, **Clear** returns to the canvas.
- **Palette rotation** ✅ → ✅ — the rotation editor's name screen is the same one, with **Confirm**, **Cancel**, the mouse and an underscore in each empty place.
- **First-launch preset** 🟡 → ✅ — on `main`, with every name screen sharing **Confirm** and **Cancel**.
- **First-launch preset** ⬜ → 🟡 — a first launch asks **How Do You Prefer Your Game?** before the copyright screen, and **Purist**, **Original** or **Enhanced** sets the enhancements and DMG mode once. The cursor starts on **Original**.
- **Connecting** ✅ → ✅ — a text field is entered with A or a click: Up and Down walk past a field's row, and the keyboard types only once the field is entered. Leaving a field keeps the cursor on its row. A right click in a field leaves the field, not the screen.
- **Serial protocol** ✅ → ✅ — A starts the round from the height screen, as Start does and as A confirms the music on the screen before.
- **Multiplayer** ✅ → ✅ — the reset chord hangs up: the other copy shows **Connection Dropped**, and two-player Start on either copy opens the connection menu rather than starting a new game straight away.

## 2026-12-16

- **Connecting** ✅ → ✅ — Host Game has a **Port** row under **Password**: a port typed there is the one the host listens on, and left blank the system picks one as before. A value that is no port reads **Bad Port**.
- **Player profile** 🟡 → ✅ — a player's username takes the place of MARIO or LUIGI on the two-player height, victory and defeat screens, and their own icon the place of the face on the height screen, beside the field, on the stamps for each round won and on the jumping winner. A player with neither is MARIO or LUIGI as before.
- **Victory / defeat screens** ✅ → ✅ — each plate and the winner's line carry the player's username; one longer than five letters takes two lines on a plate that grows to hold them. A player with an icon of their own has it on their stamps and for the winner's head.
- **Multiplayer** ✅ → ✅ — the height screen names both players on their plates and in its title, which stacks the two names when they do not fit on one line, and the box beside the field shows the player's own icon.
- **Player profile** 🟡 → 🟡 — two-player play needs a username, and two-player Start asks a player who has set none for one. **User Icon** on the Edit Profile menu is a heading over **Icon Editor**, **Icon Library** and **Reset Icon**, and the menu takes the mouse. The icon library is a grid of icons to choose from, Mario's face and Luigi's to start, and asks before it replaces an icon that was drawn. The Profile screen takes the mouse, and it, the library and the username's screen have the icon editor's back arrow for it.
- **Settings screen** ✅ → ✅ — **Exit Game** and the four resets ask through the same dialog as every other question, so they take the mouse.
- **Title / config / menu screens** ✅ → ✅ — the title screen takes the mouse: the cursor follows it onto an item, and a click starts that item.
- **Connecting** ✅ → ✅ — a player with no username sees a notice before the connection menu, writes one, and goes on to the menu. Every connect screen takes the mouse, text fields included, and has the back arrow for it.
- **Player profile** 🟡 → 🟡 — two copies that connect tell each other who their players are, and each shows the other's card: the icon, the name and the all-time score. A player with no username has a question mark and the name **Player**; one with no icon has Mario's face or Luigi's, by the side they will play.
- **Connecting** ✅ → ✅ — the host's alert names the joiner, **____ wants to join**, or reads **A player wants to join** for one with no username. The alert and the joiner's two screens carry the other player's card under their words.
- **Player profile** 🟡 → 🟡 — **User Icon** opens an icon editor: a 16 × 16 canvas drawn on with the pad or the mouse, in four shades, with a pencil, an eyedropper, a fill, a palette to see it in and a pixel grid, and a Start menu to undo and redo up to 256 steps, save, revert or exit. A page of its controls opens the first time and from the menu after that. **Reset Icon**, under **Tools** on the Edit Profile menu, goes back to Mario's face. The Profile screen shows the saved icon.
- **Title / config / menu screens** ✅ → ✅ — the lines under the title screen's `settings` and `stats` stand a pixel clear of the letters, as the player options' do.
- **Player profile** ⬜ → 🟡 — a player has a username, written on the pad or the keyboard and kept across launches, and a Profile screen showing it with their all-time score, achievements and play time.
- **Connecting** ✅ → ✅ — the connection menu has a third group, **User**, with **Profile** and a dimmed **Settings**, and a dimmed **Tournament** under both **Connect** and **Host**.
- **Golden-frame test harness** ⬜ → 🟫, **Demo-replay integration test** ⬜ → 🟫 — neither is needed.
- **Palette rotation** ✅ → ✅ — the rotation editor's name screen takes the keyboard beside the pad: typing lands at the place, Backspace clears, Enter saves and Escape cancels.
- **Connecting** ✅ → ✅ — holding Backspace in the direct screen's password stops at the address; it no longer clears the address's first character and leaves the screen.

## 2026-12-15

- **Statistics** ✅ → ✅ — two-player rounds and matches are filed under the rules they were played with: the `2p` pages have a `ghost` row under `height`, and the All Time `players` row gains `2p ghost`. Figures recorded before keep their places.
- **Multiplayer** ✅ → ✅ — the statistics tell a game with the ghost piece on from one without it.
- **Connecting** ✅ → ✅ — both players confirm before the game starts: the host accepts or denies whoever dials in, then the joiner sees the host and its rules and accepts or denies the game. Every wait shows moving dots. A joiner that dials a host that is not waiting for one reads that it is busy.
- **Connecting** ✅ → ✅ — Host Game opens a Game Options screen, where the host sets the rules of the game it hosts; the search screen shows a found host's rules under its port.
- **Multiplayer** ✅ → ✅ — the host's rules are the round's for both players: the ghost piece is the first, off by default, drawn on both copies when it is on and on neither when it is off, whatever each player's own setting says. A reset keeps the rules while the two copies stay linked.
- **Ghost piece** ✅ → ✅ — drawn in a two-player round when the host's rule turns it on.
- **Settings screen** ✅ → ✅ — the `ghost` row is dimmed and locked over a two-player round, where the host's rule decides.
- **Continuous integration** ⬜ → ✅ — six jobs, green on every platform; the registry had not followed it.
- **Distributable build** 🟡 → ✅ — every platform's download has shipped; the registry had not followed it.
- **Sprite-copy routine** ⬜ → 🟫 — the object buffer is submitted to the engine as a layer, so there is no copy to port.
- **Frame tick handler** ⬜ → 🟫 — the engine's run loop is the tick.
- **Presentation framework** ⬜ → ✅, **Integer-scale output** ⬜ → ✅, **Free-aspect output** ⬜ → ✅ — all three are the fullscreen scaling and window size the Display screen sets.
- **DMG mode** ✅ → ✅ — a moving piece no longer jumps ahead of its trail on a display whose refresh is not the game's: the trail follows every frame drawn, and fades at the same rate on every display.
- **Multiplayer** 🟡 → ✅ — CI green on every platform; on `main`.
- **Connecting** 🟡 → ✅ — CI green on every platform; on `main`.
- **Victory / defeat screens** 🟡 → ✅ — CI green on every platform; on `main`.
- **Multiplayer** 🟡 → 🟡 — either player can pause a two-player round, and only the one who paused can unpause it.
- **Multiplayer** 🟡 → 🟡 — a two-player pause shows the one-player pause's screen over the field, with the way into the settings screen on it.

## 2026-12-14

- **Multiplayer** 🟡 → 🟡 — the opponent's field is drawn live beside the player's: the picture widens to 256 × 144 for two-player play, each copy sends its field and falling piece once a frame in a message of its own, and every screen but the round is centered in it.
- **Fullscreen scaling** ✅ → ✅ — the two-player picture is 16:9 with square pixels, so the aspect is locked while it is up; a window resized to its picture when fullscreen is left outside the game.
- **Multiplayer** 🟡 → 🟡 — quitting a two-player round to the title screen disconnects, on either copy, and the host's unpause closes the settings screen the joiner has open.
- **Connecting** 🟡 → 🟡 — a copy that hosted a match its joiner left can join another: the connection menu gives up the old listener as it opens.
- **Statistics** ✅ → ✅ — quitting a round to the title screen records it at the quit, and a round that ends while paused no longer counts the pause as time played.
- **Connecting** ⬜ → 🟡 — two-player Start with nobody linked opens a connection menu (Connect: direct, search; Host: game, and room dimmed); a host sets open or a password and waits, showing its address and port and announcing itself on the local network; a joiner types the address or finds the host; one field takes the pad's wheel and the keyboard's typing at once, with Tab and Select moving between rows; the host accepts a joiner by its wire version and password and clocks the handshake, and both copies go to the music screen.
- **Serial protocol** 🟡 → ✅ — two copies now connect from the title screen, the pairing messages joining the protocol's; the opponent's field is two-player play's.
- **Statistics** ✅ → ✅ — two-player on the screens: a sixth row, `2p`, between `mode c` and `achievements`, opening seven pages of every two-player count under a `height` picker; the All Time pages gain a `players` row and a `heart` row in place of the heart sub-menu, and count two-player as a fourth mode in their totals, their rounds by mode, the favorite mode and the longest round (`2p-3`).

## 2026-12-13

- **Multiplayer** ⬜ → 🟡 — the two-player round and match: the frame, the stack gauge and the danger music, attacks sent and raised, the shared pause, the round's end and the rematch to four wins; the master's heart rule over the link; two-player rounds and matches recorded in their own tables and save document; and a notice when the other copy leaves. Nothing connects two copies yet.
- **Victory / defeat screens** ⬜ → 🟡 — the two screens after a two-player round, as the game draws them, with their stamps, the promotion of four wins to five, and their animations.
- **Serial protocol** ⬜ → 🟡 — the link cable as two messages per transfer over the engine's link, the handshake from the title screen, the music and height screens, the round's screen, the bulk transfer of the master's garbage and pieces, and the round-start barrier. Nothing connects two copies yet.
- **DMG mode** 🟡 → ✅ — CI green on every platform; on `main`.

## 2026-12-12

- **DMG mode** ⬜ → 🟡 — the original handheld's green, ghosting and dot grid as one post-process stage
  over every frame, switched by four new settings (the mode, and its tint, ghost and grid), with the
  settings document at sixteen bytes; off by default. No screen offers the switches yet.

## 2026-11-30

- **Fullscreen scaling** 🟡 → ✅ — CI green on every platform; on `main`.
- **Fullscreen scaling** ⬜ → 🟡 — fullscreen fills the screen at `fit` or `integer`; a `square` or
  `wide` pixel in a window and fullscreen at `fit`; fit and square by default, two rows on the Display
  screen, the settings document at twelve bytes. The Display screen's size row reads `wndw size`, and a
  row that cannot mean anything is dimmed and locked.

## 2026-11-22

- **Portable install** ⬜ → ✅ — the engine pin moves to its portable install, and Kirpich takes its
  default: an empty `portable.txt` beside the application puts the saves, the settings, the extracted
  assets and the log in a `Kirpich` folder beside it, and a portable first start never creates the
  per-user directory.

## 2026-11-14

- **Palette rotation** 🟡 → ✅ — the rotation screen and the rotation editor complete the feature. The
  rotation screen, behind Up on the Palette screen, chooses which rotation a round follows and shows its
  ten levels. Its `edit rotation` item opens the editor: a preset selector over the three shipped
  rotations and ninety-nine slots with load, save and clear, and the ten levels as two columns of five,
  each cell's number stepped one stop or ten through the ramps and the saved palettes. A saved rotation
  takes a name of up to seven characters on a text input screen, read on both selectors; the
  `rotations` document's records grow to carry it. Select held in the editor previews the level's
  palette with the Type A level box. The font gains a colon, and the Palette screen's selector repeats
  while held.
- **Name entry digits** ⬜ → ✅ — the top-score name entry's letter wheel can carry the digits `0` to
  `9`, after its symbols and ahead of the space, behind a switch on a settings page of its own (`enhancements 2`, the
  resets moving to `enhancements 3`); off by default. The settings document grows to ten bytes at
  schema 8, migrated from 7.

## 2026-10-30

- **Palette rotation** ⬜ → 🟡 — the game rotates: a second live palette set a round's own states
  draw through while a rotation is on, kept equal to the level's palette (modulo ten) by a per-tick
  reconcile; three ten-palette presets, hotter, colder and rainbow; a `rotations` document holding the
  player's working rotation and ninety-nine slots; a settings byte naming the rotation (schema 7,
  migrated from 6); and the Palette screen's walk moved to a module of its own, unchanged. No screen
  yet: a rotation is turned on only by hand until the rotation screen lands.

## 2026-10-20

- **Custom palettes** 🟡 → ✅ — the palette editor and its held preview complete the feature: the four
  shades entered in decimal with load, save and clear on ninety-nine preset slots, and Select held on
  the editor showing the palette on the pieces, the three text inks and the playfield's brick wall.

## 2026-10-19

- **Custom palettes** ⬜ → 🟡 — the foundation: one live custom palette set beside the eighty ramps,
  changed in place as the player's working palette changes; a `palettes` document holding that working
  palette and ninety-nine slots; a settings byte saying the custom palette is in use (schema 6, migrated
  from 5); and the Palette screen's selector walking past ramp 80 through the saved slots, reading `C`
  and the slot's two digits, or `C` alone while the palette in use is saved nowhere. Whether a palette
  is saved is a comparison against the slots, never a stored number. No editor yet: a palette reaches
  a slot only by hand until the Custom screen lands.

## 2026-10-05

- **Rebindable controls** 🟡 → ✅ — the settings page's Controls row opens the controls screen. The
  eight Game Boy buttons stand in rows with a key column and a pad column; A or Start on a cell waits
  for a press of that cell's kind, which the engine captures whether or not it is bound, and binds it at
  once — put into effect and saved, swapping with any button that held it. Escape leaves the binding as
  it was; a press of the other kind is ignored and the cell keeps waiting. After a binding the screen
  reads no input until nothing is held, because the key just bound means something new the moment it is
  bound and would otherwise act on the screen as a fresh press. Keys and controller buttons are named
  in five cells of the game's font, the controller buttons as the connected pad prints them.
- **Rebindable controls** ✅ — the controls screen gains `restore defaults`, a row below the eight
  buttons that puts every key and controller button back to the shipped controls. A or Start on it asks
  first, the way the settings page's reset rows do, opening on `no`; `yes` restores and saves at once,
  and `no` or B leaves the bindings as they were. With the bindings already the defaults it asks
  nothing. After a `yes` the screen waits for every key to be let go, as it does after a binding,
  because the key that answered may mean something else under the defaults.
- **Rebindable controls** ✅ — `restore defaults` is dimmed while the bindings already are the
  defaults, drawn faded the way a locked achievement is, so the row says it has nothing to do before the
  player presses it and finds nothing happens.

## 2026-09-12

- **Settings screen** ✅ — the erase row becomes four, on a page of their own. There are three kinds
  of saved record and only the high-score tables had a way to clear them; the statistics and the
  achievements had none, so a player who wanted one gone had to delete the whole user directory and
  lose the other two with it. Each row now clears its own record and writes its own documents, heart
  tables included, and leaves the other two untouched; the fourth is the three at once. A round in
  progress survives all four, because the screen opens from a pause and clearing the latch a round
  records through would leave that round counted nowhere. Erasing the statistics zeroes the play-time
  total but keeps the point that clock is measured from — cleared, it reads as the beginning of time
  and the next measurement puts a large number straight back into the total just emptied. Twelve rows
  at four to a page makes the third page exactly the resets, so no constant moved.

## 2026-09-11

- **Achievements** 🟡 → ✅. A round that earns something announces it on the way out: one badge to a
  screen — the badge, its title, its criterion under the title — and a press for the next. It comes
  after everything else the round does, a Type B tally and a bonus scene included, and before the
  top-score name entry each difficulty screen forks into, because there is no room to say it mid-round
  and a distraction during a game is not wanted. No heading: a badge and its name say what happened.
  Each banner arrives on the level-up cue, the game's own reward sound; the press that ends the notice
  is silent, because nothing arrives on it. Both ways a round can end go through one seam that takes where the round was headed and
  returns where it actually goes, so the rocket path is covered too — which matters, because the two
  biggest score achievements are defined by scores that earn a rocket and that path never passes
  through the game-over screen. Its screen has one state and no init, the first entered by a seam
  rather than from a menu. **Riding with it:** a Type C round that flies the rocket now comes back to
  the Type C picker instead of the Type A one, which had also been putting a new Type C top score's
  name entry over the Type A leaderboard. **And the hidden split now has a rule behind it:** hidden
  means naming it would spoil a discovery, so a badge is shown unless it does, and only the Liftoff
  section carries it — the rocket and the Buran are the game's secret endings, and everything else is
  a rung on a ladder that is there to be aimed at. Three of thirty-six rather than thirty-three. Badge
  art and the names remain data and want a content pass.

## 2026-09-10

- **Achievements** ⬜ → 🟡. Thirty-six things worth doing across nine themed sections, awarded when a
  round ends and kept across launches in their own save document. There are no points and no
  completion score: an achievement is a thing you did, named and dated, and the tier field orders the
  display rather than valuing anything. Every condition reads a finished round's own state, the bonus
  scenes it reached, or the lifetime totals the statistics already keep, so the simulation is untouched
  — and the attract demo earns nothing by construction, since the round is armed by the same call that
  turns a demo away. Most of the set is hidden until earned, and a hidden one says so rather than
  showing a bare badge. The screen is the port's first built as declarative components: one section to
  a page, a badge grid whose cursor turns the page when it walks off the top or bottom, a corner
  selector sized to the badge under it, and a panel with the criterion in words and the date it was
  earned. The statistics chooser's achievements row opens it and carries how many have been earned;
  the All-Time combined view carries the same figure. **In progress rather than delivered:** the
  notice shown when one is earned is not built, and every badge still wears its section's emblem until
  the art pass.

## 2026-09-06

- **Statistics** ✅, **Heart Mode** ✅ — heart mode reaches the stats screens. Once a heart game has
  been played, the All-Time branch opens an `all / normal / heart` filter and every game type's level
  selector reaches the heart levels (`0-9`, then `0-9` again wearing a heart); in the combined view a
  record that traces to a single heart round — the longest round, a preferred level — wears the heart.
  All of it stays hidden until a heart round has actually been recorded, so a player who never touches
  the easter egg sees the screens they always had. Program time (a whole-application figure) now shows
  only on the combined view; each scope and each combination reads its own play time. Three heart
  rough edges found in play are fixed with it: the attract demo plays at normal speed whatever the
  toggle says (its recordings assume normal gravity, and a demo that inherited heart mode lost and
  reached the name-entry screen), the title selector is a gated result derived from state each frame
  (so toggling heart with Select moves the heart to its optically-kerned spot the same frame), and the
  All-Time filter no longer strands the chooser's cursor when the player backs out of it.

## 2026-09-05

- **Heart Mode (easter egg)** ⬜ → ✅. The mode's speed shift and its in-round heart shipped with the
  gravity table and the panel readouts; what it never had was a way in. The original arms it by holding
  Down while pressing Start on the title screen, and Down moves this port's title cursor to the settings
  row instead, returning before the branch that reads the held button — so the mode was unreachable in
  released builds by any route but an accident. Select at the title screen now turns it on and off,
  wherever the cursor is standing, cueing the menu-move sound both ways; Left and Right already reach
  both player counts, so the button costs nothing. A heart beside the difficulty screen's heading says
  it is on before a round is picked, drawn as a gated sprite rather than written into the backdrop, so
  leaving the screen takes it off the display with nothing to undo. The original's own latch is kept
  where it is, dead, with its unreachability stated at the call site.

## 2026-08-31

- **Statistics** ⬜ → 🟡. The game now records what has been played — rounds, time, drops, score,
  lines and their kinds, and the longest single round — per difficulty combination, in its own save
  document, across launches and across the reset chord. Only the 130 per-combination slices are
  stored; a game type's totals, the whole game's, and the longest round anywhere are folds over them,
  and the longest round's label is the slice it was found in rather than a stored field that could
  drift from the length beside it. Time is stamped at a round's start and end rather than counted per
  frame, with a pause banking the stretch just played, so nothing runs on the hot path and paused time
  is not counted as play. Recording does not depend on any setting: a player who is later shown this
  finds their whole history rather than a table that starts the day they looked. The attract demo is
  excluded at the one gate that opens a round, and quitting mid-round records the round in full. The
  screens that show any of it are not built yet.

## 2026-08-25

- **Type-C gameplay (the rising floor)** 🟡 → ✅. A Type C round is now picked as a level **and** a
  rise, the way Type B is picked as a level and a starting height. Six values — 16, 14, 12, 10, 8, 6,
  easiest first — replace the fixed ten, which was too much pressure at a medium skill level. Each
  Level × Rise pair keeps its own top scores, so the table grows a dimension and the save format goes
  to schema 3, with existing Type C scores migrated into their level's rise-10 slot.

  The screen is the Type B difficulty screen with two words changed, `c-type` and `rise`; its box is
  untouched. A rise is two glyphs where a starting height is one, so the six values are placed by pixel
  on the sprite layer inside the compartments the box already has, drawn through an object palette so
  the rules between them survive underneath. The current value is marked the way the cartridge marks
  its own: the small dark font digit laid over the big one, twice as wide because the value is.

- **Fixes screen** ⬜ → ✅. The cartridge's own quirks offered back behind a `fixes` row on the
  settings screen's second page, one option to a screen on a general carousel, every option off by
  default so fidelity is what a player has until they ask otherwise. The first option restores the
  title music after an attract demo: the sound driver mutes every cue while the running-demo byte is
  set, nothing clears that byte when a demo ends, and the title re-cues its song into the mute — so
  one demo silenced the rest of the session, on hardware and here alike. On, an ending demo clears
  the byte and parks its alternation duty on a port-side field. The settings screen also lifts the
  gate unconditionally while it is up — the cartridge has no settings screen, so no fidelity is
  served by ours being silent after a demo. Settings save schema 3 → 4 with a registered migration.

- **The enhancements page.** The settings screen's second page is now named for what it holds —
  `enhancements 1` — and every row on it opens a screen or acts. The ghost row joins the openers:
  its switch moved from an inline value to a screen of its own on the same carousel, beside a
  description. The carousel is general (options, flags and dispatch slots all arrive through its
  installer), so a future mode screen with more than one mode is another install rather than
  another screen.

- **Palette count** forty-eight → sixty-four → **eighty**. Both sixteens keep a real colour in
  their darkest shade; most of the newest sixteen travel across the colour wheel on the way up, two
  end cooler than they began (rooftops, cornflower), and a second soft ramp (seafoam) joins pastel
  as the ones that never go near dark. A new guard holds every ramp distinct from every other, so
  an accidental repeat fails the suite rather than wasting a slot the player pages past.

- **The demos are pinned end to end.** A composition test now boots the machine, runs the copyright
  chain and the attract countdown, and replays all three demo launches whole — every spawned piece
  checked against the shared list, the randomizer proven unconsulted, the A→B→A alternation held —
  under both audio-fix postures. The per-routine demo tests could each be right in isolation while
  the assembled machine played a different game; this is the test that says the machine plays the
  recordings.

- **The title screen's `settings` word** sits two pixels lower.

## 2026-08-24

- **Palette count** twenty-four → thirty-two → **forty-eight**. The sixteen added keep a real colour
  in their darkest shade rather than bottoming out at black. That shade is what the playing field's
  walls, the panel's rules and every locked block are drawn in, so it is most of what a player looks
  at — and twenty-nine of the ramps that existed before this put something within a rounding error of
  black there, which made them resemble each other on screen however different their other three
  shades were.

  **A ramp now declares which kind it is.** `ShadeRamp` carries `mayBottomOutAtBlack`, defaulting to
  false, and the ramps designed to go black say so. A ramp that says nothing is held to keeping a
  colour down there, measured by both chroma and luminance because either alone passes for the wrong
  reason. The check is per ramp rather than by position, so a ramp can be added anywhere in the list
  and is still asked the right question.

- **Type C — the rising floor** ⬜ → ✅. A third game type, behind a settings switch that is off by
  default. A count of drops sits on the panel under `RISE`: every drop takes one off it, every line
  cleared puts one back, ceiling ten, and at zero the whole stack shifts up a row while a fresh line
  of garbage arrives underneath. One line per drop is breaking even.

  **The rule was settled by playing, over three passes.** A count that never resets is relentless and
  makes clearing worthless against the floor; a count that fully resets on any clear means the floor
  never rises at all. Crediting one drop per cleared line puts the two in tension.

  It has a backdrop of its own — the two stored gameplay screens each carry three readouts and have
  room for exactly three, and Type C carries four. Its scores are kept in a table of its own, and both
  save documents stepped a schema version forward with a registered migration: settings 2 → 3 for the
  switch, top scores 1 → 2 for the third table.

## 2026-08-22

- **Ghost piece** ⬜ → ✅. The falling piece casts a shadow on the row it would land on, off unless a
  player turns it on from the settings screen's second page. It changes nothing about how a round
  plays: no game state records it, and a build with it off draws the frames a build without it draws.

  **The silhouette is the piece's own.** Each part of the falling piece is already a placed sprite,
  and a sprite can hand back its coverage as geometry — carrying its flips, its rotation, its
  transform and its placement. The shadow moves that geometry down to the landing row and fills it, so
  it cannot disagree with the piece about what shape a piece is. The landing row itself comes from the
  same emptiness test the lock uses, so the shadow can never sit where the piece would not stop.

  **The shadow and the piece never share a cell.** A piece block is see-through in its middle — an
  object's lightest colour is transparency rather than a shade — so a shadow underneath one shows
  through the block and tints it whatever order the two are drawn in. The shadow is withdrawn entire
  the moment it would touch the piece, rather than giving way a block at a time.

- **Settings screen** — the palette row now offers **thirty-two** ramps rather than twenty-four. The
  eight added are the colour schemes Windows 3.1 shipped in its Control Panel, named as it named them:
  Hot Dog Stand, Bordeaux, Emerald City, Arizona, Fluorescent, Plasma Power Saver, Pastel, and Black
  Leather Jacket.

  The settings save document goes to **version 2** to carry the ghost-piece flag, with a registered
  migration that reads a version 1 document and appends the flag as off.

---

## 2026-08-21

- **Distributable build** ⬜ → 🟡. The game is now built as an application rather than as a
  command-line program, and the binary is lean.

  **It stops opening a terminal.** Each desktop platform decides what kind of program an executable
  is from how it was built, and the default on both was "a terminal program" — a bare macOS
  executable is handed to Terminal.app when double-clicked, and a console-subsystem Windows binary is
  given a console window whether it wants one or not. macOS now builds `Kirpich.app`
  (`com.kirpich.kirpich`, arm64, macOS 11+) and Windows links against the windows subsystem. Linux
  needed neither — an ELF executable launched from a desktop opens no terminal, and it is already
  self-contained. The game's own log follows: a release build writes it beside the player's save
  instead of to a console nobody is reading.

  **The artifact is `Kirpich`**, capitalised, on every platform, and the version is 0.9.0.

  **Lean:** every non-Debug build drops what nothing reaches at link and strips its symbol table,
  taking the macOS artifact from 4 610 296 bytes and 13 816 symbols to 3 733 448 and 3 443.

  **The shipping gate gained the check nothing else can make** — it reads the paths out of the
  binary and refuses one that would look for its assets in the source tree that built it, the
  failure that once left an artifact unable to start on any machine but its own.

  Still missing: the packaging step, and signing.

- **Settings screen** ⬜ → ✅. A player can choose how the game is shown and what it is drawn in:
  fullscreen, the window size, one of twelve colour palettes, an erase of the high-score tables, and a
  way to quit. It is reached from a third item on the title screen and from a paused round, and it
  returns a paused round exactly as it was. The choices persist in their own save document beside the
  top scores and are read before the window is opened. Alt+Enter — Cmd+Enter on macOS — sets fullscreen
  from anywhere, and leaving fullscreen from outside the game is noticed and adopted.

---

## 2026-08-20

- **Boot path and init quirks** ⬜ → ✅. The machine now starts from the original's startup routine
  instead of having three values written into it, and the Start + Select + B + A chord resets the game
  the way the cartridge does. The chord had been detected in both of the places the original detects it
  since those units landed, and both fired a seam nothing had assigned, so holding all four buttons did
  nothing at all. A reset keeps the top-score tables and clears everything else — which is the
  original's own behavior, and falls out of its startup routine having two entry points either side of
  one clear loop. A launch clears and then loads the saved scores, in that order, because the reverse
  would wipe them. Also corrects the design record's account of the routine-copy overrun, which named
  the wrong routine: the sprite transfer does not over-transfer, the boot's copy of it into high memory
  runs two bytes long, and those two bytes are overwritten before anything can read them.

- **Launch scenes** ⬜ → ✅. The two bonus endings run. Winning a Type B round started at garbage
  height 5 launches the Buran and prints a congratulations message; scoring 100 000 in Type A launches
  one of three rockets, sized by the score. Both were live dead-ends before this: the ending dance and
  the game-over chain had been writing their entry states all along, and neither had a handler, so a
  player who earned either one watched the game stop. Both chains build a pad on the second background
  map, hold, ignite, and fly the vehicle up off the top of the screen — its coordinate wrapping past
  zero on the way, which is the mechanism and not an overflow — before handing back to the Type B
  scoreboard and the Type A difficulty screen respectively. This is the last dead-end in the
  single-player flow. Drawing them also brought the third tile set into the render bridge: it was
  extracted and uploaded but nothing could select it, and the two regimes that existed both load a
  font the launch scenes' loader does not.

## 2026-08-19

- **Demo playback** ⬜ → ✅. The title screen plays the game to itself again. Left alone it counts
  down and runs one of the two recorded rounds — Type A first, Type B second, alternating — by feeding
  recorded button presses into the ordinary frame, and stops on Start or when the recording runs out
  of pieces. The recordings and the fixed piece list they replay had been sitting finished since the
  data layer read them out of the ROM, and the five places the game hands control to a demo had been
  in place and doing nothing since the screens and the round were written.
- **Demo recording (dead-but-present)** ⬜ → ✅. Ported alongside playback and dead exactly as it is in
  the original: the recorder runs every gameplay frame behind a flag nothing ever sets, because the
  routine that would arm it has no caller anywhere in the game.

- **High-score recording** ⬜ → ✅. A round is remembered. A finished score is compared against the
  three stored for the difficulty it was played at, takes a rank if it beat one, and the player
  spells a name for it on the letter-wheel entry screen; the three ranked rows show on the difficulty
  screen. The tables and the save format had been sitting finished and unreachable since the state
  layer wrote them — the loader already ran at startup, but nothing had ever written a score back.
  Heart mode's last unported effect lands here too: it swaps the wheel's `×` for a `♥`, so a heart can
  go in a name.

- **Number readouts** ⬜ → ✅. The panel shows its numbers. The score, the level, the line count and
  the Type B starting height had all been live in the simulation for several units with nothing
  drawing them; one printer and eight drawing functions fill the cells the stored backdrops leave
  blank. Wiring them surfaced a defect: the original sets its "the score changed" flag inside the
  routine that adds to the score, the port has no such routine, and so nothing requested a score draw
  — the score would never have appeared at all.
- **Background rendering** 🟡 → ✅. The port now carries the second background map the hardware keeps
  and displays one at a time, so pausing changes the picture as well as the simulation: the paused
  screen is the stats panel with no field and a `PAUSE` label, kept current by the readouts, which
  write both maps as they go.

---

## 2026-08-18

- **Sprite renderer** ⬜ → ✅. The objects draw. The simulation had been filling sprite descriptors
  since the piece system landed and nothing read them; the routine that compiles them into the object
  buffer is ported and called back at the sites the handlers had dropped, and a bridge submits the
  buffer as a second layer. Objects get their own palettes, since their lowest colour is see-through
  rather than a shade, and each is named for what it is plus the tick it was placed on, so a move
  arrives rather than glides. A solo round is playable end to end.
- **Background rendering** ⬜ → 🟡. Kirpich opens a window. Every screen handler had dropped its
  backdrop load; those are restored, and because the board is the port's model of the background map,
  they go back into the board exactly as they went into that map on hardware — so the picture is a
  pure function of state that already shipped. A new one-field `DisplayState` carries which tile art
  is loaded, which is real machine state (an index names different pictures under the two sets) that
  the original records nowhere. Backgrounds draw: the screens, the menus, the field with its walls and
  panel, the blocks as they stack, the game-over text, the Type B scoreboard. Sprites do not, so the
  falling piece, the preview, the cursors and the dancers are invisible. Three further differences are
  recorded rather than approximated: the paused screen (a second background map the port does not
  model), the wipe's row-by-row sweep, and the palette effects.
- **Tilemap loader** ⬜ → ✅. The backdrop stamp and the tile-art selection, restored at every solo
  screen. The window form of the original's loader serves only the second background map.
- **Entry point and platform init** ⬜ → ✅, **Bootstrap and main loop** ⬜ → ✅. The entry point is a
  real host: it configures the engine, checks the assets, builds the platform and renderer, registers
  the piece randomizer and the garbage fill on one shared virtual machine, uploads the art, installs
  every state handler, and runs two run-loop callbacks. The original's own startup routine is
  substituted, not ported.

## 2026-08-17

- **Type-B gameplay** ⬜ → ✅. A won Type B round no longer dead-ends. The line-clear terminal already
  wrote the state a win transitions to, but neither of the two states it could write had a handler, so
  the game reached the end of a winning round and stopped. All three ending states now ship: the
  scoreboard that totals what each kind of line clear was worth at the round's level (skipping the print
  entirely at level 0, where the stored screen already carries those values), the dance layout the
  hardest level earns first, and the dance itself — ten performers each on their own animation period,
  one more revealed than the round's starting garbage height except at height 5, which reveals all ten.
  The dance holds until its jingle ends, asked through a supplied query whose default ends it rather
  than holding forever. With this, a Type B round is complete across three units: the shared init and
  frame, the starting garbage, and this win chain.

- **Garbage fill** ✅ → ✅ (scope extended). A Type B round no longer starts on an empty field. The
  per-cell block-or-gap pick runs on the SM83 VM, where the divider it reads keeps advancing while the
  pick runs — the same split, and the same reason, as the piece randomizer; everything around it is
  native: the walk down the field, the rule that leaves every row at least one gap, and the fixed table
  an attract-mode demo stamps instead. Both routines register on one machine, so the piece draws a
  round init makes advance the divider its garbage fill then reads, as on the original. Two things the
  fill's shape reveals: the row count a caller passes chooses where the fill starts rather than how
  many rows it writes (a multiplayer round start covers ten rows, not six), and the divider does not
  advance across the native work between cells, so the fill reproduces the mechanism rather than the
  original's exact byte sequence.

- **Chiptune audio backend** ⬜ → ✅. The port makes sound. The game's original sound driver is hosted
  as a resident machine on the engine's audio system — one image placed where the cartridge held it,
  its per-frame entry run by the engine at the console's clock — and `src/systems/sound.{h,cpp}` hands
  it each frame's requests, draining the cue mailbox that gameplay has been filling since the piece
  system landed. Six bytes are shared with the driver: the pause command, the three effect mailboxes,
  the current-song read-back, and the demo gate. The gate is the one byte outside the driver's own RAM
  window, and it is republished every frame so a running attract demo cannot start making noise.
  Initialising the driver is performed as a direct call rather than a request left in memory, which
  keeps it ahead of the frame's sounds — arriving after them, it would silence the game-over sound on
  the frame the top-out started it. Sound effects have no separate play lane; all three channels are
  mailboxes. Anti-channel-stealing remains unbuilt and is an engine capability, so channel stealing
  happens exactly as it did on hardware.

  The driver's image turned out not to be self-sufficient: it depends on three things the game's
  startup does and the audio section does not carry — the sound hardware switched on and routed at
  volume, the stack placed clear of the driver's own memory, and its work RAM cleared. Hosted without
  them the driver runs, advances its bookkeeping and reports a song playing while producing silence;
  with the stack left at the top of work RAM its per-pass pushes overwrite its own noise mailbox, so
  one channel fails while the rest work. `src/vm/audio_boot.asm` performs all three as machine code
  before calling the driver's own initialisation — the hardware writes have to be executed by the
  machine, because setting those bytes from outside powers nothing on. Ships with a listening and
  measuring harness (`tools/audio_check/`, off by default, never in CI) that counts non-silent output,
  which is what found all three.

- **Asset acquisition** ✅ → ✅ (scope). First start now extracts the game's sound driver as well as
  its graphics. The driver image is the audio section through the end of the ROM, copied out
  unchanged to `assets/audio/default/sound_driver.bin` and required by the startup presence check.
  It travels as one span rather than a file per song because the driver reaches its own music and
  effect data by absolute address, so the data cannot be separated from the code that reads it. The
  packaging check now walks both asset directories, so neither kind of ROM-derived content can reach
  a distributable.

## 2026-08-16

- **Gameplay session** ⬜ → ✅. A solo round now runs end to end. Seven per-state handlers in
  `src/systems/gameplay.{h,cpp}`: the shared init (which serves Type A, Type B, and the attract demo,
  forking internally on the game type), the twelve-step gameplay frame that finally composes the piece,
  line-clear, and scoring systems, the pause family (shared with the two-player round, its multiplayer
  branches included), the game-over chain with the Type A rocket-ending tiers, and the Type B results
  re-arm. The unit's scope was widened from its original framing, which had omitted the gameplay frame
  itself and had described the states as Type A only. Adds `AudioPauseCommand` and a pause mailbox to
  the audio cues; the garbage fill, the four demo steps, and the soft reset are seams later units fill.

- **Title / config / menu screens** 🟡 → ✅. The title and copyright screens complete the pre-game
  flow — five per-state handlers in `src/systems/title_screens.{h,cpp}`: the copyright chain (a timed,
  skippable display of the original owners' notices, shown verbatim), the title-screen init (resetting
  leftover round state, painting the title board, and arming the attract countdown), and the title loop
  (the attract countdown, the one/two-player cursor, and one-player Start into the config screen).
  Reading the source settled several points: the piece-ring seed drops the original's over-copy (the 48
  demo entries are copied, the over-read tail is never used); heart mode is stored as a non-zero flag
  (the original keeps the raw held byte, read only as zero/non-zero); and the line-count clear is a
  whole-field clear (the port's decimal count cannot represent the original's high-byte-only clear, and
  the low byte is unobservable). The attract-demo launch is a `StartDemoHook` seam, and the two-player
  serial paths (the peer-initiated launch and the two-player Start handshake) are left to the
  serial/multiplayer work. No new `GameContext` member, no data change.

- **Title / config / menu screens** ⬜ → 🟡. The pre-game selection flow — the config screen, the
  game-type and music-type selectors, and the Type A / Type B difficulty pickers — is delivered as
  eight per-state handlers in `src/systems/menu_screens.{h,cpp}`, the first real installs into the
  dispatch table (which shipped with every slot stubbed). The screens read a new semantic menu
  vocabulary (`MenuUp`/`MenuDown`/`MenuLeft`/`MenuRight`/`Confirm`/`Back`) bound to the same buttons as
  the piece controls. Shared helpers place and blink the cursors, load the cursor sprites, and turn a
  music choice into an audio cue; the top-score refresh each difficulty screen performs is a seam the
  top-score-entry screen wires later. Reading the source resolved two points the original's structure
  hides: the difficulty-init and config screens cue the menu-move sound on entry (they enter the
  cursor-placement helper at its top), and the Type A level picker does not unhide its cursor as it
  leaves (an asymmetry the Type B pickers do not share) — both preserved. The title and copyright
  screens complete the flow in a separate unit. No new `GameContext` member, no data change.

- **Scoring** ⬜ → ✅. Three award paths turn play into points, each in its own frame beat — the Type A
  live line-clear award (`addLineClearScore`, folds a finished clear into the score at one wipe step),
  the Type B end-of-round count-up (`updateScoreboard`, draining the per-kind clear counts and the
  soft-drop total into the score one unit at a time, with the per-kind step and the soft-drop drain as
  file-local helpers), and the Type A level-up (`checkForLevelUp`, bumping the level and reloading
  gravity when the line count passes the next ten) — ported as free functions in
  `src/systems/scoring.{h,cpp}`, plus the Type B scoreboard row printer (`printLineClearScores`) and the
  scoring reset (`clearScoreAndStats`). The level-up is wired into the line-clear field wipe at step 16;
  the live award and the results tally are driven by their handlers when those land. Reading the tally
  code showed two `EngineState` fields were owed — `scoreboardDisplayedStats` and `softDropPointsTallied`,
  the results-screen count-up displays that render cannot re-derive from existing state — so the struct
  gains them and the engine-state contract is corrected (the per-kind score accumulators stay uncarried,
  derivable from the display counts). No new `GameContext` member, no dispatcher change, no data or action
  change.

## 2026-08-15

- **Line-clear logic** ⬜ → ✅. Once a piece locks, a sequence runs over many frames — scan the field
  for completed rows and tally them (`checkForCompletedRows`), flash them (`animateLineClear`), drop the
  stack into the gaps (`moveBlocksDownAfterLineClear`), and redraw the field one row per frame until the
  next piece spawns or a Type B round ends (`playingFieldWipeTick`, plus `clearLineClearsList`) — ported
  as the sim side of that sequence in `src/systems/line_clear.{h,cpp}`. The pipeline spans two frame
  beats (the scan and compaction run with the gameplay handlers; the flash and wipe run in the
  vertical-blank tick after the frame timers), which is what makes the 10-frame flash cadence and the
  one-row-per-frame wipe exact; the port keeps that split and defers the wiring. The eighteen
  near-identical wipe dispatchers collapse to one range-gated stepper (exact because the counter
  increments inside each row copy and the originals run in descending order). The flash pixels and the
  row copies are render and are dropped; only the counters, the audio cues, the piece spawn, and the
  round-end transitions are carried. No new state, no new `GameContext` member, no data or dispatcher
  change.

- **Piece system** ⬜ → ✅. The active falling piece is manipulated once per frame by six routines —
  spawn (`nextPiece`), drop by gravity or soft drop (`dropPiece`), rotate and shift with auto-repeat
  (`rotateAndShiftPiece`), test against the board (`detectCollision`), and lock into the board
  (`lockPieceIntoBackground`) — ported as free functions in `src/systems/piece.{h,cpp}`. Collision and
  locking find the piece's four board cells through `activePieceCells`, which computes them from the
  active slot and its composed sprite (reproducing the original renderer's 8-bit carry-leak position
  law and the tile-lookup cell map) instead of rendering and reading back. Adds the `AudioCues` cue
  mailbox (`src/systems/audio_cues.h`) as a `GameContext` member — the game's half of the game-to-driver
  interface, which the rotate/shift/game-over cues write and the audio tick will drain. No state handler
  is installed; the gameplay and line-clear flows compose these when they land. No new action
  enumerators, no data or state change.

- **Game-state dispatcher** ⬜ → ✅. Every frame of the game is one pass of a dispatcher — sample the
  joypad, dispatch through a 54-entry table on the current game state to that state's handler, tick
  the sound driver, check the four-button soft-reset chord, decrement two frame timers.
  `GameStateDispatcher::tick` (`src/systems/game_state_dispatcher.{h,cpp}`) is that per-frame body
  (the engine run loop drives it, one call per sim tick; there is no port-side loop). The dispatch
  index is read once before the handler runs, so a handler that writes a new state transitions the
  next tick. The chord (Start + Select + A + B held) fires a soft-reset seam and skips the timers,
  extras don't block, and it re-fires every tick it is held. Handlers are `std::function` slots the
  systems fill in as they land; every slot ships as a stub that leaves the state untouched, so an
  unported state sits in place. `GameContext` (`src/systems/game_context.h`) aggregates the seven
  ported state structs plus the joypad snapshot as the one argument every handler binds against. Adds
  `Start` / `Select` to the action vocabulary (the chord's first consumer). First systems-layer
  framework after the input layer; ships zero real handlers by design.

- **Input** ⬜ → ✅. Every input flows through one per-frame mechanism — poll the joypad once, pack
  the buttons into a held set, derive the rising edge (`pressed = held & ~previouslyHeld`). Ported
  over the engine's action-input system as `InputSystem::sample` (`src/systems/input.{h,cpp}`), which
  samples held levels and derives the edge itself so a sub-tick tap is dropped exactly as the
  once-per-frame poll drops it — the engine's never-drop-a-press signal is deliberately unused. One
  `sample` call serves both live play and the demo playback's substituted held set. The shared
  key-repeat (DAS) core `keyRepeatFire` (press fires and arms 23; held counts down and fires on 9;
  stale-zero wraps to a 255-frame delay) is here; the per-site parts (idle re-arm, wall-charge retry,
  direction priority) stay with the piece and name-entry systems. `defaultActionMap` binds the five
  piece actions to keyboard + gamepad. No new action enumerators; the consumer sites mint theirs as
  they land. First systems-layer surface after the randomizer.

- **Randomization** ⬜ → ✅. Every random piece flows through one mechanism — read the free-running
  divider, fold the byte into a piece kind, reject a repeat (up to three tries, the third accepted
  unconditionally). The fold is a port-owned SM83 routine (`src/vm/random.asm`) hosted on the
  engine's virtual machine: the fold burns cycles that advance the divider *within* a call, so a
  retry sees a fresh byte — a native bare read would freeze it and skew the distribution. The
  rejection loop and the one-stage piece pipeline (an accepted candidate enters the pipeline one call
  before it is played) are native C++ (`src/vm/piece_random.{h,cpp}`, `pickRandomPiece`). The solo
  per-piece draw (`NextPiece.randomChoice`) reuses this same draw core when the piece system lands;
  recorded in the contract. The first game-logic surface.

## 2026-08-14

- **Playing-field state** ⬜ → ✅. The board the game plays on — the 32×32 background-map shadow the
  original keeps at `$C800` (the authoritative field that collision reads, piece locking writes, line
  clears scan, and garbage fills) and the 10-cell `$C400` multiplayer attack staging row — ported as one
  hand-written `PlayingFieldState` struct (`src/state/playing_field_state.h`). The board carries the whole
  32×32 grid, not just the visible 18×10 field, because the walls, the floor, the below-floor garbage, and
  the startup clear all reach the whole page; cells are raw tile indices; a `fieldCell(row, col)` accessor
  reaches the visible field by its own coordinates. One hand-entered wire scalar (`kAttackRowBrickTile` =
  `$28`); the video-RAM copy the original mirrors as it writes is render-bridge mechanism, not state. No
  parser work — the fifth state unit checked entirely against the existing work-RAM census and playing-field
  wipe fixtures. State only; collision, locking, the line-clear pipeline, the wipe, the fills, the overlay
  screens, and the multiplayer attack machinery are later work. +6 tests (135 → 141). See
  [`../contracts/playing-field-state.md`](../contracts/playing-field-state.md).
- **High-score state** ⬜ → ✅. The top-score surface — the two high-score tables `wTypeBTopScores`
  (`$D000`, indexed by level/starting-height/rank) and `wTypeATopScores` (`$D654`, level/rank), plus the
  four high-RAM bytes the score-entry flow uses — ported as one hand-written `HighScoreState` struct with
  a `TopScoreEntry` cell type (`src/state/high_score_state.h`). Each score is a decimal `uint32_t` (BCD only
  on the wire); each name is six `CharTile` glyphs; `newTopScore`/`topScoresRedrawRequested` are `bool`,
  `newScoreRank` keeps the original's inverted rank (3 = 1st), and `nameEntryColumn` is an overlay field on
  a byte the game-flow state owns as `coarseCountdown` (disjoint in time). Adds the **first port-side
  durable state**: a wire codec (struct ↔ the 1890-byte table image) and `load`/`save` through the engine's
  `retropp::SaveStore` (`src/state/high_score_persistence.{h,cpp}`) persist top scores across launches,
  always on — strictly extending the original's soft-reset-only survival; the in-sim tables are unchanged.
  Save identity `Kirpich`/`Kirpich`; a corrupt save runs with no scores and is left in place. State + codec
  only — the insert/name-entry/display mechanisms and the game-loop wiring are later work. +7 tests
  (128 → 135). See [`../contracts/high-score-state.md`](../contracts/high-score-state.md).
- **Demo state** ⬜ → ✅. The state the attract-mode demo carries between frames — which demo is running,
  the dead recording flag, the run-length countdown, the cursor into the active input timeline, and the two
  held-button sets (the demo's own held buttons and the player's real held state parked while the demo
  drives) — ported as one hand-written `DemoState` struct plus a small `ActiveDemo` enum
  (`src/state/demo_state.h`): the seven demo-machinery bytes in the original's high RAM (`$FFE4`,
  `$FFE9`–`$FFEE`). `activeDemo` is `ActiveDemo` (`NONE`/`TYPE_B`/`TYPE_A`, carrying the game type; the
  numbering is inverted against play order — `TYPE_A` plays first); `recording` stays `uint8_t` because its
  enable value is `$FF` and consumers split between `== $FF` and any-non-zero; the two pointer halves
  collapse into one `uint16_t nextRecord` record index; the two held bytes are `retropp::ActionSet`, the
  same action vocabulary a `DemoInputRecord` carries. State only — the playback loop, the pressed-edge
  derivation, the RLE decode/encode, the demo alternation, the end-of-demo checks, and the save/restore
  substitution are the demo systems and are recorded with anchors in the contract. **Third state unit with
  no parser work:** the high-RAM layout+census fixture already carries the seven labelled rows and a census
  entry for the two raw-accessed bytes (`$FFE4`, `$FFED`); the shipped `$FF80` ownership guards already
  assign these bytes here and need no change. Delivers `src/state/demo_state.h`,
  `tests/test_demo_state.cpp` (5 tests, baseline 123 → 128), the contract
  (`contracts/demo-state.md`), and the feature + engine docs.

## 2026-08-13

- **Serial / multiplayer state** ⬜ → ✅. The state two Game Boys share over the link cable — the
  master/slave role and the serial protocol bytes, the polymorphic in-round status byte (stack height /
  `$80|rows` garbage attack / round-end code), the received-garbage pipeline, the match win tally, the
  dead advantage/deuce display path, and the pause save slots — ported as one hand-written
  `MultiplayerState` struct plus a small `RoundOutcome` enum (`src/state/multiplayer_state.h`): twenty-six
  bytes scattered through the original's high RAM (`$FFAC`–`$FFF2`), gathered by purpose. Bytes read only
  as zero / non-zero become `bool`; `role`/`protocolState` reuse the generated `SerialRole`/`SerialState`
  enums; `roundOutcome` is minted here (`NONE`/`WE_LOST`/`WE_WON`, the inverted `$77`/`$AA` wire codes);
  `tx`/`rx` stay raw because they also move board and piece-list payload; `transferCompleted` stays
  `uint8_t` because two upstream bug sites write `$1B`/`$1F` into it. **Second state unit with no parser
  work:** the high-RAM layout+census fixture already carries the twelve labelled rows, the five gap rows
  the fourteen unlabelled bytes fall in, and a census entry for each; the shipped `$FF80` ownership guards
  already assign these bytes here and need no change. Delivers
  `contracts/serial-multiplayer-state.md` (field map, the full two-player protocol narrative, the wire-code
  vocabulary, the garbage pipeline, the dead-trio adjudication, and the four preserved quirks) and
  `test_multiplayer_state.cpp` (HRAM window pins, per-byte field resolution with the `$FFDD`–`$FFE0`
  negative guard, reset/boot pins, wire-value pins). Baseline 118 → 123; parser unchanged at 607.

- **Sprite renderer state** ⬜ → ✅. The live sprite-object array the original keeps at `$C200` — sixteen
  `$10`-byte slots every menu cursor, gameplay piece, and scripted scene writes and the renderer compiles
  into the OAM staging buffer — ported as one hand-written `SpriteRendererState` of `SpriteSlot`s
  (`src/state/sprite_renderer_state.h`): each slot a `hidden` flag, screen `y`/`x`, the composed-sprite
  `spriteId` (which for a piece is its rotation state), the three attribute bytes unpacked to
  `behindBg`/`yflip`/`xflip`/`palette1`, and the ending dancers' `animCounter`/`animReload` pair; the
  seven never-accessed slot bytes are dropped, and `kActivePieceSlot`/`kPreviewPieceSlot` name slots 0/1.
  The renderer's own working memory (`$FF86`–`$FF97`, `$FF94`, `$FFB2`–`$FFB5`) is call-transient
  mechanism, adjudicated in the contract and re-implemented with locals by the later render bridge — not
  carried as state, the same treatment the audio unit gave the sound driver's RAM. **First state unit
  with no parser work:** both existing fixtures already carry every row it consumes — the work-RAM census
  (twelve `$C2xx` rows) and the high-RAM layout+census (the sprite-renderer HRAM window). Delivers
  `contracts/sprite-renderer-state.md` (slot byte map, HRAM mechanism table, entry-point OAM bases,
  escape semantics, slot-role inventory) and `test_sprite_renderer_state.cpp` (census-offset sweep with
  the dropped-offset guard, HRAM window pins, slot-shape and reset pins, `SpriteId` links). Baseline
  113 → 118; parser unchanged at 607.

- **Audio state** ⬜ → ✅. The `$DF70`–`$DFFF` block of work RAM where the original sound driver keeps
  its state — cue mailboxes, the pause command and music read-back, and the driver's private working
  memory. Unlike every other state unit this one ships **no C++ struct and no `src/` file**: the port
  plays audio by running the ROM's own sound driver as embedded code on the engine's virtual sound CPU,
  so those bytes are the port's state inside that machine's RAM, never mirrored into a second copy. The
  unit delivers the **boundary contract** (`contracts/audio-state.md`) — every byte of the window
  adjudicated as a cue lane, a slot, or driver-private, with all game-side access sites anchored — and a
  **census guard** that proves it: the work-RAM layout parser (`tools/asm_parser/parse_wram.py`) gained a
  second pass scanning `tetris.asm` for every static WRAM operand into a `{address, refCount}` table, and
  `tests/test_audio_state.cpp` resolves every censused byte across all of `$C000`–`$DFFF` to exactly one
  owner. The audio window contains exactly six game-reachable bytes; every driver-private byte is proven
  private by its absence from the game-side census. The cue lanes carry the existing id sets (`MusicId`,
  `SquareSfxId`/`NoiseSfxId`/`WaveSfxId`); no new types. Baseline 109 → 113; parser 590 → 607.

- **Game-state-machine state** ⬜ → ✅. The original's `$FF80` high-RAM globals that the main loop lives
  in, ported as one hand-written `GameFlowState` struct (`src/state/game_flow_state.h`): the `gameState`
  dispatch index, the frame/wipe/drop timers, the level and menu selections (`gameType`/`musicType` as
  the existing enums), the piece-pipeline counters, and `reset()` to the boot state — 27 fields in all.
  `lines` is a decimal `uint16_t` (packed decimal only on the wire), `paused` is a `bool` and `heartMode`
  a `uint8_t` (widths traced from how the original writes each), and two bytes are shared disjointly in
  time with the top-score pointer — `tempPreviewPiece` (`$FFFC`) and `topOutLockCount` (`$FFFB`, the
  topout piece counter that forces game over), each an independent field here. Four live bytes the
  disassembly leaves unlabelled become named fields (`pieceLockStage`, `blinkCounter`, `completedRowCount`,
  `coarseCountdown`). A new whole-file high-RAM parser (`tools/asm_parser/parse_hram.py`) walks
  `hram.asm` into a `{name, address, size}` layout fixture and scans `tetris.asm` for every raw-operand
  high-RAM access into a `{address, refCount}` census; `tests/test_game_flow_state.cpp` tiles the layout,
  pins the field widths, and resolves every censused byte to exactly one owner so no raw-accessed byte is
  silently unowned. The mapping and the per-byte ownership of the whole map are in
  `contracts/game-state-machine-state.md`. Baseline 103 → 109; parser 550 → 590.

## 2026-08-12

- **Global game state** ⬜ → ✅. The original's `$C000` work-RAM globals ported as one hand-written
  `EngineState` struct (`src/state/engine_state.h`): the 40-entry `OamEntry` sprite staging buffer (the
  DMG object-attribute byte unpacked into named flags), the decimal `score` and its `LineClearStats`
  tallies, the four-entry `lineClears` bounded vector of field-row indices, the soft-drop points, the
  scoreboard/preview flags, and the 256-entry `Piece` ring — plus `reset()` to the boot state. The score
  is decimal (the packed-decimal shadow and the soft-drop scratch copy are not stored), the line-clears
  are row indices rather than addresses, and three flags the disassembly never labels take role names
  anchored to their use sites in `contracts/engine-state.md`. A new whole-file RAM-layout parser
  (`parse_wram.py`) emits the `{name, address, size}` fixture the width tests pin against;
  `tests/test_engine_state.cpp` proves the layout tiles each RAM section and checks the struct widths,
  `reset()`, and the value types. Also added `engine/engine-state.md` and this feature doc, and added the
  playing-field shadow-state row to the state registry.

- **Miscellaneous data** ⬜ → ✅. The loose tables and constants collected into one header
  (`src/data/misc.h`): four raw sprite-object tables (25 `OamObject`s — the two-player face pairs and
  the PUSH-START prompt, drawn directly rather than through the composed sprites), six cursor
  coordinate tables (42 `SpriteCoordinate` pairs — the Type-A/Type-B level pickers, the Type-B and
  two-player start-height pickers, and the music-type picker), the four win-screen strings (raw
  gameplay-tileset bytes) plus "pause" (a `CharTile` array), and three constants (the demo-recording
  sentinel and the completed-row scan's first-row/row-count pair). The three level/start-height cursor
  tables the disassembly leaves unnamed take role names (`kTypeALevelCursorCoordinates`,
  `kTypeBLevelCursorCoordinates`, `kTypeBStartHeightCursorCoordinates`); the music-type table is read
  through `musicTypeSpriteCoordinate`, which maps the music-type value to its index. Generated by
  `parse_misc.py`; swept in full by `tests/test_misc.cpp`. Also added `engine/misc.md` and this
  feature doc, and completed the engine doc index (`engine/README.md`) with the demo and misc pages.

- **Demo data** ⬜ → ✅. The two attract-mode demo recordings and the shared piece list — the Type A
  (128) and Type B (80) `DemoInputRecord` timelines, each step a `retropp::ActionSet` of held game
  actions plus a frame count, and the 48-entry `Piece` sequence both demos replay — ported as the
  header-only `src/data/demo.h`. The recordings capture Game Boy joypad state; the port resolves each
  button bit to the game action the gameplay input handler binds it to (A → rotate clockwise, LEFT/RIGHT
  → shift, DOWN → soft drop), carried in the game's own `Action` vocabulary (`include/kirpich/action.h`,
  minted here). So the records hold engine action sets the demo-replay system feeds into the input path,
  not hardware bytes — and no port-side button type is invented. The demo blobs are algorithmic data and
  commit into the binary. `tests/test_demo.cpp` sweeps both timelines by bridging each raw fixture byte
  to its action set (a wrong button-to-action mapping fails), sweeps the piece list's spawn-orientation
  domain, and pins the corners and consumed index ranges; the encoding, the mapping with source anchors,
  and the copy-overrun quirk are in `contracts/demo.md`.

## 2026-08-09

- **Sound-effect data** ⬜ → ✅. The three effect-ID spaces the game triggers sound effects by — the
  `SquareSfxId` (8), `NoiseSfxId` (4), and `WaveSfxId` (2) enums, each the wire byte the game writes to
  an audio-state variable, plus `NONE` — and the constants locating the four SFX pointer tables, ported
  as the header-only `src/data/sfx.h`. Every effect and driver data blob (register images, envelope and
  frequency ramps, the note-frequency table, vibrato offsets, the noise-note table, the five wave
  timbre patterns, and the pause-tune notes) is mechanical configuration and is pinned as raw bytes in
  the fixture, checked against the player's ROM cell for cell. Every blob's address — including the ones
  embedded between driver code — is computed by walking instruction lengths from the audio section
  origin, with the disassembly's address-encoding labels as checkpoints, so nothing is assembled.
  Hosting the driver to actually play the effects is the audio work and builds on this data.
  Full-corpus sweep in `tests/test_sfx.cpp`; the tables, dispatch, and quirks in `contracts/sfx.md`.

## 2026-08-08

- **Music data** ⬜ → ✅. The identifiers and address map for the game's 17 songs — the `MusicId`
  enum (the wire byte the game selects a song by, plus the `NONE`/`STOP` sentinels) and the constants
  locating the song/channel/section graph, the per-song stereo table, and the note-length tables —
  ported as the header-only `src/data/music.h`. The song sequences themselves are copyrightable
  musical content and are never committed: each section is pinned by `{address, length, SHA-1}` and
  the test recomputes the hash from the player's ROM. `StereoData` and the note-length region are
  mechanical config and are pinned as raw bytes. The parser reconstructs the whole graph and requires
  it to tile `[0x6F3F, 0x7FC6)` exactly; `kStereoDataAddr` is the one hand-entered address, guarded by
  a ROM read. Hosting the driver to actually play the music is the audio work and builds on this map.
  Full-corpus sweep in `tests/test_music.cpp`; grammar and driver behavior in `contracts/music.md`.

- **Garbage-fill tables** ⬜ → ✅. The garbage a Type B game starts buried under — the fixed 4 × 10
  table the attract-mode demo stamps, and the constants the procedural fill and its three start paths
  consume (rows per Type B height, multiplayer round-start rows, the eight-tile block range, and the
  empty tile) — ported as the header-only `src/data/garbage.h`. Cells stay raw `uint8_t` tile indices
  (the tilemaps precedent), swept in full against a flat 40-byte fixture; the empty tile is shown to
  equal the character map's space glyph. The procedural fill itself, the demo stamp, and the
  multiplayer garbage attack are gameplay/serial logic and port later — their write addresses and the
  fill's mechanism are recorded in `contracts/garbage-init.md`. Full-corpus sweep in
  `tests/test_garbage.cpp`.

- **Sprite scene lists** ⬜ → ✅. The sprite objects each scripted scene places on screen — the
  two-player victory and defeat characters, the ending dance troupe, the Buran and rocket launches,
  the config/difficulty/height menu markers, and the active- and preview-piece templates — ported as
  13 object tables (35 objects) in the header-only `src/data/scene_sprites.h`. One `SceneSprite`
  type (`{ hidden, y, x, sprite, behindBg, xflip }`) serves both record shapes; the eleven scene
  lists return `std::span<const SceneSprite>` and the two piece templates return a reference. Each
  object's sprite is a `SpriteId` from the sprites unit; the three attribute bits that vary across
  the corpus unpack to named bools and the invariant bits are checked at generation. The raw OAM
  face/push tables and the coordinate tables stay with the miscellaneous object data. Renamed from
  the placeholder "Sprite tile data and sprite lists" registry row (the tile data itself is the
  sprites unit). Full-corpus sweep in `tests/test_scene_sprites.cpp`.

## 2026-08-07

- **Sprite rotation tables** ⬜ → ✅. Every multi-tile sprite the game draws — the 28 piece
  rotations, the game-type and music-off labels, the ten score digits, the Mario/Luigi
  victory-and-defeat characters, the Buran shuttle and rockets with smoke and exhaust, and the
  ending-dance musicians — ported as one composed record per identity in the header-only
  `src/data/sprites.h`: a 94-value `SpriteId` enum (`include/kirpich/sprite_id.h`), the `kSprites`
  table of `{ id, offset_y, offset_x, parts }`, and the `getSprite` accessor, with parts held in a
  new `BoundedVec<SpritePart, 28>` (`src/data/bounded_vec.h`). The parser resolves each identity
  through its record, tile list, and grid and walks the `$FF`/`$FE`/`$FD` escape encoding to compose
  the parts; the four aliased identities carry a full copy of the layout they repeat. The **sprite
  layout grids** surface (`SpriteGridOffset`, the five `kSpriteGrid*` arrays, and their unit) is
  folded in — the grids are now internal parser input and raw fixture pairs, and `PieceKind` moves to
  the sprite unit; the grids' feature and contract records are retained/absorbed. The **scoring**
  bonus-ending rocket bytes are retyped from raw `uint8_t` to `SpriteId`. Test baseline 61 → 63;
  parser suite 269 → 300. See [`sprite-oam-rotations.md`](sprite-oam-rotations.md),
  [`../contracts/sprites.md`](../contracts/sprites.md), [`../engine/sprites.md`](../engine/sprites.md).

- **Tilemaps** ⬜ → ✅. The 22 background-tilemap screens — the nine full screens, the three
  banner strips, the two playing-field overlays, the three window messages, the four tower columns,
  and the congratulations strip (~4.1 KB of tiles) — ported as composed row-major grids of raw
  `uint8_t` tile indices in the header-only `src/data/tilemaps.h`, alongside four dimension
  constants read from the loaders. Text rows decode through the character map by the same greedy
  longest-match the assembler uses, so the `.”` ligature stays one tile; the field overlays' `$FF`
  copy-terminator is dropped from the composed grid and kept in the byte fixture; the tower columns
  store top to bottom. Grids and the flat-byte fixture are generated from the disassembly by
  `tools/asm_parser/parse_tilemaps.py`, which matches each screen by its label shape, resolves mixed
  string/byte rows, and cross-checks the loader widths, the sentinel, and a 4110-byte corpus total.
  Test baseline 54 → 61; parser suite 214 → 269. See
  [`tilemaps.md`](tilemaps.md), [`../contracts/tilemaps.md`](../contracts/tilemaps.md),
  [`../engine/tilemaps.md`](../engine/tilemaps.md).

- **Tile graphics** ⬜ → ✅. The four graphics blocks — the 1bpp font and three 2bpp screens —
  ported as the extraction table `kTileGraphics` (`src/data/tile_graphics.h`) plus the in-app
  extractor (`src/assets/extract.{h,cpp}`) that decodes a player's ROM into the four greyscale
  PNGs under `assets/gfx/default/`, with the port's own PNG serialization
  (`src/assets/png_writer.{h,cpp}`). The identity gate refuses anything but the expected ROM
  (exact size + SHA1) before writing a byte; every run rewrites all four files; the fixture pins
  dimensions and content hashes, never pixels. The table generator requires the disassembly's
  dumper facts, the ROM, and the committed reference PNGs to agree pixel-for-pixel before it
  emits. Test baseline 46 → 54; parser suite 169 → 214. See
  [`tile-graphics.md`](tile-graphics.md), [`../contracts/tile-graphics.md`](../contracts/tile-graphics.md),
  [`../engine/tile-graphics.md`](../engine/tile-graphics.md).

- **ROM extraction tool** ⬜ → ✅ and **Asset acquisition** ⬜ → ✅. Delivered by the tile-graphics
  work above: the first-start flow now runs end to end — presence check, native ROM prompt, real
  extraction, normal startup — so a player's first launch needs nothing but their own ROM. The
  audio byte spans (sound driver + song data, consumed by the virtual machine) are extracted by
  the same module once the audio backend fixes their output path; they ride the audio features.
  See [`asset-acquisition.md`](asset-acquisition.md).

- **Playing-field wipe patterns** ⬜ → ✅. The 18 × 10 field geometry and the wipe schedule that
  redraws the field one row per frame, ported as four header-only constants and the counter→row
  closed form `playingFieldRowForWipeCounter` (`src/data/playing_field.h`) — the schedule is a
  mapping, not stored patterns, and the original's addresses stay off the port surface. Constants
  and the raw address-triple fixture are generated from the disassembly by
  `tools/asm_parser/parse_playing_field.py`. Test baseline 42 → 46; parser suite 140 → 169. See
  [`playing-field.md`](playing-field.md), [`../contracts/playing-field.md`](../contracts/playing-field.md),
  [`../engine/playing-field.md`](../engine/playing-field.md).

## 2026-08-06

- **Scoring tables** ⬜ → ✅. The line-clear award table (`kLineClearScores`, 40/100/300/1200 with
  the minted `LineClearKind`), the bonus-ending tiers (`kBonusEndings`, rockets at 100k/150k/200k),
  the transcribed constants (`kLevelCap` 20, `kTypeBLineGoal` 25, `kSoftDropPointsPerRow` 1,
  `kScoreSaturation` 999 999), and the four pure functions — `lineClearAward`, `softDropAward`
  (the original's minus-one quirk kept), `rocketSpriteForScore`, `shouldLevelUp` (the 1000-line
  cutoff kept) — ported to `src/data/scoring.{h,cpp}`. Every score decodes from the ROM's BCD wire
  format to plain decimal; tables and the raw-byte fixture are generated from the disassembly by
  `tools/asm_parser/parse_scoring.py`, which cross-checks the base scores across their three
  independent sites. Test baseline 35 → 42; parser suite 104 → 140. See
  [`scoring.md`](scoring.md), [`../contracts/scoring.md`](../contracts/scoring.md),
  [`../engine/scoring.md`](../engine/scoring.md). (The Systems-layer scoring flow doc, when it
  comes, is `scoring-system.md`.)

- **Gravity / frames-per-drop table** ⬜ → ✅. The 21-entry per-level drop-interval table
  (`kFramesPerDrop`, levels 0–20) and the lookup that reads it (`framesPerDrop(level, heartMode)`)
  ported to `src/data/gravity.{h,cpp}` — the first data unit with a gameplay-math consumer rather
  than a rendering one. The lookup mirrors the original exactly: heart mode shifts the index up ten
  levels and caps at 20, the normal path applies no cap, and out-of-range levels assert rather than
  invent a result. Rows and the raw-byte fixture are generated from the disassembly by
  `tools/asm_parser/parse_gravity.py`. Test baseline 31 → 35; parser suite 80 → 104. See
  [`gravity.md`](gravity.md), [`../contracts/gravity.md`](../contracts/gravity.md),
  [`../engine/gravity.md`](../engine/gravity.md).

## 2026-08-05

- **Character map** stays ✅ — the tile is now a named glyph. `CharTile`
  (`enum class : uint8_t`, 47 named glyphs) is generated from the same
  `charmap.asm` source; `CharmapEntry`, the exact lookup, and the encoder all
  carry it, so consumers read `CharTile::LETTER_A` instead of `0x0A`. The test
  fixture keeps raw bytes so the sweep pins every enumerator's value. Test
  baseline 30 → 31. See [`charmap.md`](charmap.md),
  [`../contracts/charmap.md`](../contracts/charmap.md),
  [`../engine/charmap.md`](../engine/charmap.md).

- **Sprite layout grids (+ PieceKind)** ⬜ → ✅. The five shared (y, x) offset grids the sprite
  renderer walks (`kSpriteGrid4x4` / `1x8` / `7x2` / `8x4Notched` / `3x3`, 150 bytes) ported as
  header-only `constexpr std::array<SpriteGridOffset, N>` in `src/data/sprite_grids.h`, generated
  with their test fixture from the disassembly by `tools/asm_parser/parse_sprite_grids.py`. The same
  work resolved the deferred `PieceKind` enum (`L, J, I, O, S, Z, T`) in `include/kirpich/piece_kind.h`
  and retyped `Piece::kind()` to return it. The checklist's "piece rotation matrices" name was a
  misnomer — these are shared sprite geometry, not per-piece rotation data. Test baseline 24 → 30. See
  [`sprite-grids.md`](sprite-grids.md), [`../contracts/sprite-grids.md`](../contracts/sprite-grids.md),
  [`../engine/sprite-grids.md`](../engine/sprite-grids.md).

- **Character map** ⬜ → ✅. The 47-entry `charmap.asm` sequence→tile table ported as a
  `CharmapEntry` table with exact-sequence lookup (`getCharmapTile`) and an RGBDS greedy-longest-match
  text encoder (`encodeCharmapText`) — the `.”` ligature encodes to a single tile, and the digits map
  to their own tile indices as a guarantee the score renderer can rely on. The table and its test
  fixture are generated from the disassembly by `tools/asm_parser/parse_charmap.py` (non-ASCII bytes
  emitted as `\xHH` escapes so it compiles identically everywhere), and the shared parser helpers
  moved to `tools/asm_parser/common.py` with the core-enums parser's output byte-for-byte unchanged.
  Test baseline 17 → 24. See [`charmap.md`](charmap.md), [`../contracts/charmap.md`](../contracts/charmap.md),
  [`../engine/charmap.md`](../engine/charmap.md).

## 2026-08-04

- **Core enums** ⬜ → ✅. The seven core type surfaces (`GameState`, `GameType`, `MusicType`,
  `SerialRole`, `SerialClockMode`, `SerialState`, `Piece`) ported as header-only types in
  `include/kirpich/`; the serial constants and the value fixture are generated from the disassembly
  by `tools/asm_parser/parse_core_enums.py`, the rest hand-written and drift-checked against it.
  Test baseline 9 → 17. See [`core-enums.md`](core-enums.md), [`../contracts/core-enums.md`](../contracts/core-enums.md),
  [`../engine/core-enums.md`](../engine/core-enums.md).
- **Build system** ⬜ → ✅. Feature document written; the CMake project, dependency configuration,
  and target graph build clean and pass the test suite on all five targets. See
  [`build-system.md`](build-system.md).
- **Distributable build** documented; stays ⬜. The shipping gate (the empty-asset clean check) and
  the development/ship asset-root switch are in place; the packaging target and the lean link
  configuration are designed and not yet built. See [`distributable-build.md`](distributable-build.md).

## 2026-08-03

- **Polyrhythm engine adoption** (new) ⬜ → ✅. Engine consumed as a submodule at `d4a6091` via
  `add_subdirectory(engine)` + `retropp::engine`; build and smoke suite green against it. See
  [`engine-adoption.md`](engine-adoption.md) and `../DESIGN.md` §12.
- **Platform abstraction facade** ⬜ → ❌. Superseded by engine adoption; the port-local SDL3
  facade was deleted, since the engine provides platform, windowing, and rendering and the port
  may not declare its own SDL3.
- **Logging** ⬜ → ✅. Resolved as direct spdlog use — the engine exposes no logging surface and a
  wrapper adds nothing at this size. No separate deliverable.
- **CPU virtualization** ⬜ → 🟫. Dropped as port-side work: the engine owns the VM host and its
  preset routines. See [`cpu-fidelity.md`](cpu-fidelity.md).
- **Tick scheduling** ⬜ → 🟫. Dropped as a separate feature; the engine run loop is the scheduler.

## 2026-06-10

- **Test harness** ⬜ → ✅. GoogleTest wired into CTest via `gtest_discover_tests()`;
  `tests/smoke_test.cpp` adds three cases (arithmetic, string comparison, C++20 designated
  initializers). First non-zero test baseline: 3 passing.

## 2026-05-15

- **Whole-project feature registry seeded.** Data, state, systems, rendering, and integration
  features registered as pending in `../FEATURES.md`.
- **Continuous integration scope expanded** ⬜ → ⬜. Was three targets (macOS, Linux, Windows); now
  five (adds Linux ARM64 and Windows ARM64). See [`ci.md`](ci.md).
- **ROM extraction tool scope reduced** ⬜ → ⬜. Folded into
  [`asset-acquisition.md`](asset-acquisition.md) rather than carrying its own document.
- **CPU virtualization** registered as pending. Prerequisite for randomization and the chiptune
  audio backend.
- **Chiptune audio backend** registered as pending. Replaces the originally-planned native audio
  driver and music engine. Chiptune only — no audio-file replacement backend.
- **Anti-channel-stealing** registered as pending. Ships as a user-toggleable option, off by
  default.
- **Asset acquisition scope reduced** ⬜ → ⬜. Single canonical asset path; no swappable packs, no
  manifest, no fallback chain.
- **Display options scope amended.** All four now explicitly require the SDL_GPU backend; the
  simpler renderer path is insufficient. No status change.
- **Build system** implementation delivered — CMake project and dependency configuration land; the
  binary builds clean on macOS and exits 0. Status stays pending until its feature document is
  written.

## 2026-05-14

- Initial registry seeded — infrastructure features registered as pending.
- All four display options registered as pending; design locked in `../DESIGN.md` §7.
