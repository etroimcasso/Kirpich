# Menu screens

**Date:** 2026-08-16

**Status:** Complete. The mouse added 2026-12-20.

## Concept

The pre-game flow a player moves through before a round: the config screen (which lays out the game-type and music-type cursors), the game-type and music-type selectors, and the Type A, Type B and Type C difficulty pickers. Each screen is one game state, so each is a free function the frame dispatcher runs once per frame, matching the shape of the piece, line-clear, and scoring systems. This unit also delivers the first real installs into the dispatch table (the dispatcher shipped with every slot stubbed) and the menu half of the input vocabulary.

## Design decisions

**Free functions on `GameContext`, role-named.** The original's state labels are numeric slots; the port names each by role (`selectGameType`, `initTypeADifficultyScreen`, …). No handler owns state — everything read or written lives on the game-state aggregate.

**A semantic menu vocabulary bound to the gameplay buttons.** The screens read `MenuUp`/`MenuDown`/`MenuLeft`/`MenuRight`/`Confirm`/`Back` rather than raw buttons. Each binds to the same physical source as its gameplay counterpart — Confirm to the A button (shared with rotate-clockwise), Back to B (shared with rotate-counter-clockwise), the directions to the movement / soft-drop sources — with the up direction, unused in gameplay, taken by `MenuUp`. A single press fires both the gameplay and the menu action; this is harmless because a state runs only one handler family. The alternative — reusing the piece actions directly in menu code — was rejected: it would tie menu meaning to gameplay names and obscure which press a screen actually reads.

**The cursor blink dissolves into one helper.** The original folds two unrelated things into one routine — reading the pressed buttons and blinking the cursor. The port already delivers the pressed set through the frame's joypad snapshot, so the helper (`blinkCursor`) keeps only the blink: gated on the frame timer, toggling (not setting) the cursor's visibility so a same-frame visibility write composes.

**Two behaviors the original's structure hides, verified against the source and preserved:**

- **The difficulty-init and config screens cue the menu-move sound on entry.** Each enters the cursor-placement helper at its top, which cues the sound; the config screen cues it once, the Type B difficulty init (placing two cursors) cues it as it seeds each. The original notes the cue may not audibly play — whether the driver consumes it is the audio system's concern — so the port writes the cue faithfully and leaves that question to the audio work.
- **The Type A level picker does not unhide its cursor as it leaves.** Its transitions write the next state only; the Type B pickers unhide theirs. The asymmetry is in the original and is preserved.

**The top-score refresh is a seam.** The difficulty screens call the original's top-score refresh where the port takes an optional hook (`TopScoresRefresh`). It has no simulation effect here — the rows it stages are consumed by the renderer — so it defaults to a no-op; the host binds each mode's real refresh through the installer, and the tests pass a probe to confirm the seam fires at the right point.

**The screens take the mouse, as the cartridge's own screens.** The owner's ask: *"i just want the settings screens and the game mode screens, hi score input, etc to be mouse capable. We leave the gameplay screens alone"*. These are the cartridge's screens, drawn from its stored tilemaps with its cursor sprites, so they take the mouse the way the title screen does: a step ahead of the buttons that changes state, and no change to the picture — no back arrow, no new art. What a click does is the press it stands for:

- A click on another choice of the section the cursor is in moves the cursor there, exactly as the pad does: the same TINK, the same top-score refresh, the same change of music on the music screen. A click on the cursor's own choice was Start at first, so a player picked with one click and went with a second; with the forward arrow (below) it does nothing on the one-player screens.
- A click on a choice of the screen's other section steps into that section, as Confirm or Back does, with the cursor on the choice clicked: the music box from the game type and back, the height box from the Type B level and back, the rise box from the Type C level and back. Without it a mouse could not reach the music, the height or the rise from the box before them.
- Moving the mouse alone does nothing. On the title screen moving onto an item moves the cursor; here it would play the music of every choice the mouse passed over and refresh the top scores on every level.
- The right button is Back wherever B is Back. On the game-type screen that is the title screen, which the owner confirmed (*"yes"*) when asked whether a stray right click there should leave the menu.
- A choice is found where its cursor is drawn — the cartridge's coordinate tables and the shape of the cursor sprite, a digit's one cell or a label's whole word — so no geometry was added for the mouse. The rise values have no cursor; each compartment is the sixteen pixels its cell is centered in, which hold a two-digit value whole.
- In two-player play the music screen is the master's, and a click on its cursor's choice confirms it (there is no forward arrow there). On the height screen each copy clicks its own cursor's heights, as each walks its own with the pad; the master's click on its cursor's height starts the round, and the slave's starts nothing, since the slave has no Start there.

The owner approved all of this before it was built (*"yeah that sounds like a good starting point"*).

**The selection screens have a back and a forward arrow.** The owner, 2026-12-20: *"that 1P screen, with the game type and music type, needs the back button when the mouse is there AS WELL as a forward button on the bottom right, that is only visible when the mouse is over like the others, but UNDIMS when the two selections have been made"*. Built that way first — the forward arrow dim until a game type and a music had been chosen — and then changed on seeing it: *"looks like that next button can work without having to select anything first, so the defaults that are selected can work too, get rid of the part where if you click on the thing after it's alreaty activated, it takes you to the next screen, and make that forward arrow shrink and grow so the player can see it, so have it scale up and down in place, and always been available to click, with Game A and Music A the defaults if you just click"*, *"make it always visible ONLY if there's a mouse cursor"*, and then *"the level / height screen needs the same treatment, wth the buttons"*. So, on every one-player selection screen — the game type and music, and the level, height and rise:

- The back arrow is the shared one, at the top left while the mouse cursor is over the picture, doing what B does.
- The forward arrow is its mirror at the bottom right, shown on the same terms, always available, and growing and shrinking in place so the player sees it. It is Start with whatever is chosen: Type A and music A on a first visit, which the boot already seeds, so a player who just clicks it plays the defaults.
- A click on the choice the cursor is already on does nothing: the forward arrow is the way on, and a second click on a choice no longer starts anything.
- The forward arrow is a shared component of its own, so the next screen with a way on can take it.
- The two-player music and height screens, which the owner did not name, have neither arrow and keep a click on the cursor's choice as the master's Start.

**The config-screen body is separately callable.** The demo-start and two-player paths enter the config screen partway through, so its body (`loadConfigScreenBody`) is split from the state entry (`initConfigScreen`, which adds only the serial-register reset those other paths do differently).

## Implementation details

- `src/systems/menu_screens.{h,cpp}` — twelve state handlers (the config screen, the game-type, music and third-section selectors, and the init and pickers of each difficulty screen) plus `loadConfigScreenBody`, the shared helpers (`positionMusicTypeSprite`, `switchMusic`, `updateDigitCursor`, `blinkCursor`, `loadSceneSprites`, `clearOamObjects`), the mouse's hit tests (`cursorArea`, `cursorChoiceAt`, `musicTypeAt`, `riseChoiceAt`), and `installMenuScreenHandlers`. Each picker's buttons and mouse share one set of moves (`moveGameType`, `moveMusicType`, `moveDigit`, `moveRise`), so the two cannot drift apart.
- `src/state/selection_screens_state.h` — `SelectionScreensState`, `GameContext::selectionScreens`: whether the mouse is here. `src/systems/forward_button.h` and `src/render/components/forward_button.{h,cpp}` — the shared forward arrow and its swell; the render callback in `src/main.cpp` draws it and the back arrow while `selectionArrowsShown`.
- `src/render/config_section.{h,cpp}` — `configSectionChoiceAt`, the third section's two labels for the mouse.
- `src/systems/two_player_setup.cpp` — the two-player music screen's confirm on a click, and the height screen's clicks on a copy's own heights.
- `include/kirpich/action.h` — the six menu actions.
- `src/systems/input.cpp` — `defaultActionMap` and `heldActions` extended with those six.
- The cursor slots are slot 0 (music / first digit cursor) and slot 1 (game-type / second digit cursor). Cursor positions come from the coordinate tables in `src/data/misc.h`; cursor sprites from the scene lists in `src/data/scene_sprites.h`.
- Digit cursors set their sprite to the digit for the selected value (digit 0 is sprite $20).
- The music-type value ($1C–$1F) is the cursor tile; `switchMusic` maps it to a song cue, with $1F ("off") mapping to the stop-all cue.
- Tests: `tests/test_menu_screens.cpp` — the device-free cases (config init, each selector, both difficulty grids, the inits, and the blink/installer/action-adapter, full-grid sweeps for every selector), and `MenuScreensMouse`: the hit tests, each screen's clicks and right button, the third section, and a mouse that moves without clicking. The Type C screens' clicks are in `tests/test_type_c_screens.cpp` (`TypeCScreensMouse`), the two-player screens' in `tests/test_two_player_setup.cpp`. The forward arrow's own cases are in `tests/test_forward_button.cpp`.

## Open questions / future work

- Whether the LCD-off → load → LCD-on blank frames each init runs are shown is a later presentation decision; the simulation carries no effect from them.
