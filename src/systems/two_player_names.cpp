#include "systems/two_player_names.h"

#include <algorithm>
#include <cstdint>

#include "data/tilemaps.h"   // kMultiplayerDifficultyTilemap
#include "systems/screen.h"  // writeMapText
#include "systems/two_player_round.h"  // winningTally

namespace kirpich::systems {

namespace {

// `cols` cells of a row from `firstCol` back to the height screen's fill, read from the stored screen: the
// first cell inside its frame on that row.
void clearToFill(BackgroundMap& map, std::size_t row, std::size_t firstCol, std::size_t cols) {
    const std::uint8_t fill = kMultiplayerDifficultyTilemap[row][kHeightInteriorFirstCol];
    std::fill_n(map[row].begin() + static_cast<std::ptrdiff_t>(firstCol), cols, fill);
}

void writePlate(BackgroundMap& map, std::size_t row, std::string_view name) {
    clearToFill(map, row, kWidePlateCol, kWidePlateCols);
    writeMapText(map, row, plateCol(name.size()), name);
}

// The word and a space after it, which a stacked title's names stand clear of.
constexpr std::size_t kStackedVersusCols = kVersusWord.size() + 1;

}  // namespace

TwoPlayerSides twoPlayerSides(const GameContext& game, const PlayerProfile* own) noexcept {
    TwoPlayerSide mine;
    if (own != nullptr) {
        mine = {.name = own->name, .ownIcon = own->iconEdited};
    }
    TwoPlayerSide theirs;
    if (const auto& other = game.link.opponentProfile) {
        theirs = {.name = other->name, .ownIcon = other->iconEdited};
    }
    if (game.multiplayer.role == SerialRole::MASTER) {
        return {.master = mine, .slave = theirs};
    }
    return {.master = theirs, .slave = mine};
}

std::string_view sideName(const TwoPlayerSide& side, SerialRole role) noexcept {
    if (side.name) {
        return usernameText(*side.name);
    }
    return role == SerialRole::MASTER ? kMarioName : kLuigiName;
}

std::string heightTitleText(const TwoPlayerSides& sides) {
    std::string title{sideName(sides.master, SerialRole::MASTER)};
    title += ' ';
    title += kVersusWord;
    title += sideName(sides.slave, SerialRole::SLAVE);
    return title;
}

bool heightTitleFits(const TwoPlayerSides& sides) noexcept {
    const std::size_t length = sideName(sides.master, SerialRole::MASTER).size() + 1 + kVersusWord.size() +
                               sideName(sides.slave, SerialRole::SLAVE).size();
    return length <= kHeightInteriorCols;
}

StackedTitleColumns stackedTitleColumns(const TwoPlayerSides& sides) noexcept {
    const std::size_t longer = std::max(sideName(sides.master, SerialRole::MASTER).size(),
                                        sideName(sides.slave, SerialRole::SLAVE).size());
    const std::size_t vsCol  = heightTitleCol(kStackedVersusCols + longer);
    return {.vsCol = vsCol, .nameCol = vsCol + kStackedVersusCols};
}

void writeHeightScreenNames(BackgroundMap& map, const TwoPlayerSides& sides) {
    writePlate(map, kMasterPlateRow, sideName(sides.master, SerialRole::MASTER));
    writePlate(map, kSlavePlateRow, sideName(sides.slave, SerialRole::SLAVE));

    clearToFill(map, kHeightTitleRow, kHeightInteriorFirstCol, kHeightInteriorCols);
    if (heightTitleFits(sides)) {
        const std::string title = heightTitleText(sides);
        writeMapText(map, kHeightTitleRow, heightTitleCol(title.size()), title);
    } else {
        writeMapText(map, kHeightTitleRow, stackedTitleColumns(sides).vsCol, kVersusWord);
    }
}

std::uint8_t resultStamps(std::uint8_t wins, const GameRules& rules) noexcept {
    if (rules.wins > kDefaultWins) {
        return wins == 0 ? 0 : 1;
    }
    return wins == winningTally(rules) && rules.wins == kDefaultWins ? kDefaultWins : wins;
}

}  // namespace kirpich::systems
