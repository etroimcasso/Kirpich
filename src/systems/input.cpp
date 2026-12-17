#include "systems/input.h"

#include <array>
#include <cstdint>

#include <kirpich/action.h>

#include "retropp/input.h"
#include "retropp/input_actions.h"

#include "state/controls.h"
#include "systems/controls.h"

namespace kirpich::systems {

JoypadState InputSystem::sample(retropp::ActionSet heldNow) {
    // pressed = heldNow & ~prevHeld_, per action bit — the original's xor/and edge
    // (ReadJoypad, tetris.asm:6546-6549) generalized over the action set.
    retropp::ActionSet pressed;
    for (int a = 0; a < retropp::kMaxActions; ++a) {
        const auto id = static_cast<retropp::ActionId>(a);
        pressed.set(id, heldNow.test(id) && !prevHeld_.test(id));
    }
    prevHeld_ = heldNow;
    return JoypadState{.held = heldNow, .pressed = pressed};
}

void InputSystem::reset() { prevHeld_ = retropp::ActionSet{}; }

bool keyRepeatFire(std::uint8_t& timer, bool pressed, bool held) {
    if (pressed) {
        timer = kKeyRepeatInitialDelay;
        return true;
    }
    if (held) {
        --timer;  // uint8 wraparound: 0 -> 255 (dec a / ret nz — a stale-timer 255-frame delay)
        if (timer == 0) {
            timer = kKeyRepeatRate;
            return true;
        }
        return false;
    }
    return false;
}

retropp::ActionSet heldActions(const retropp::InputState& in) {
    // Every game action, walked explicitly (the enum carries no count sentinel).
    constexpr std::array kActions = {
        Action::MoveLeft,
        Action::MoveRight,
        Action::SoftDrop,
        Action::RotateClockwise,
        Action::RotateCounterClockwise,
        Action::Start,
        Action::Select,
        Action::MenuUp,
        Action::MenuDown,
        Action::MenuLeft,
        Action::MenuRight,
        Action::Confirm,
        Action::Back,
        Action::NextField,
        Action::LeaveField,
        Action::Undo,
        Action::Redo,
    };
    retropp::ActionSet held;
    for (const Action a : kActions) {
        held.set(retropp::actionId(a), in.isHeld(a));
    }
    return held;
}

PointerState pointerState(const retropp::InputState& in) {
    return PointerState{
        .cursor       = in.cursor(),
        .onScreen     = in.cursorOnScreen(),
        .moved        = in.cursorDelta() != retropp::Vec2i{},
        .held         = in.mouseHeld(retropp::MouseButton::Left),
        .clicked      = in.mouseJustPressed(retropp::MouseButton::Left),
        .rightClicked = in.mouseJustPressed(retropp::MouseButton::Right),
    };
}

retropp::ActionMap defaultActionMap() { return actionMapFor(kDefaultControls); }

}  // namespace kirpich::systems
