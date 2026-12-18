#include "systems/text_field.h"

#include <algorithm>
#include <cassert>

#include <kirpich/action.h>

#include "data/sfx.h"        // SquareSfxId
#include "render/components/text_field.h"  // TextFieldLayout, textFieldArrowAt, textFieldPlaceAt
#include "retropp/input.h"   // actionId
#include "systems/game_context.h"
#include "systems/input.h"   // keyRepeatFire

namespace kirpich::systems {

namespace {

constexpr char kBackspace = '\b';

// What A starts a blank place of an IN_ORDER field at.
constexpr char kFirstLetter = 'a';

// A byte of a multi-byte UTF-8 sequence, lead or continuation: every one has its top bit set.
constexpr bool isMultiByte(char c) noexcept { return (static_cast<unsigned char>(c) & 0x80U) != 0; }

constexpr char lowered(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

bool held(const GameContext& game, Action action) {
    return game.joypad.held.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

// Whether B, with nowhere further back to go, leaves the field.
bool backLeaves(const TextField& field) {
    return field.place == 0 ||
           (field.entry == TextFieldEntry::FREE && textFieldValue(field).empty());
}

// The directions, on the key repeat. Returns whether one was down, which makes it the frame's input.
bool directions(GameContext& game, TextField& field) {
    struct Repeated {
        Action action;
        int    turn;
        int    move;
    };
    constexpr std::array kRepeated{
        Repeated{Action::MenuUp, +1, 0},
        Repeated{Action::MenuDown, -1, 0},
        Repeated{Action::MenuRight, 0, +1},
        Repeated{Action::MenuLeft, 0, -1},
    };
    for (const Repeated& direction : kRepeated) {
        if (direction.move != 0 && field.entry != TextFieldEntry::FREE) {
            continue;
        }
        const bool isPressed = pressed(game, direction.action);
        const bool isHeld    = held(game, direction.action);
        if (!isPressed && !isHeld) {
            continue;
        }
        if (keyRepeatFire(game.flow.keyRepeatTimer, isPressed, isHeld)) {
            if (direction.turn != 0) {
                turnTextField(field, direction.turn);
                cue(game, SquareSfxId::TINK);
            } else {
                moveTextFieldPlace(field, direction.move);
            }
        }
        return true;
    }
    return false;
}

// What the keyboard typed this tick, less the Backspaces of a key held since before the cursor came here.
bool typeThisTick(TextField& field, std::string_view typed) {
    if (field.backspaceWait == 0) {
        return typeIntoTextField(field, typed);
    }
    if (typed.find(kBackspace) == std::string_view::npos) {
        --field.backspaceWait;
    } else {
        field.backspaceWait = kHeldBackspaceTicks;
    }
    for (std::size_t i = 0; i < typed.size(); ++i) {
        if (typed[i] != kBackspace) {
            typeIntoTextField(field, typed.substr(i, 1));
        }
    }
    return false;
}

// A: the pick forward; in an IN_ORDER field, a blank place it reaches starts at `a`, and A on the last
// place finishes.
TextFieldResult forward(GameContext& game, TextField& field) {
    const bool moved = moveTextFieldPlace(field, +1);
    if (field.entry == TextFieldEntry::FREE) {
        return TextFieldResult::EDITING;
    }
    if (!moved) {
        return TextFieldResult::FINISHED;
    }
    if (field.text[field.place] == ' ') {
        field.text[field.place] = kFirstLetter;
    }
    cue(game, SquareSfxId::CHANGE_SCREEN);
    return TextFieldResult::EDITING;
}

}  // namespace

void openTextField(TextField& field, std::uint8_t limit, std::string_view wheel,
                   TextFieldEntry entry) {
    assert(wheel.find(' ') != std::string_view::npos && "a field's wheel holds the space");
    field.text.fill(' ');
    field.limit = static_cast<std::uint8_t>(
        std::clamp<std::size_t>(limit, std::size_t{1}, kTextFieldCapacity));
    field.wheel = wheel;
    field.entry = entry;
    field.place = 0;
    field.backspaceWait = 0;
}

void ignoreHeldBackspace(TextField& field) { field.backspaceWait = kHeldBackspaceTicks; }

void clickTextField(GameContext& game, TextField& field, const render::TextFieldLayout& layout, bool focused) {
    const retropp::Vec2i at = game.joypad.pointer.cursor;
    if (const int turn = focused ? render::textFieldArrowAt(layout, field.place, at.x, at.y) : 0; turn != 0) {
        turnTextField(field, turn);
        cue(game, SquareSfxId::TINK);
    } else if (const auto place = render::textFieldPlaceAt(layout, field.limit, at.x, at.y)) {
        pickTextFieldPlace(field, *place);
    }
}

TextFieldResult textFieldFrame(GameContext& game, TextField& field) {
    const bool nothingToClear = typeThisTick(
        field, {game.joypad.typed.begin(), game.joypad.typed.size()});

    if (pressed(game, Action::Start)) {
        return TextFieldResult::FINISHED;
    }
    if (pressed(game, Action::NextField)) {
        return TextFieldResult::NEXT_FIELD;
    }
    if (nothingToClear || pressed(game, Action::LeaveField) ||
        (pressed(game, Action::Back) && backLeaves(field))) {
        return TextFieldResult::BACKED_OUT;
    }
    if (directions(game, field)) {
        return TextFieldResult::EDITING;
    }
    if (pressed(game, Action::Confirm)) {
        return forward(game, field);
    }
    if (pressed(game, Action::Back)) {
        moveTextFieldPlace(field, -1);
    }
    return TextFieldResult::EDITING;
}

void turnTextField(TextField& field, int delta) {
    const auto  size = static_cast<int>(field.wheel.size());
    std::size_t at   = field.wheel.find(field.text[field.place]);
    if (at == std::string_view::npos) {
        at = field.wheel.find(' ');
    }
    const int next = ((static_cast<int>(at) + delta) % size + size) % size;
    field.text[field.place] = field.wheel[static_cast<std::size_t>(next)];
}

void pickTextFieldPlace(TextField& field, int place) {
    const int end  = static_cast<int>(textFieldValue(field).size());
    const int last = static_cast<int>(field.limit) - 1;
    field.place    = static_cast<std::uint8_t>(std::clamp(place, 0, std::min(end, last)));
}

bool moveTextFieldPlace(TextField& field, int delta) {
    const int next = static_cast<int>(field.place) + delta;
    if (next < 0 || next >= static_cast<int>(field.limit)) {
        return false;
    }
    field.place = static_cast<std::uint8_t>(next);
    return true;
}

bool typeIntoTextField(TextField& field, std::string_view typed) {
    for (const char raw : typed) {
        if (raw == kBackspace) {
            if (field.text[field.place] == ' ') {
                if (textFieldValue(field).empty()) {
                    return true;
                }
                if (field.place == 0) {
                    continue;
                }
                --field.place;
            }
            field.text[field.place] = ' ';
            continue;
        }
        if (isMultiByte(raw)) {
            continue;
        }
        const char c = lowered(raw);
        if (field.wheel.find(c) == std::string_view::npos) {
            continue;
        }
        field.text[field.place] = c;
        if (field.place + 1 < field.limit) {
            ++field.place;
        }
    }
    return false;
}

std::string_view textFieldValue(const TextField& field) {
    std::size_t end = field.limit;
    while (end > 0 && field.text[end - 1] == ' ') {
        --end;
    }
    return {field.text.data(), end};
}

}  // namespace kirpich::systems
