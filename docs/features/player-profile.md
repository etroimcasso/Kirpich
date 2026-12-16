# Player profile

**Date:** 2026-12-16
**Status:** In progress

## Concept

A player has a profile: a name they go by, an icon they draw, and a few figures from their own records. It is what another player sees of them — *"so you *know* when you're gonna lose"* — and what a room of several players needs before it can show who is in it. It comes ahead of the room and is useful without one: *"we should work on the profiles and the user icon pixel editor first"*.

The request: *"so we'll need in the profile a Username, the icon, and then stats pulled from their stats, with the primary one being "All-time score" and "Total Achievements" to start"*, and then *"maybe total playtime should be another one there, ALL TIME PLAY TIME"*.

The profile, its screens, its document and the icon editor are built. The profile crossing to the other player, and the names and icons on the two-player screens, are the rest of the feature.

The guide is [`../engine/player-profile.md`](../engine/player-profile.md).

## Design decisions

### A third group on the connection menu

*"The 2P page will gain a third header for (User) with the items Profile and Settings"*. The menu two-player Start opens has **Connect**, **Host** and **User**, each a heading over two rows. **Settings** waits dimmed until it has something behind it: *"keep a space for the settings option, but don't display it at the moment. So I guess that means place a dimmed, disabled Settings item under Profile"*. That is the rule **Room** already follows ([`connecting.md`](connecting.md#the-menu-three-groups-and-rows-for-later)), and the cursor steps over both.

### The Profile screen shows, and one row edits

*"the top header is "Profile" then the profile image, centered. If it's not been edited, it's the Mario face. Then there's Username, the two stats I mentioned, and then at the bottom of the page, always, is "Edit Profile," which then brings you to a screen with a menu: Username / User Icon / Exit"*. Everything on the page but **Edit Profile** is there to be read, so it is the one row the cursor stands on. **Exit** is the menu's last row, as a way out is on the game's other menus, and B goes back too.

A profile needs no creating. A player who has never opened it has one, with no username set.

### A username is eight characters, on the name wheel

*"we will also allow usernames of up to 8 letters"*. It is written in the game's one text field, by the pad and the keyboard at once, and takes the characters a saved rotation's name does: letters, digits, a period, a hyphen and a space. The two names share one wheel, so a press means the same thing in each. Every empty place shows an underscore, as the address and password fields do, so the screen says a name can be eight long. A name of nothing but spaces sets no username.

### Not having a username is a state, and looks like one

*"if the player hasn't set a usernmae, it should be a special state that says it's not set, so the UI knows"*. The profile holds either a username or nothing, rather than a blank name a screen would have to recognize. While there is none the profile reads **PLAYER**, and its picture is a question mark: *"the user icon is a question mark, and the user name is just "Player""*. The figures show either way.

### The figures are read, never stored

The score, the achievements and the time played come from the statistics and the achievements each time the screen is drawn. Keeping copies in the profile was rejected: the profile, the statistics pages and the records would be three places that could disagree. The time is the time played in rounds, pauses left out, rather than the time the program has been open, because it says how much a player has played.

### Short labels, with the figure at the right

`ALL-TIME SCORE` is fourteen characters and a score can be ten digits, which is wider than the twenty-character screen. Two shapes fit: the full label on a line with its figure on the next, or a short label and its figure on one line. The second was chosen — *"short labels right-aligned"* — because it is how the All Time statistics pages already read. The three figures stand under one `ALL-TIME` line, centered, with the title screen's underline a pixel below the letters, so the words are still on the screen.

### The face stands in until an icon is drawn

On the Profile screen an icon that has never been drawn is Mario's face, once the player has a username. In a two-player game it is the face of the player's role: *"role's face if the icon has never been edited"*. Mario's face for everyone was the alternative, and it would have put Mario in Luigi's box.

### The icon is shades, not colors

The icon is 16 × 16, the size of the two faces it takes the place of, in the four shades every palette has. It stores which shade each pixel is, so it is drawn in the palette of whoever is looking at it.

### The tools stand beside the canvas

*"the dpad moves the cursor, A paints, B cycles the shade, select moves between the editor and the tool selector, tools are pencil, erase, and paint bucket / fill"*. The tools could have had a screen of their own, with the canvas larger; a sidebar was chosen — *"sidebar it is, 16 by 16 icons with 8 px gaps to start, see how it looks"* — so the drawing stays in view while a tool is picked. A pixel of the icon is eight on the screen, which is one tile, and leaves the sidebar the 32 pixels its icons need.

### The cursor carries the shade, and the mouse moves the same one

*"The cursor for drawing needs to retain the current shade, and the editor needs to allow for mouse-based cursor movement AND controller movement"*. There is one cursor, drawn in the shade a press would lay down, with a ring of the opposite shade inside it so it never disappears into the drawing. The pencil's tip and the paint the bucket pours are in that shade too: *"the color the paint bucket is pouring should match the currently selected palette color as well, and the tip of the pencil should too"*. Whichever of the pad and the mouse moved last places it. A drag fills in the pixels between, because a hand moves faster than a pixel a frame.

### The palette preview is the canvas's alone

*"the editor should allow you to change the palette it's currently being viewed in *without* changing the global palette colors"*. An icon is seen in other players' palettes, so the palette item steps the canvas through every palette the player has, starting from their own. The rest of the screen keeps the player's palette, and the Palette setting is never written. The item's own icon shows which: *"have 4 of the dots each be one of the colors of the palette"*. The lightest one has a ring, because its color is often the background's.

### The grid is there when it is wanted

*"the editor needs a button to show / hide a pixel grid, put it below the palette icon, and have it dimmed when not enabled"*. Its lines are drawn faintly over the canvas, each pixel's in the opposite end of the palette from its own shade, so they show on every color without hiding the drawing.

### The editor opens on the face it replaces

A player who has drawn nothing starts from Mario's face rather than an empty canvas. The face is the game's art, so its pixels are read from the sheet extracted from the player's own cartridge and are in no file of this repository.

### Nothing is kept until it is saved

*"you leave the editor from a Start menu that asks if you want to Save, Revert, Or Exit (which then has the yes / no confirmation the palette editors do when you try to leave without saving first). Revert has the same confirmation"*. Saving on the way out, with no menu, was the alternative, and it would have made a drawing nobody wanted the player's icon. **Save** and **Revert** are dimmed while there is nothing to save, and **Exit** asks only when there is. The heading carries an asterisk while the drawing is not saved, as the palette and rotation editors' do.

The question is one component, its picture and its buttons together: *"the confirmation dialog should already be a reusable component, but if not ,it needs to be"*. The palette editor, the rotation editor and the Controls screen ask through the same one.

## Implementation details

| What | Where |
|---|---|
| The profile and its document | `src/state/player_profile.{h,cpp}` — `PlayerProfile`, `Username`, `ProfileIcon`; document `"profile"`, version 1, 73 bytes |
| The figures | `src/systems/profile_figures.{h,cpp}` — `profileFigures`, over `lifetimeTotals` and `achievementsUnlocked` |
| The menu's `user` group | `ConnectMenuRow::PROFILE` and `SETTINGS`, `connectMenuRowSelectable`, `returnToConnectMenu` (`src/render/screens/connect/`) |
| The states | `PROFILE` (`$6C`), `EDIT_PROFILE` (`$6D`) and `ICON_EDITOR` (`$6E`) in `include/kirpich/game_state.h` |
| The screens' logic | `src/render/screens/profile/profile.{h,cpp}` — `openProfile`, the two handlers, `ProfileWiring`; their state, `ProfileScreenState`, is a member of `GameContext` |
| The pictures | `src/render/screens/profile/screen.{h,cpp}`, `mario_face.{h,cpp}`, and `layout.h`, which holds every word and position |
| The icon editor | `src/render/screens/icon_editor/` — `IconEditorState` (a member of `GameContext`), `IconEditorWiring`, `openIconEditor`, the tools in `applyIconTool`, and its canvas, sidebar and tool icons |
| The icon's picture | `ProfileIcon` (`src/render/components/profile_icon.{h,cpp}`) over an `IconSheet` (`src/render/icon_sheet.{h,cpp}`) |
| The canvas's tiles and colors | `TileAtlas::solid` (`src/render/solid_cells.h`), `TileAtlas::preview` and `updatePreviewPalette` (`src/render/tile_atlas.{h,cpp}`) |
| The face as pixels | `marioFacePixels` (`src/render/face_pixels.{h,cpp}`) |
| The mouse | `PointerState` and `pointerState` (`src/systems/input.{h,cpp}`), through `GameStateDispatcher::tick` |
| The question | `src/systems/yes_no_question.{h,cpp}`, with its picture in `src/render/components/yes_no_question.{h,cpp}` |
| The name's wheel | `kNameWheel` in `src/systems/text_field.h`, which a rotation's name shares |
| Typed text | `profileNaming`, joined by `textFieldFocused` (`src/systems/text_input.h`) |
| The host | `src/main.cpp` — the load, the icon's upload, the two wirings and their saves, the screens' frames |
| Tests | `tests/test_player_profile.cpp`, `tests/test_profile_screens.cpp`, `tests/test_icon_editor.cpp`, `tests/test_profile_icon.cpp`, `tests/test_yes_no_question.cpp` |

## Open questions / future work

- **The profile on the link.** Each player sees the other's card — the icon, the name and the figures — while they connect: *"_____ wants to join"*. A joiner with no username is *"A player (IP address) wants to join"*, with the question mark, the name **Player** and their figures on the card. The address waits on the engine naming a copy that dials in.
- **The names and icons on the two-player screens.** The username in place of MARIO and LUIGI, and the icon in place of the face.
- **What Settings holds** under **User**.
