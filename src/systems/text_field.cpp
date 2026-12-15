#include "systems/text_field.h"

#include <algorithm>

namespace kirpich::systems {

namespace {

constexpr char kBackspace = '\b';

// A byte of a multi-byte UTF-8 sequence, lead or continuation: every one has its top bit set.
constexpr bool isMultiByte(char c) noexcept { return (static_cast<unsigned char>(c) & 0x80U) != 0; }

constexpr char lowered(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

}  // namespace

void openTextField(TextField& field, std::uint8_t limit) {
    field.text.fill(' ');
    field.limit = static_cast<std::uint8_t>(
        std::clamp<std::size_t>(limit, std::size_t{1}, kTextFieldCapacity));
    field.place = 0;
}

void turnTextField(TextField& field, int delta) {
    const auto  size = static_cast<int>(kTextFieldWheel.size());
    std::size_t at   = kTextFieldWheel.find(field.text[field.place]);
    if (at == std::string_view::npos) {
        at = kTextFieldWheel.find(' ');
    }
    const int next = ((static_cast<int>(at) + delta) % size + size) % size;
    field.text[field.place] = kTextFieldWheel[static_cast<std::size_t>(next)];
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
                if (field.place == 0 || textFieldValue(field).empty()) {
                    return true;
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
        if (kTextFieldWheel.find(c) == std::string_view::npos) {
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
