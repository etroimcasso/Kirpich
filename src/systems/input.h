#pragma once

// The input layer: the per-tick joypad snapshot, the shared key-repeat (DAS) mechanism, and the
// default button bindings.
//
// The original polls the joypad once per frame (ReadJoypad, tetris.asm:6527-6554): it reads the
// hardware register, packs the eight buttons into one byte (hJoyHeld), and derives the rising edge
// hJoyPressed = held & ~previouslyHeld. Every input the game consumes reads that held/pressed pair.
// This layer reproduces the shape of that snapshot and the edge relation over the engine's
// action-input system, which owns the physical polling. See docs/contracts/input.md.
//
// The engine samples devices into action state keyed by the game's own Action enum
// (include/kirpich/action.h); a per-tick InputState exposes held levels per action. InputSystem
// turns the held level into the game's held/pressed pair by deriving the edge itself — the same
// relation the original uses — rather than reading the engine's own justPressed, so a sub-tick tap
// is dropped exactly as the once-per-frame poll drops it (contract §"Edges").

#include <cstddef>
#include <cstdint>

#include <kirpich/action.h>

#include "data/bounded_vec.h"
#include "retropp/geometry.h"       // Vec2i
#include "retropp/input.h"          // ActionSet, ActionId, InputState, kMaxActions
#include "retropp/input_actions.h"  // ActionMap, PadButton, Source

namespace kirpich::systems {

// The most bytes of typed text one tick carries. The engine hands over everything typed since the last
// tick, a held key's repeats as repeated characters; past this many in one tick the rest is dropped.
inline constexpr std::size_t kTypedPerTick = 64;

// The mouse as one tick sees it: where it is in pixels of the Game Boy's screen, whether it is over the
// picture at all, its left button - held this tick, and newly pressed since the last - and whether its right
// button is newly pressed. `moved` is whether it is somewhere it was not on the last tick, so a screen can follow a
// mouse that is being used and leave its cursor to the pad while one lies still. `cursor` and `moved` mean something
// only while `onScreen` is set.
//
// pointerState hands over the engine's viewport pixels. The host moves them into the screen's own before a handler
// sees them (pointerInScreen, render/picture.h), so a screen compares the cursor with its own layout whichever
// picture is up.
struct PointerState {
    retropp::Vec2i cursor{};
    bool           onScreen     = false;
    bool           moved        = false;
    bool           held         = false;
    bool           clicked      = false;
    bool           rightClicked = false;

    friend constexpr bool operator==(const PointerState&, const PointerState&) = default;
};

// One frame's joypad snapshot: the buttons held this tick and the subset newly pressed since the
// previous tick, the text typed since the previous tick, and the mouse. Held and pressed are the two bytes every
// input consumer reads (hJoyHeld / hJoyPressed in the original); here they are action sets rather than
// raw button bytes.
//
// `typed` is the keyboard's committed text, UTF-8 in the order it was typed, with each Backspace as
// '\b' in its place (retropp::InputState::textEntered). It is filled only on a tick the host declared
// text input for, which it does while a text field or a number entry is being written (textFieldFocused,
// systems/text_input.h); on every other tick it is empty. The dispatcher writes it after the sample
// (GameStateDispatcher::tick); a text field reads it with the buttons (textFieldFrame,
// systems/text_field.h) and a number entry reads its digits (numberEntryFrame, systems/number_entry.h).
//
// `pointer` is the mouse, written by the dispatcher on every tick the host hands it one; with none it reads
// as a mouse off the picture. The title screen (systems/title_screens.h), the connection menu
// (render/screens/connect/connect.h), the profile, its edit menu and the name screen
// (render/screens/profile/profile.h), the icon editor (render/screens/icon_editor/icon_editor.h), the icon library
// (render/screens/icon_library/icon_library.h), the palette editor (render/screens/palette_editor/palette_editor.h)
// and the yes/no question (systems/yes_no_question.h) read it.
struct JoypadState {
    retropp::ActionSet              held;
    retropp::ActionSet              pressed;
    BoundedVec<char, kTypedPerTick> typed{};
    PointerState                    pointer{};

    friend bool operator==(const JoypadState&, const JoypadState&) = default;
};

// Derives the per-tick snapshot from a held-action set. This is the live input path: the engine
// samples the devices, and sample() turns the held set into the held/pressed pair the game reads.
// The previous-held is this system's own mechanism state, not game state (the original's hJoyHeld
// is engine mechanism, not part of GameFlowState).
//
// Demo playback does not go through here. It derives the same relation against its own baseline —
// the previous step of the recording rather than the previous tick's real buttons — and overwrites
// the snapshot mid-frame (DemoSimulateJoypad, tetris.asm:794-796; see systems/demo.h). Routing it
// through sample() would report presses the recording never made and would leave this system's
// history holding the demo's input for the next tick.
class InputSystem {
public:
    // Compute pressed = heldNow & ~previousHeld (ReadJoypad, tetris.asm:6546-6549), store heldNow as
    // the new previous, and return the pair. On the first call after reset() the previous is empty,
    // so every held action reads as newly pressed.
    JoypadState sample(retropp::ActionSet heldNow);

    // Return to boot state: previous-held empty.
    void reset();

private:
    retropp::ActionSet prevHeld_{};
};

// ── Key repeat (DAS) ────────────────────────────────────────────────────────────────────────────
//
// A press fires immediately and arms a long initial delay; while the button is held the delay
// counts down and, on reaching zero, fires and reloads a shorter repeat interval. The original runs
// this discipline at two sites — the piece shift (RotateAndShiftPiece, tetris.asm:5965-6028) and
// name entry (tetris.asm:3984-4058) — sharing one countdown byte (hKeyRepeatTimer, i.e.
// GameFlowState::keyRepeatTimer). Both sites' shared core is keyRepeatFire; the site-specific parts
// (the shift's idle re-arm and wall-charge retry, each site's direction priority) stay with those
// systems. See docs/contracts/input.md §"Key repeat".

inline constexpr std::uint8_t kKeyRepeatInitialDelay = 23;  // tetris.asm:5974, :6008, :3989 ($17)
inline constexpr std::uint8_t kKeyRepeatRate         = 9;   // tetris.asm:5982, :6016, :4024, :4056
inline constexpr std::uint8_t kKeyRepeatBlockedRetry = 1;   // tetris.asm:6001 (shift wall-charge)

// The shared repeat core. `timer` is the caller's countdown byte (passed by reference; callers own
// the storage). Returns true on the ticks the action fires:
//   pressed        → timer = kKeyRepeatInitialDelay; fire.
//   else held      → --timer (uint8 wraparound preserved: 0 decrements to 255, a 255-frame delay);
//                    on reaching zero → timer = kKeyRepeatRate; fire. Otherwise no fire.
//   else           → no fire, timer untouched.
bool keyRepeatFire(std::uint8_t& timer, bool pressed, bool held);

// ── Bindings ────────────────────────────────────────────────────────────────────────────────────

// Sample the held level of every game action from the engine's per-tick InputState into an
// ActionSet — the held set InputSystem::sample consumes on the live path. This and pointerState are the
// two places this layer reads InputState. The action walk is spelled explicitly; a new action is added to the walk by the
// system that introduces it.
retropp::ActionSet heldActions(const retropp::InputState& in);

// The mouse this tick: the cursor and whether it is over the picture, the left button's level and edge, and the
// right button's edge. The edges are the engine's own, taken as they are.
[[nodiscard]] PointerState pointerState(const retropp::InputState& in);

// The action map for the default controls: actionMapFor(kDefaultControls) (src/systems/controls.h,
// src/state/controls.h). The player's own controls replace it at startup once they are loaded.
retropp::ActionMap defaultActionMap();

}  // namespace kirpich::systems
