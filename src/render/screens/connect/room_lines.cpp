#include "render/screens/connect/room_lines.h"

#include "render/screens/connect/layout.h"

namespace kirpich::render::connect {

std::string roomCountLine(int count, int maxPlayers) {
    return std::to_string(count) + " " + std::string{kOfWord} + " " + std::to_string(maxPlayers);
}

std::string_view roomKindWord(kirpich::RoomKind kind) noexcept {
    switch (kind) {
        case kirpich::RoomKind::SERIES:
            return kSeriesValue;
        case kirpich::RoomKind::KNOCKOUT:
            return kKnockoutValue;
        case kirpich::RoomKind::ENDLESS:
            return kEndlessValue;
    }
    return kEndlessValue;
}

std::string roomRulesLine(const kirpich::GameRules& rules) {
    return std::string{kGhostLabel} + " " + std::string{rules.ghost ? kOnValue : kOffValue};
}

}  // namespace kirpich::render::connect
