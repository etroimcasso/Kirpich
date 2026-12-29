#include "systems/controls.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

namespace kirpich::systems {

namespace {

constexpr std::array kUpActions     = {Action::MenuUp};
constexpr std::array kDownActions   = {Action::SoftDrop, Action::MenuDown};
constexpr std::array kLeftActions   = {Action::MoveLeft, Action::MenuLeft};
constexpr std::array kRightActions  = {Action::MoveRight, Action::MenuRight};
constexpr std::array kAActions      = {Action::RotateClockwise, Action::Confirm};
constexpr std::array kBActions      = {Action::RotateCounterClockwise, Action::Back};
constexpr std::array kStartActions  = {Action::Start};
constexpr std::array kSelectActions = {Action::Select};

// The four printed-letter names, which resolve to a position per pad family.
bool isLettered(retropp::PadButton pad) noexcept {
    return pad == retropp::PadButton::FaceLabelA || pad == retropp::PadButton::FaceLabelB ||
           pad == retropp::PadButton::FaceLabelX || pad == retropp::PadButton::FaceLabelY;
}

// Whether a Game Boy button is bound to `pad`.
bool isBound(const Controls& controls, retropp::PadButton pad) noexcept {
    return std::any_of(controls.buttons.begin(), controls.buttons.end(),
                       [pad](const ButtonBinding& binding) { return binding.pad == pad; });
}

// Where a lettered button sits on a pad of `family`. A pad with no recognized family is laid out as
// the generic pad is.
retropp::PadButton positionOf(retropp::PadButton lettered, retropp::ControllerType family) noexcept {
    if (family == retropp::ControllerType::Unknown) family = retropp::ControllerType::Standard;
    const std::optional<retropp::PadButton> position =
        retropp::padButtonFrom(retropp::resolvePadButton(lettered, family));
    return position.value_or(lettered);
}

}  // namespace

std::span<const Action> actionsFor(GbButton button) noexcept {
    switch (button) {
        case GbButton::UP:     return kUpActions;
        case GbButton::DOWN:   return kDownActions;
        case GbButton::LEFT:   return kLeftActions;
        case GbButton::RIGHT:  return kRightActions;
        case GbButton::A:      return kAActions;
        case GbButton::B:      return kBActions;
        case GbButton::START:  return kStartActions;
        case GbButton::SELECT: return kSelectActions;
    }
    return {};
}

retropp::VirtualControl touchSourceFor(GbButton button) {
    using retropp::ControlPart;
    switch (button) {
        case GbButton::UP:     return {"dpad", ControlPart::Up};
        case GbButton::DOWN:   return {"dpad", ControlPart::Down};
        case GbButton::LEFT:   return {"dpad", ControlPart::Left};
        case GbButton::RIGHT:  return {"dpad", ControlPart::Right};
        case GbButton::A:      return {"a"};
        case GbButton::B:      return {"b"};
        case GbButton::START:  return {"start"};
        case GbButton::SELECT: return {"select"};
    }
    return {};
}

retropp::ActionMap actionMapFor(const Controls& controls) {
    retropp::ActionMap map;
    for (std::size_t i = 0; i < kGbButtonCount; ++i) {
        const auto           button  = static_cast<GbButton>(i);
        const ButtonBinding& binding = controls[button];
        for (const Action action : actionsFor(button)) {
            map.bind(action, binding.key);
            map.bind(action, binding.pad);
            map.bind(action, touchSourceFor(button));
        }
    }
    // The pad's Select and the on-screen Select move between fields, since neither types anything; Select's
    // key does not, because by default that key is Backspace, which deletes in a field and must not walk
    // back into one.
    map.bind(Action::NextField, kNextFieldKey);
    map.bind(Action::NextField, controls[GbButton::SELECT].pad);
    map.bind(Action::NextField, touchSourceFor(GbButton::SELECT));
    map.bind(Action::LeaveField, kCancelKey);
    // A shoulder the player has made a Game Boy button is that button and nothing more, so one press never
    // both undoes and does something else.
    if (!isBound(controls, kUndoPad)) map.bind(Action::Undo, kUndoPad);
    if (!isBound(controls, kRedoPad)) map.bind(Action::Redo, kRedoPad);
    return map;
}

retropp::ActionSet actionsOnKey(const Controls& controls, SDL_Scancode key) noexcept {
    retropp::ActionSet set;
    for (std::size_t i = 0; i < kGbButtonCount; ++i) {
        if (controls.buttons[i].key != key) continue;
        for (const Action action : actionsFor(static_cast<GbButton>(i))) {
            set.set(retropp::actionId(action), true);
        }
    }
    return set;
}

bool assignKey(Controls& controls, GbButton button, SDL_Scancode key) noexcept {
    if (key == kCancelKey) return false;

    SDL_Scancode& mine = controls[button].key;
    for (ButtonBinding& other : controls.buttons) {
        if (&other.key != &mine && other.key == key) {
            other.key = mine;
            break;
        }
    }
    mine = key;
    return true;
}

bool assignPad(Controls& controls, GbButton button, retropp::PadButton position,
               retropp::ControllerType family) noexcept {
    if (isLettered(position)) return false;

    for (ButtonBinding& binding : controls.buttons) {
        if (isLettered(binding.pad)) binding.pad = positionOf(binding.pad, family);
    }

    retropp::PadButton& mine = controls[button].pad;
    for (ButtonBinding& other : controls.buttons) {
        if (&other.pad != &mine && other.pad == position) {
            other.pad = mine;
            break;
        }
    }
    mine = position;
    return true;
}

}  // namespace kirpich::systems
