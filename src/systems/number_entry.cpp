#include "systems/number_entry.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <optional>

#include <kirpich/action.h>

#include "data/sfx.h"                        // SquareSfxId
#include "render/components/number_entry.h"  // NumberEntryLayout, numberEntryHit
#include "retropp/input.h"                   // actionId
#include "systems/game_context.h"
#include "systems/input.h"                   // keyRepeatFire

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

bool held(const GameContext& game, Action action) {
    return game.joypad.held.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

constexpr std::uint32_t powerOfTen(int exponent) noexcept {
    std::uint32_t result = 1;
    for (int i = 0; i < exponent; ++i) {
        result *= 10;
    }
    return result;
}

// What ten to the power of the places right of `place` is, in an entry of `places` places.
constexpr std::uint32_t stepAt(std::uint8_t places, std::uint8_t place) noexcept {
    return powerOfTen(static_cast<int>(places) - 1 - static_cast<int>(place));
}

std::uint32_t clamped(const NumberEntry& entry, std::int64_t value) noexcept {
    return static_cast<std::uint32_t>(
        std::clamp<std::int64_t>(value, entry.low, entry.high));
}

// Up, then Down, on the key repeat. Answers whether one was down, which makes it the frame's input.
bool steps(GameContext& game, NumberEntry& entry) {
    struct Repeated {
        Action action;
        int    delta;
    };
    constexpr std::array kRepeated{Repeated{Action::MenuUp, +1}, Repeated{Action::MenuDown, -1}};
    for (const Repeated& direction : kRepeated) {
        const bool isPressed = pressed(game, direction.action);
        const bool isHeld    = held(game, direction.action);
        if (!isPressed && !isHeld) {
            continue;
        }
        if (keyRepeatFire(game.flow.keyRepeatTimer, isPressed, isHeld)) {
            const std::uint32_t next = steppedNumber(entry, direction.delta);
            if (next != entry.value) {
                entry.value = next;
                cue(game, SquareSfxId::TINK);
            }
        }
        return true;
    }
    return false;
}

void movePick(GameContext& game, NumberEntry& entry, int delta) {
    if (moveNumberPlace(entry, delta)) {
        cue(game, SquareSfxId::TINK);
    }
}

}  // namespace

void openNumberEntry(NumberEntry& entry, std::uint32_t value, std::uint32_t low, std::uint32_t high,
                     std::uint8_t places) {
    const std::uint8_t shown = std::clamp(places, kNumberEntryMinPlaces, kNumberEntryMaxPlaces);
    assert(low <= high && "an entry's range runs upward");
    assert(high < powerOfTen(shown) && "an entry's highest value fits in its places");
    entry.low          = low;
    entry.high         = high;
    entry.places       = shown;
    entry.place        = 0;
    entry.value        = clamped(entry, value);
    entry.valueOnEntry = entry.value;
}

NumberEntryDigits numberEntryText(const NumberEntry& entry) noexcept {
    NumberEntryDigits out;
    out.size            = entry.places;
    std::uint32_t value = entry.value;
    for (int i = static_cast<int>(entry.places) - 1; i >= 0; --i) {
        out.digits[static_cast<std::size_t>(i)] = static_cast<char>('0' + value % 10);
        value /= 10;
    }
    return out;
}

std::uint32_t placeStep(const NumberEntry& entry) noexcept {
    return stepAt(entry.places, entry.place);
}

std::uint32_t steppedNumber(const NumberEntry& entry, int delta) noexcept {
    return clamped(entry, static_cast<std::int64_t>(entry.value) +
                              static_cast<std::int64_t>(delta) * placeStep(entry));
}

bool numberPlaceCanMove(const NumberEntry& entry, int delta) noexcept {
    const int next = static_cast<int>(entry.place) + delta;
    return next >= 0 && next < static_cast<int>(entry.places);
}

bool moveNumberPlace(NumberEntry& entry, int delta) {
    if (!numberPlaceCanMove(entry, delta)) {
        return false;
    }
    entry.place = static_cast<std::uint8_t>(entry.place + delta);
    return true;
}

bool typeIntoNumberEntry(NumberEntry& entry, std::string_view typed) {
    const std::uint32_t before = entry.value;
    for (const char c : typed) {
        if (c < '0' || c > '9') {
            continue;
        }
        const std::uint32_t step  = placeStep(entry);
        const std::uint32_t old   = entry.value / step % 10;
        const std::uint32_t digit = static_cast<std::uint32_t>(c - '0');
        entry.value = clamped(entry, static_cast<std::int64_t>(entry.value) -
                                         static_cast<std::int64_t>(old * step) +
                                         static_cast<std::int64_t>(digit * step));
        moveNumberPlace(entry, +1);
    }
    return entry.value != before;
}

NumberEntryResult numberEntryFrame(GameContext& game, NumberEntry& entry) {
    if (typeIntoNumberEntry(entry, {game.joypad.typed.begin(), game.joypad.typed.size()})) {
        cue(game, SquareSfxId::TINK);
    }
    if (steps(game, entry)) {
        return NumberEntryResult::EDITING;
    }
    if (pressed(game, Action::Confirm) || pressed(game, Action::Start)) {
        return NumberEntryResult::KEPT;
    }
    if (pressed(game, Action::Back) || pressed(game, Action::LeaveField)) {
        entry.value = entry.valueOnEntry;
        return NumberEntryResult::RESTORED;
    }
    if (pressed(game, Action::NextField)) {
        return NumberEntryResult::NEXT_FIELD;
    }
    if (pressed(game, Action::MenuLeft)) {
        movePick(game, entry, -1);
    } else if (pressed(game, Action::MenuRight)) {
        movePick(game, entry, +1);
    }
    return NumberEntryResult::EDITING;
}

bool clickNumberEntry(GameContext& game, NumberEntry& entry, const render::NumberEntryLayout& layout) {
    const retropp::Vec2i                       at  = game.joypad.pointer.cursor;
    const std::optional<render::NumberEntryHit> hit = render::numberEntryHit(layout, entry, at.x, at.y);
    if (!hit) {
        return false;
    }
    switch (hit->part) {
        case render::NumberEntryPart::UP_ARROW:
        case render::NumberEntryPart::DOWN_ARROW: {
            const int           delta = hit->part == render::NumberEntryPart::UP_ARROW ? +1 : -1;
            const std::uint32_t next  = steppedNumber(entry, delta);
            if (next != entry.value) {
                entry.value = next;
                cue(game, SquareSfxId::TINK);
            }
            break;
        }
        case render::NumberEntryPart::LEFT_ARROW:
            movePick(game, entry, -1);
            break;
        case render::NumberEntryPart::RIGHT_ARROW:
            movePick(game, entry, +1);
            break;
        case render::NumberEntryPart::DIGIT:
            entry.place = static_cast<std::uint8_t>(hit->digit);
            break;
    }
    return true;
}

}  // namespace kirpich::systems
