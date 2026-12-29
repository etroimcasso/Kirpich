# Rebindable controls

**Status:** Complete — the bindings, their save document, the default controls, and the controls screen the settings page opens.

A player can choose which keyboard key and which controller button stands for each of the Game Boy's eight buttons — Up, Down, Left, Right, A, B, Start and Select. The choice is kept across launches, in its own save document beside the settings.

## Bindings belong to the Game Boy's buttons

The game reads its input as actions — rotate, shift, soft drop, and a separate set for walking menus — but several actions share a button: A rotates the piece clockwise and confirms a menu choice; Down drops the piece and walks a menu cursor. Binding the eight **buttons** rather than the fifteen actions keeps those pairs together, so moving A moves both meanings and a player cannot end up with confirm on one key and the clockwise rotation on another, or a soft drop on one key and menu-down on another.

| Button | What it does |
|---|---|
| Up | walks a menu up (gameplay leaves it free) |
| Down | soft drop; walks a menu down |
| Left / Right | shifts the piece; walks a menu sideways |
| A | rotates clockwise; confirms |
| B | rotates counter-clockwise; goes back |
| Start | pauses; starts; advances |
| Select | toggles the next-piece preview and heart mode; on a controller, moves between the rows of a screen with text fields |

Each button has exactly one key and one controller button. The engine's action map is built from the eight bindings, so there is one place a binding is written and every action reads it.

**On a touchscreen each button is also an on-screen control.** On Android the Game Boy's buttons are drawn on the screen while a finger is in use, and each control carries every action its button does, through the same table: the on-screen A rotates and confirms. The on-screen controls are not rebindable — this screen binds keys and controller buttons — and the on-screen Select moves between a screen's text fields as a controller's Select does ([`android.md`](android.md#the-buttons-on-the-screen)).

**Tab moves between a screen's text fields.** The move between rows is an action of its own, `NextField`, on Tab and on whichever controller button Select is bound to. The request: *"use the Actions system the engine provides to define a field move action just for that, and assign it to tab and the same button as select"*. Select's key is left out, because by default it is Backspace: in a field it deletes, and on the row beside a field it would walk back in. Tab is not one of the eight bindings and is not shown on the controls screen.

## The defaults

Arrows, X for A, Z for B, Enter for Start and Backspace for Select on the keyboard; the d-pad, the printed A and B, Start and Select on a controller — the emulator convention. A player who never opens the controls plays with these. While a text field is being written, and on the top-score name entry, the keys that type — X, Z and Backspace by default — type, and the keyboard acts with Enter, Tab, Escape and the arrows.

## Changing a binding

- **A key or button another Game Boy button holds swaps with it.** Taking Z for A gives B the old X. Every key and every controller button stands for one Game Boy button at most, so one press is never two buttons, and no button is ever left without a binding.
- **Escape is never bound.** It backs out of choosing a new binding, and out of a text field, opens the icon editor's menu and pauses and unpauses a round (`LeaveField`), so it cannot also be one.
- **Controller buttons are bound by where they sit.** The defaults name the face buttons by their printed letter, and that letter is on the east button of a Nintendo pad and the south button of an Xbox pad. The first time a player binds a controller button, every lettered binding becomes the position it has on the pad they are holding, so from then on each binding means the same physical button on every pad.

## The save document

`controls`, version 1: the eight bindings in button order. A document that is not a complete, usable set — the wrong length, a key that does not exist, Escape, a controller button the engine does not know, or one key bound to two buttons — is set aside rather than read in part, because a partial set can leave a button that nothing presses. The defaults stand in, and the file is left where it is.

## The fullscreen shortcut

Alt+Enter (Cmd+Enter on macOS) toggles fullscreen, and Enter is also a Game Boy button — Start, unless the player moved it. While the shortcut is held, whichever button Enter is bound to is held back, so going fullscreen never also starts a round or pauses one.

## The settings page

The first settings page reads **Display**, **Palette**, **Controls** and **Exit Game**. Display opens a screen holding fullscreen and the window size; Palette opens a screen holding the palette selector, a swatch of the palette's four colors, and the seven pieces drawn in it, so a player sees the game's own art in the palette before leaving. Controls opens the controls screen.

On Android, **Controls** is dimmed and opens nothing while no controller is connected. The controls screen binds a key or a controller button, and a player with neither — a phone with its touchscreen alone — would tap a cell and wait for a press that cannot come, with no way out of the wait. Connecting a controller brings the row back, and the screen then works as it does anywhere.

## The controls screen

The eight buttons stand in rows, one per line, with a **key** column and a **pad** column beside them, and **restore defaults** stands below them. The arrows move a cursor between the cells; B goes back to the settings page.

- **A or Start on a cell waits for a press of that cell's kind** — a key in the key column, a controller button in the pad column. The cell reads `...` while it waits, and the bottom of the screen says `press a key` or `press a button`, with `esc cancels` under it.
- **The press is bound at once.** It works the moment it is bound and is saved as it is made, so a player who rebinds and quits keeps the binding. A key or button another Game Boy button holds swaps with it, as above.
- **Escape leaves the binding as it was**, in either column.
- **A press of the other kind is ignored** — a controller button while a key cell waits, a key while a pad cell waits, or a mouse button — and the cell keeps waiting.
- **The key just bound does nothing more until it is let go.** It may mean something new the moment it is bound — the key bound to A is now A — so it would otherwise act on the screen as if it had been pressed again: start another wait, or, taken from B, leave the screen. The screen waits until nothing is held before it reads input again. Restoring the defaults waits the same way, since the key that answered may mean something else under the defaults.
- **Any controller button can be bound,** shoulders, triggers and stick directions included. The shoulders undo and redo in the icon editor until one is bound to a button, which it then is and nothing else. The player's own pad decides only what the names say.
- **The mouse works the same cells.** Moving it onto a cell puts the cursor there, and onto a button's name keeps the column; a click on a cell waits for a press for it, and a click on **restore defaults** asks. The back arrow at the top left, drawn while the mouse is over the screen and nothing is awaited, and the right button go back to the settings page. A click never binds and never ends a wait.
- **Restore defaults puts every binding back** to the controls the game ships with, keys and controller buttons alike — after asking. A or Start on it asks `restore every key and button`, the way the settings page's reset rows ask, opening on `no`; `yes` restores and saves at once, and `no` or B leaves everything as it was. When the bindings already are the defaults there is nothing to restore: the row is dimmed, the way a locked achievement is, and pressing it does nothing.

### How the cells read

Each name fits five cells, in the game's font: lowercase letters, digits, a period and a hyphen.

- **Keys:** letters and digits as themselves; short names for the common keys — `enter`, `esc`, `bksp`, `tab`, `space`, `up`, `down`, `left`, `right`, `lshft`, `rshft`, `lctrl`, `rctrl`, `lalt`, `ralt`, `lmeta`, `rmeta` (the Windows or Command keys), `caps`, `ins`, `del`, `home`, `end`, `pgup`, `pgdn`, `f1` to `f12`, the keypad as `kp0` to `kp9`, `kpent`, `kp.`, `kp-`, `kpadd`, `kpmul` and `kpdiv`, the minus key as `-` and the period key as `.`. Any other key reads `k` and its number, because the font has no other punctuation to name it with.
- **Controller buttons** read as they are printed on the pad that is connected: the face buttons by their letter, so the same position reads `a` on a Nintendo pad and `b` on an Xbox pad; shoulders and triggers as `lb` / `rt` on an Xbox pad, `l1` / `r2` on a PlayStation pad and `l` / `zr` on a Nintendo pad; then `start`, `selct`, `home`, `share`, the d-pad by direction and the sticks as `lsup`, `rslft` and the like. PlayStation pads have symbols rather than letters, which the font cannot draw, so their face buttons read with the Xbox letters. With no pad connected, the names are the Xbox ones.
