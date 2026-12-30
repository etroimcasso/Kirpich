# Input

How the game reads input, how the player's controls become the bindings the engine samples, and what to edit to change either. The behavioral specification — what the original game does, line by line — is in [`../contracts/input.md`](../contracts/input.md); the design rationale is in [`../features/input-layer.md`](../features/input-layer.md) and [`../features/controls.md`](../features/controls.md).

## Where it lives

| File | Holds |
|---|---|
| `src/systems/input.h` / `.cpp` | The `kirpich::systems` input surface — `JoypadState` and `kTypedPerTick`, `PointerState` and `pointerState`, `InputSystem`, `keyRepeatFire` and its constants, `heldActions`, `defaultActionMap`. |
| `src/state/platform.h` | What the platform is like where a law depends on it — `kWindowIsTheScreen`, `kFingerIsThePointer` and `kControlsOnTheScreen`, each true on Android and false on the desktop, read by the laws that depend on them as a defaulted last parameter. |
| `src/state/controls.h` / `.cpp` | The player's controls — `GbButton`, `ButtonBinding`, `Controls`, `kDefaultControls`, `kCancelKey`, `kNextFieldKey` — and their save document. |
| `src/systems/controls.h` / `.cpp` | What a Game Boy button means to the game — `actionsFor`, `touchSourceFor`, `actionMapFor`, `actionsOnKey` — and the two rebinding calls, `assignKey` and `assignPad`. |
| `src/systems/touch_controls.h` / `.cpp` | `touchControlsFor`, the Game Boy's buttons drawn on the screen for a finger ([The buttons on the screen](#the-buttons-on-the-screen)). |
| `src/systems/controls_screen.h` / `.cpp` | The Controls screen's logic: the press capture, the binding, and the release guard. |
| `src/systems/text_field.h` / `.cpp` | `TextField`, the field the pad and the typed text write together, and `textFieldFrame`, a frame of input on one. |
| `src/render/components/text_field.h` / `.cpp` | A field's picture ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)). |
| `src/systems/number_entry.h` / `.cpp` | `NumberEntry`, a number held to a range that the pad, the typed digits and the mouse enter together, and `numberEntryFrame`, a frame of input on one. |
| `src/render/components/number_entry.h` / `.cpp` | An entry's picture, and what of it the mouse is over ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)). |
| `src/systems/selector.h` / `.cpp` | `changeSelector` with `selectorPress` or `selectorClick`: the whole input of every option row. Left and Right step its options with an end stop at each end, a press of several options - the rotation editor's Up and Down - clamps at the end, a click on one of its arrows steps that way, up and down arrows included where a row has them, and a click on its words cycles to the next. Its picture is `src/render/components/selector.h` ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)). |
| `src/systems/text_input.h` / `.cpp` | `textFieldFocused`, whether the host declares text input this tick. |
| `include/kirpich/action.h` | The `Action` enum — the game's input vocabulary: the five piece-control actions, Start and Select, the six menu actions, `NextField`, `LeaveField`, `Undo` and `Redo`. |
| `tests/test_input.cpp`, `tests/test_controls.cpp`, `tests/test_touch_controls.cpp`, `tests/test_controls_screen.cpp`, `tests/test_text_field.cpp`, `tests/test_number_entry.cpp`, `tests/test_text_input.cpp`, `tests/test_game_state_dispatcher.cpp` | The behavioral tests; the last pins the typed text's and the mouse's way through the frame. |

The engine (Polyrhythm) owns physical polling, debounce, and per-tick sampling; it delivers input as action state keyed by the game's own `Action` enum. This layer turns that per-tick state into the held/pressed pair the game logic reads and hosts the shared key-repeat core.

## The surface

```cpp
namespace kirpich::systems {

// The mouse this tick. `cursor` and `moved` mean something only while `onScreen` is set.
struct PointerState {                // defaulted ==
    retropp::Vec2i cursor{};
    bool           onScreen = false;   // over the screen, not a margin or another window
    bool           moved    = false;   // somewhere it was not on the last tick
    bool           held     = false;   // the left button is down
    bool           clicked  = false;   // ...and was not on the last tick
    bool           rightClicked = false;   // the right button is newly down
};

// One frame's snapshot: the actions held this tick, the subset newly pressed since the last tick,
// the text typed since the last tick (empty unless the host declared text input), and the mouse.
inline constexpr std::size_t kTypedPerTick = 64;
struct JoypadState {
    retropp::ActionSet              held;
    retropp::ActionSet              pressed;
    BoundedVec<char, kTypedPerTick> typed{};
    PointerState                    pointer{};
};

// Derives the snapshot from a held-action set: pressed = held & ~previouslyHeld, then stores the new
// previous. The live path calls sample(); demo playback derives its own edge against the recording.
class InputSystem {
public:
    JoypadState sample(retropp::ActionSet heldNow);  // derive pressed, store prev, return the pair
    void reset();                                    // prev := empty (boot state)
};

// The shared key-repeat (DAS) core: press fires and arms the initial delay; held counts down and
// fires on the repeat interval. Returns true on the frames the action fires. `timer` is the caller's
// countdown byte, passed by reference.
bool keyRepeatFire(std::uint8_t& timer, bool pressed, bool held);
inline constexpr std::uint8_t kKeyRepeatInitialDelay = 23;
inline constexpr std::uint8_t kKeyRepeatRate         = 9;
inline constexpr std::uint8_t kKeyRepeatBlockedRetry = 1;

// Sample every game action's held level from the engine's per-tick input state into an action set —
// the held set the live path feeds sample().
retropp::ActionSet heldActions(const retropp::InputState& in);

// The mouse out of the same state: the cursor, the left button's level and edge, and the right's edge.
PointerState pointerState(const retropp::InputState& in);

// The action map for the default controls: actionMapFor(kDefaultControls).
retropp::ActionMap defaultActionMap();

}
```

## The controls

A binding is held per **Game Boy button**, not per action: each of the eight buttons has one keyboard key and one controller button.

```cpp
namespace kirpich {

enum class GbButton : std::uint8_t { UP, DOWN, LEFT, RIGHT, A, B, START, SELECT };

inline constexpr std::size_t kGbButtonCount = 8;

struct ButtonBinding { SDL_Scancode key; retropp::PadButton pad; };   // defaulted ==
struct Controls {
    std::array<ButtonBinding, kGbButtonCount> buttons;   // in GbButton order; defaulted ==
    ButtonBinding&       operator[](GbButton);
    const ButtonBinding& operator[](GbButton) const;
};

inline constexpr Controls     kDefaultControls;                         // the table below
inline constexpr SDL_Scancode kCancelKey = SDL_SCANCODE_ESCAPE;         // never bindable
inline constexpr SDL_Scancode kNextFieldKey = SDL_SCANCODE_TAB;         // moves between a field screen's rows
inline constexpr retropp::PadButton kUndoPad = retropp::PadButton::ShoulderL;   // and kRedoPad, ShoulderR

inline constexpr std::uint32_t kControlsSchemaVersion = 1;
inline constexpr std::size_t   kControlsRecordBytes   = 3;
inline constexpr std::size_t   kControlsImageBytes    = 24;

std::array<std::uint8_t, kControlsImageBytes> encodeControls(const Controls&);
bool decodeControls(std::span<const std::uint8_t> image, Controls&);   // false, untouched, if unusable
bool saveControls(const Controls&, retropp::SaveStore&);               // the atomic write's result
bool loadControls(retropp::SaveStore&, Controls&);   // false and untouched when absent or unusable

}

namespace kirpich::systems {

std::span<const Action> actionsFor(GbButton);                // the button's actions
retropp::VirtualControl touchSourceFor(GbButton);            // the button's on-screen control
retropp::ActionMap      actionMapFor(const Controls&);       // the map the engine samples
retropp::ActionSet      actionsOnKey(const Controls&, SDL_Scancode);  // the actions behind one key

bool assignKey(Controls&, GbButton, SDL_Scancode);                        // false for kCancelKey
bool assignPad(Controls&, GbButton, retropp::PadButton position, retropp::ControllerType family);

}
```

Each button stands for a fixed set of actions — `actionsFor` is the one table:

| Button | Actions |
|---|---|
| Up | `MenuUp` |
| Down | `SoftDrop`, `MenuDown` |
| Left | `MoveLeft`, `MenuLeft` |
| Right | `MoveRight`, `MenuRight` |
| A | `RotateClockwise`, `Confirm` |
| B | `RotateCounterClockwise`, `Back` |
| Start | `Start` |
| Select | `Select` |

`actionMapFor` binds each button's key, controller button and on-screen control ([The buttons on the screen](#the-buttons-on-the-screen)) to every action in its row, so a rebound button carries its gameplay action and its menu action together — 39 rows for eight buttons. Four more rows serve the text fields ([Typed text](#typed-text)): `NextField`, the move between a field screen's rows, on `kNextFieldKey` (Tab), on Select's controller button and on the on-screen Select; and `LeaveField`, the way out of a field, on `kCancelKey` (Escape), which in play pauses and unpauses as Start does ([gameplay.md](gameplay.md#pausing)). Select's *key* does not carry `NextField`: by default it is Backspace, which deletes in a field and must not walk back into one from the row beside it.

The last two are `Undo` and `Redo`, on a controller's left and right shoulders (`kUndoPad`, `kRedoPad`), 45 rows in all. The icon editor reads them ([player-profile.md](player-profile.md#the-icon-editor)). They are not the player's to rebind, but a shoulder the player binds to a Game Boy button is that button alone: `actionMapFor` leaves the step off it.

`kDefaultControls`:

| Button | Key | Controller |
|---|---|---|
| Up / Down / Left / Right | the arrow keys | `DpadUp` / `DpadDown` / `DpadLeft` / `DpadRight` |
| A | `SDL_SCANCODE_X` | `FaceLabelA` |
| B | `SDL_SCANCODE_Z` | `FaceLabelB` |
| Start | `SDL_SCANCODE_RETURN` | `Start` |
| Select | `SDL_SCANCODE_BACKSPACE` | `Select` |

`defaultActionMap()` is `actionMapFor(kDefaultControls)`.

**Startup.** The host loads the controls beside the settings and hands the derived map to the platform:

```cpp
kirpich::Controls controls = kirpich::kDefaultControls;
kirpich::loadControls(saves, controls);
platform.actions(kirpich::systems::actionMapFor(controls));
```

A change to the controls is a new map handed over the same way; the engine applies it at its next event pump.

**Rebinding.** `assignKey` and `assignPad` keep every key and every controller button standing for one Game Boy button at most: taking a source another button holds **swaps** the two. `assignKey` refuses `kCancelKey` and leaves the controls unchanged.

`assignPad` takes a press as the engine captures it — a **position** (`FaceEast`, never `FaceLabelA`) and the family of the pad it came from. The defaults name the two face buttons by their printed letter, and a letter sits in different places on different pads, so before binding, every lettered button in the controls is replaced by the position it has on that pad. A rebound set names positions throughout and means the same physical buttons on every pad. A lettered `position` is refused.

**The save document.** `"controls"`, **version 1**, 24 bytes: eight records in `GbButton` order, each the key as a little-endian 16-bit value and then the controller button. Unlike the settings, a short or otherwise unusable image is refused whole — wrong length, a key outside SDL's range or equal to the cancel key, a controller button the engine does not name, or a key or button bound twice — because a button left without a binding is a button the player cannot press. The loader logs, keeps the defaults, and leaves the file where it is.

**The fullscreen chord.** Alt+Enter (Cmd+Enter on macOS) is read outside the action map. While its keys are down the host withholds `actionsOnKey(controls, SDL_SCANCODE_RETURN)`, so the chord never also presses whichever Game Boy button Enter is bound to.

**The Controls screen** is where a player rebinds (`src/systems/controls_screen.h`; the screen itself is in [`settings.md`](settings.md#the-controls-screen)). It gets the press to bind from the engine's capture rather than from the action map, because the press it wants may be bound to nothing:

```cpp
.listen   = [&] { platform.captureRequest(); },      // arm: the next press becomes the answer
.captured = [&] { return platform.capturedSource(); },  // the press, once it arrives
.apply    = [&](const Controls& c) { platform.actions(kirpich::systems::actionMapFor(c)); },
```

A captured key goes to `assignKey`, a captured controller button to `assignPad` with `CapturedSource::device.family`, and Escape cancels; a press of the kind the chosen column cannot take asks for another press, since the engine keeps its answer until it is asked again.

**A rebind changes what a held key means mid-press.** The pressed edge is per action, so after a binding hands over a new map, a key still held from the binding reads on the next tick as a fresh press of whatever it is now bound to. The screen ignores input after every binding, and after a confirmed restore of the defaults, until nothing is held. Anything else that rebinds while a key may be down has the same exposure.

### The buttons on the screen

Where the buttons are drawn on the screen — `kControlsOnTheScreen` (`src/state/platform.h`), true on Android — a finger presses them. They are the engine's on-screen controls for the Game Boy's picture (`retropp::VirtualControls`, `retropp/virtual_controls.h`): a D-pad, the round A and B, and the Select and Start pills with their labels under them, in the engine's default look, below the picture on a tall screen and beside it on a wide one.

```cpp
namespace kirpich::systems {

retropp::VirtualControl  touchSourceFor(GbButton);                                 // systems/controls.h
retropp::VirtualControls touchControlsFor(bool onScreen = kControlsOnTheScreen);  // systems/touch_controls.h

}
```

`touchSourceFor` is the one table of which control a button is, by the keys the engine's Game Boy controls carry:

| Button | Control |
|---|---|
| Up / Down / Left / Right | `{"dpad", ControlPart::Up}` / `Down` / `Left` / `Right` |
| A / B | `{"a"}` / `{"b"}` |
| Start / Select | `{"start"}` / `{"select"}` |

`actionMapFor` binds every action of a button to its control beside its key and its controller button, so the on-screen A rotates a piece and confirms a menu as the X key does. The table is the same for every set of controls: the Controls screen rebinds keys and controller buttons, never these.

`touchControlsFor` is the value the host keeps beside the platform: the engine's Game Boy layout (`retropp::presets::gameBoy`) with none of its own rows, since the map binds the controls. With `onScreen` the buttons are shown while a finger is the active device and pressed by a finger; without it they are neither drawn nor pressed, so a touchscreen on the desktop stays the pointer alone. The host hands the value over once, after the map, updates it at the top of every tick, and draws it last in `submit` ([rendering.md](rendering.md#the-host--srcmaincpp)):

```cpp
retropp::VirtualControls touchControls = kirpich::systems::touchControlsFor();
platform.actions(kirpich::systems::actionMapFor(controls));
platform.virtualControls(touchControls);

loop.simTick([&](const retropp::InputState& in) {
    touchControls.update(in, renderer);   // which button a finger holds, for the frame that draws them
    // …
});
```

A rebinding hands over a new map whose control rows are the same, so the controls are never handed over again. The buttons sit in the room around the picture, drawn over the finished picture and its effects ([rendering.md](rendering.md#the-host--srcmaincpp)), and a finger on one lies off the picture, so the screens that take the pointer read it as off the screen ([The pointer](#the-pointer)).

## Using the snapshot

Each tick, read the per-tick input state into a held set and turn it into the snapshot:

```cpp
kirpich::systems::InputSystem input;
// once per sim tick, given the engine's InputState `in`:
const auto snapshot = input.sample(kirpich::systems::heldActions(in));
if (snapshot.pressed.test(retropp::actionId(kirpich::Action::RotateClockwise))) { /* … */ }
```

Drive the key repeat off a caller-owned countdown byte (the game-flow state's `keyRepeatTimer`):

```cpp
if (kirpich::systems::keyRepeatFire(flow.keyRepeatTimer, pressed, held)) { /* shift the piece */ }
```

## Typed text

A text field takes what the keyboard types beside what the pad turns, and so does a number entry ([below](#a-number-entry)). The game's text fields are all one `TextField`: the connect screens' address and passwords ([two-player.md](two-player.md#the-text-fields)), the rotation editor's name ([settings.md](settings.md#naming-a-save)) and the profile's username ([player-profile.md](player-profile.md#the-name-screen)). Its number entries are all one `NumberEntry`: the palette editor's channels ([settings.md](settings.md#an-entered-value)), and the host's port and the game's wins ([two-player.md](two-player.md#the-numbers)). The top-score name entry is the cartridge's screen and keeps its own six cells, and takes typed text by the same rules as an `IN_ORDER` field, its characters the letter wheel's ([high-score-state.md](high-score-state.md#typing-and-the-mouse)). The engine hands over text only on a tick that declares it (`retropp::Platform::textInput`), so the host declares it for every tick that starts with a field or an entry being written — on the connect screens, a field that has been entered — and passes what was typed to the dispatcher:

```cpp
if (kirpich::systems::textFieldFocused(game)) {   // systems/text_input.h
    platform.textInput();
}
dispatcher.tick(game, held, in.textEntered(), mouse);   // pointerInScreen(pointerState(in), …)
```

`textFieldFocused` joins the answer of each screen that has a field or an entry: `connectFieldFocused` (`src/render/screens/connect/connect.h`), `rotationEditorNaming` (`src/render/screens/rotation_editor/rotation_editor.h`), `profileNaming` (`src/render/screens/profile/profile.h`), which covers the name screen over the edit profile menu and over the notice that a username is required, `paletteEditorEntering` (`src/render/screens/palette_editor/palette_editor.h`), and `topScoreNaming` (`src/systems/high_scores.h`), which holds for the whole of the top-score name entry. A screen that gains a field or an entry adds its own there.

On Android the device's keyboard rises on the first tick that declares text input and goes on the first tick without it, so it is up while a field or an entry is being written; what the player types on it arrives as any typed text does, its Backspace as `'\b'` and its Enter as the Return key.

`GameStateDispatcher::tick` copies the text into `JoypadState::typed` after the sample, its first `kTypedPerTick` bytes, so a handler reads it with the buttons. It is UTF-8 in the order it was typed, each Backspace as `'\b'` in its place; a held key's repeats arrive as repeated characters. It is empty on a tick with nothing typed, on every tick the host did not declare, and on every demo tick.

### A text field

```cpp
enum class TextFieldEntry : std::uint8_t { FREE, IN_ORDER };   // how the pad walks the field
struct TextField {
    std::array<char, kTextFieldCapacity> text;   // 40 places; spaces where nothing is written
    std::uint8_t     limit;                      // places in use
    std::string_view wheel;                      // the characters it keeps, in the order Up turns them
    TextFieldEntry   entry;
    std::uint8_t     place;                      // the picked place
    std::uint8_t     backspaceWait;              // ticks a held Backspace is still ignored for
};
void openTextField(TextField&, std::uint8_t limit, std::string_view wheel = kTextFieldWheel,
                   TextFieldEntry entry = TextFieldEntry::FREE);   // empty, the pick on the first place

enum class TextFieldResult : std::uint8_t { EDITING, FINISHED, NEXT_FIELD, BACKED_OUT };
TextFieldResult textFieldFrame(GameContext&, TextField&);   // one frame with the cursor on the field
std::string_view textFieldValue(const TextField&);          // up to the last non-space

void ignoreHeldBackspace(TextField&);                       // until it is let go

void turnTextField(TextField&, int delta);                  // what textFieldFrame is made of
bool moveTextFieldPlace(TextField&, int delta);
void pickTextFieldPlace(TextField&, int place);             // as a click does: past the text, the first place after it
void clickTextField(GameContext&, TextField&, const render::TextFieldLayout&, bool focused);
bool typeIntoTextField(TextField&, std::string_view typed); // true when a '\b' backs out
```

`clickTextField` is a left click on the field where it stands (`TextFieldLayout`, `render/components/text_field.h`): on the picked place's up or down arrow, which a `focused` field has, it turns the place as Up or Down does and cues `TINK`; on a place it calls `pickTextFieldPlace`; anywhere else it does nothing. The screen decides whether the frame's click is the field's, as the connect screens and the username's name screen do.

A screen opens the field, gives it every frame the cursor is on it, and acts on the answer:

```cpp
switch (textFieldFrame(game, game.rotationEditor.name)) {
    case TextFieldResult::FINISHED:   /* save it */        return;
    case TextFieldResult::BACKED_OUT: /* leave the field */ return;
    case TextFieldResult::NEXT_FIELD: /* the next row, where there is one */
    case TextFieldResult::EDITING:    return;
}
```

| Input | `FREE` — an address, a password | `IN_ORDER` — a name, as the top-score entry takes one |
|---|---|---|
| Up, Down | turn the picked place's wheel, on the key repeat, with TINK | the same |
| Left, Right | move the pick, on the key repeat, stopping at the ends | the same, changing no place |
| A | moves the pick forward, stopping at the last place | moves it forward with the screen-change cue, a blank place it reaches starting at `a`; on the last place, `FINISHED` |
| B | moves the pick back; on the first place or in an empty field, `BACKED_OUT` | moves it back; on the first place, `BACKED_OUT` |
| Start | `FINISHED` | the same |
| `NextField` (Tab, or a controller's Select) | `NEXT_FIELD` | the same |
| `LeaveField` (Escape) | `BACKED_OUT` | the same |
| typing | lands at the pick in lowercase and moves it on; at the last place it replaces that place and the pick stays | the same |
| Backspace | clears the picked place when something is written in it, and otherwise the place before, moving back to it; in an empty field, `BACKED_OUT`; on a blank first place with text after it, nothing | the same |

What was typed is written before any press is read, so a frame that carries both a character and Start finishes with the character in the field. The presses are read in the order Start, `NextField`, the ways out, the directions, A, B, and a held direction is the rest of the frame's input. Finishing and backing out cue nothing: that cue is the screen's.

A screen calls `ignoreHeldBackspace` on a field the player has just left by emptying it, so the Backspace that emptied it does not go on clearing it when it is entered again at once. The field drops every Backspace until `kHeldBackspaceTicks` (60) ticks pass without one, and keeps whatever else is typed.

`wheel` is both the ring Up and Down turn and the characters typing keeps: a character it lacks is dropped, and so is every byte of a multi-byte character. It must hold a space, which is what an empty place holds, and outlive the field. `kTextFieldWheel` is the one an address needs, `a` to `z`, `0` to `9`, `.`, `-`, `:` and the space. `kNameWheel` is the one a name is written on, a rotation's and the player's username: `a` to `z`, `.`, `-`, `0` to `9` and the space, the top-score entry's order.

### A number entry

A number the game takes is a `NumberEntry`: one value held to a range, shown in every place the range needs with zeros before it, one place picked out. It is plain data a screen keeps in its own state.

```cpp
struct NumberEntry {               // defaulted ==
    std::uint32_t value, low, high;   // value always inside [low, high]
    std::uint8_t  places;             // 2 to 5 digits shown
    std::uint8_t  place;              // the picked one, 0 the leftmost
    std::uint32_t valueOnEntry;       // what RESTORED puts back
};
void openNumberEntry(NumberEntry&, std::uint32_t value, std::uint32_t low, std::uint32_t high,
                     std::uint8_t places);                       // value held to the range, the pick on the leftmost place
NumberEntryDigits numberEntryText(const NumberEntry&) noexcept;  // .text(): "004"; fixed storage, no allocation

enum class NumberEntryResult : std::uint8_t { EDITING, KEPT, RESTORED, NEXT_FIELD };
NumberEntryResult numberEntryFrame(GameContext&, NumberEntry&);  // one frame while it is entered

std::uint32_t placeStep(const NumberEntry&) noexcept;            // what follows is what the frame is made of
std::uint32_t steppedNumber(const NumberEntry&, int delta) noexcept;   // equal to value: an end stop
bool numberPlaceCanMove(const NumberEntry&, int delta) noexcept;
bool moveNumberPlace(NumberEntry&, int delta);
bool typeIntoNumberEntry(NumberEntry&, std::string_view typed);  // true when the value changed
bool clickNumberEntry(GameContext&, NumberEntry&, const render::NumberEntryLayout&);  // true when the click was on it
```

`openNumberEntry` holds `places` to `kNumberEntryMinPlaces`-`kNumberEntryMaxPlaces` (2-5); `high` must fit in them and be no lower than `low`. A screen opens the entry, zeroes `GameFlowState::keyRepeatTimer` so the first press steps at once, gives it every frame it is entered, and acts on the answer:

```cpp
const std::uint32_t before = entry.value;
switch (numberEntryFrame(game, entry)) {
    case NumberEntryResult::KEPT:       /* close it; the value stands */          break;
    case NumberEntryResult::RESTORED:   /* close it; value is valueOnEntry again */ break;
    case NumberEntryResult::NEXT_FIELD: /* the next row, where there is one */
    case NumberEntryResult::EDITING:    break;
}
if (entry.value != before) { /* write it where it belongs */ }
```

| Input | Does |
|---|---|
| typing | a digit replaces the picked place's digit — the value with that digit there, then held to the range — and moves the pick one place right, staying on the last; every other character, Backspace included, is dropped |
| Up, Down | step the value by the picked place (`placeStep`: 100 on the hundreds of a three-place entry), held to the range, on the key repeat; a held direction is the whole frame's input |
| A, Start | `KEPT` |
| B, `LeaveField` (Escape) | `RESTORED`, `value` set back to `valueOnEntry` |
| `NextField` (Tab) | `NEXT_FIELD` |
| Left, Right | move the pick, stopping at the first and the last place |

What was typed is written first, then Up and Down, then the presses in the order of the table. A typed change, a step and a move of the pick each cue TINK; an end stop cues nothing, and keeping or restoring is the screen's to cue.

`clickNumberEntry` is the frame's left click on an entered entry where it stands (`NumberEntryLayout`, `render/components/number_entry.h`): on the up or down arrow it steps the value as Up or Down does, on the left or right arrow it moves the pick, both with TINK on a change, and on a digit it picks that place. It answers whether the click was on the entry, so a screen can treat a click elsewhere as its own. The arrows it reads are the ones the picture draws, each only where a step or a move exists.

While text input is on, a key that types drives no action — the engine's rule. With the default controls that is X, Z and Backspace: on a field they type rather than act as A, B and Select, and the keyboard acts with Enter, Tab, Escape and the arrows. Moving the cursor off the field ends the declaration on the next tick, and a key that was typing returns to its actions once it is released.

## The pointer

The mouse rides into the frame with the buttons. The host reads it with `pointerState`, moves it into the pixels of the screen that is up, and hands it to `GameStateDispatcher::tick`, which writes it to `JoypadState::pointer` after the sample:

```cpp
const PointerState mouse = kirpich::render::pointerInScreen(      // src/render/picture.h
    kirpich::systems::pointerState(in),
    kirpich::render::screenOffsetX(renderer.viewport(), kirpich::systems::twoPlayerRoundOnScreen(game)));
```

A handler reads it there:

```cpp
const kirpich::systems::PointerState& mouse = game.joypad.pointer;
if (mouse.onScreen && mouse.clicked) { /* mouse.cursor is where */ }
```

Nothing has to be declared for it. A tick handed no pointer — every demo tick, and a test that passes none — reads as a mouse off the picture.

The engine gives the cursor in viewport pixels, whatever size the window is and however the picture is scaled. On the Game Boy's picture those are the screen's own. On two-player play's wider picture a screen is centered, and `pointerInScreen` takes its offset off, so a handler compares the cursor with its own layout either way. Over a margin or the opponent's field the mouse is not on the screen.

`moved` is how a screen shares a cursor between the mouse and the pad: it follows a mouse that is moving and leaves one that is lying still alone.

`clicked` and `rightClicked` are the engine's own edges, where `pressed` is derived here: the mouse has no counterpart in the original game whose timing would have to be kept. The system's arrow stays visible.

On a touchscreen the first finger is the mouse: the engine moves the cursor with it, holds the left button while it is down, and leaves the cursor where it lifted, so every screen that takes the mouse takes a finger with no code of its own. The right button, the wheel and hover have no finger. Where the pointer is a finger — `kFingerIsThePointer` (`src/state/platform.h`), true on Android — a screen is treated as having the mouse over the picture from the frame it opens, so the back arrow and everything else drawn while the mouse is here is there before the first tap ([declarative-screens.md](declarative-screens.md#a-back-arrow)).

A screen that takes the mouse can show it a back arrow, and the rule for whether the mouse is here at all comes with it ([declarative-screens.md](declarative-screens.md#a-back-arrow)); and one with a way on can show it a forward arrow too ([declarative-screens.md](declarative-screens.md#a-forward-arrow)).

What reads it: the title screen ([menu-screens.md](menu-screens.md#title-and-copyright-screens)), the config screen and the difficulty screens' pickers ([menu-screens.md](menu-screens.md#the-mouse)), the two-player music and height screens ([two-player.md](two-player.md#the-setup-screens)), the connect screens ([two-player.md](two-player.md#the-mouse)), the profile, its edit menu and the name screen ([player-profile.md](player-profile.md#the-screens)), the icon editor ([player-profile.md](player-profile.md#the-icon-editor)), the icon library ([player-profile.md](player-profile.md#the-icon-library)), the settings screen and the About page above it ([settings.md](settings.md#input-and-the-mouse), [settings.md](settings.md#the-about-page)), the Display and Palette screens ([settings.md](settings.md#input)), the DMG screen ([settings.md](settings.md#the-dmg-screen)), the palette editor ([settings.md](settings.md#the-mouse-on-the-palette-editor)), the rotation screen and the rotation editor ([settings.md](settings.md#the-rotation-screen), [settings.md](settings.md#the-rotation-editor)), the Controls screen ([settings.md](settings.md#the-controls-screen)), the enhancement screens and the statistics screens ([settings.md](settings.md#the-screens-the-opener-rows-lead-to), [statistics.md](statistics.md)), the achievements screen ([achievements.md](achievements.md)), the top-score name entry ([high-score-state.md](high-score-state.md#typing-and-the-mouse)), the game-over screen and the notice of what a round earned, which a left click anywhere leaves as A does ([gameplay.md](gameplay.md), [achievements.md](achievements.md)), and the settings hint on a paused round, one-player or two-player ([gameplay.md](gameplay.md#pausing)), the yes/no question every guarded action asks through ([declarative-screens.md](declarative-screens.md#a-question)).

## Changing behavior

- **The edge relation** — `pressed = held & ~previouslyHeld` — is `InputSystem::sample` in `src/systems/input.cpp`. It samples held levels only, so a tap shorter than one tick is dropped, on purpose (the engine's never-drop-a-press signal is deliberately not used; see the contract).
- **The key-repeat timing** is the three constants in `src/systems/input.h`, each pinned in the tests — change a constant and its test together. The firing rule itself is `keyRepeatFire`. The parts that differ per site (the piece shift's idle re-arm and wall-charge retry, each site's direction priority) live with those systems, not here — see the contract §4b.
- **The default controls** are `kDefaultControls` in `src/state/controls.h`. `tests/test_input.cpp` and `tests/test_controls.cpp` pin the map they produce, so change the defaults and those tests together.
- **What a button does** is its row in `actionsFor` (`src/systems/controls.cpp`).
- **Which on-screen control a button is** is its row in `touchSourceFor` beside it; **where the controls sit and how they look** is the layout `touchControlsFor` returns (`src/systems/touch_controls.cpp`), whose places and look are the engine's preset's until it edits them.
- **A new action** is an enumerator in `include/kirpich/action.h`; add it to the `heldActions` walk and to the `actionsFor` row of the button that should press it.
- **A new controls field** changes the save document's shape: raise `kControlsSchemaVersion`, register a migration from the previous version in `loadControls`, and update `encodeControls` / `decodeControls` together.
- **The buttons that undo and redo** are `kUndoPad` and `kRedoPad` in `src/state/controls.h`.
- **The key that moves between a field screen's rows** is `kNextFieldKey` in `src/state/controls.h`; **the key that backs out of a field** is `kCancelKey` beside it, which is also the Controls screen's cancel and opens the icon editor's menu.
- **What a press does in a field** is `textFieldFrame` in `src/systems/text_field.cpp`, for every field at once; what differs between fields is their `TextFieldEntry`.
- **What a press, a typed digit or a click does in a number entry** is `numberEntryFrame` and `clickNumberEntry` in `src/systems/number_entry.cpp`, for every entry at once; what differs between entries is the range and the places their screen hands `openNumberEntry`.
- **What a tick knows of the mouse** is `PointerState` and `pointerState` in `src/systems/input.{h,cpp}`: the middle button or the wheel is a field there.
- **How much typed text a tick carries** is `kTypedPerTick` in `src/systems/input.h`; **which characters a field keeps** is the wheel its screen hands `openTextField`, both in `src/systems/text_field.h` — `kTextFieldWheel` where it hands none, `kNameWheel` for a rotation's name and the username; the top-score name entry keeps the characters on its own wheel (`onWheel` in `src/systems/high_scores.cpp`).

## Build and test

```
cmake --build build
ctest --test-dir build -R '^(Input|Controls|TouchControls|ControlsScreen|TextField|NumberEntry|TextInput)\.|^GameStateDispatcher\.(TypedText|Pointer)'
```
