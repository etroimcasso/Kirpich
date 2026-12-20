#pragma once

// Who plays each side of a two-player game, and where the cartridge's two-player screens name them.
//
// A player with a username is named by it, and a player with an icon of their own is pictured by it; a
// player with neither is MARIO or LUIGI, with that face, by the role their copy took. Both answers come
// from one function (twoPlayerSides), which the handlers that write the screens and the frame that draws
// over them (render/two_player_names.h) both ask, so what is written and what is drawn always agree.
//
// The places are here because both of them read them: the height screen's title and plates, whose names are
// cells of the background map, and the victory and defeat screens' plates, boxes and WINS line, whose names
// and icons are drawn over cells the handler leaves blank - the art those screens load has no font.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <kirpich/serial_role.h>

#include "state/display_state.h"   // BackgroundMap
#include "state/player_profile.h"  // Username, kUsernameLength, PlayerProfile
#include "systems/game_context.h"

namespace kirpich::systems {

// ── The sides ───────────────────────────────────────────────────────────────────────────────────────

// One side of a two-player game as its screens name and picture it: the player's username, or nothing when
// they have set none, and whether they have an icon of their own, drawn or taken from the library, which
// then stands where the face would.
struct TwoPlayerSide {
    std::optional<Username> name{};
    bool                    ownIcon = false;

    friend constexpr bool operator==(const TwoPlayerSide&, const TwoPlayerSide&) = default;
};

// The master's side and the slave's.
struct TwoPlayerSides {
    TwoPlayerSide master{};
    TwoPlayerSide slave{};

    friend constexpr bool operator==(const TwoPlayerSides&, const TwoPlayerSides&) = default;
};

// The two sides of this copy's game: this player's side from `own` by this copy's role, and the other
// player's from the profile the link holds (LinkState::opponentProfile). A side whose profile is missing -
// `own` null, or nothing held for the other player - has no name and no icon.
[[nodiscard]] TwoPlayerSides twoPlayerSides(const GameContext& game, const PlayerProfile* own) noexcept;

// The name a side plays under with no username: MARIO the master, LUIGI the slave.
inline constexpr std::string_view kMarioName = "mario";
inline constexpr std::string_view kLuigiName = "luigi";

// The name a side plays under: its username, or the one `role` gives it. A username's view points into
// `side` and is valid while it is.
[[nodiscard]] std::string_view sideName(const TwoPlayerSide& side, SerialRole role) noexcept;

// ── The height screen ───────────────────────────────────────────────────────────────────────────────

// The screen's frame takes columns 0 and 19 (kMultiplayerDifficultyTilemap), so its interior is eighteen
// columns from column 1.
inline constexpr std::size_t kHeightInteriorFirstCol = 1;
inline constexpr std::size_t kHeightInteriorCols     = 18;

// The rows the names are on: the title's, the master's plate under its box, and the slave's under its own.
inline constexpr std::size_t kHeightTitleRow = 2;
inline constexpr std::size_t kMasterPlateRow = 9;
inline constexpr std::size_t kSlavePlateRow  = 16;

// A plate is as many cells as its name has characters. A name of five or fewer starts at kPlateCol; a longer
// one a column to the left, so its sixth letter is taken on that side and its seventh and eighth on the
// right. kWidePlateCols is every column a plate can take.
inline constexpr std::size_t kPlateCol      = 3;
inline constexpr std::size_t kWidePlateCol  = 2;
inline constexpr std::size_t kPlateLength   = 5;
inline constexpr std::size_t kWidePlateCols = kUsernameLength;

[[nodiscard]] constexpr std::size_t plateCol(std::size_t nameLength) noexcept {
    return nameLength > kPlateLength ? kWidePlateCol : kPlateCol;
}

// What stands between the title's two names.
inline constexpr std::string_view kVersusWord = "vs.";

// The title on one line as the stored screen spaces it, `mario vs.luigi`: the master's name, a space, `vs.`,
// and the slave's name straight after it.
[[nodiscard]] std::string heightTitleText(const TwoPlayerSides& sides);

// Whether that line fits between the frame's two sides. A title that does not is stacked: `vs.` alone on the
// title row, and the two names above it and below it (render/two_player_names.h).
[[nodiscard]] bool heightTitleFits(const TwoPlayerSides& sides) noexcept;

// The column a one-line title of `titleLength` characters starts at, centered in the interior. An odd column
// left over goes to the left, which puts `mario vs.luigi` at column 3, where the stored screen has it.
[[nodiscard]] constexpr std::size_t heightTitleCol(std::size_t titleLength) noexcept {
    return kHeightInteriorFirstCol + (kHeightInteriorCols - titleLength + 1) / 2;
}

// A stacked title's columns: the word's, and the one both names start at, past the word and a space. The
// block - the word, the space and the longer name - is centered as a one-line title is.
struct StackedTitleColumns {
    std::size_t vsCol   = 0;
    std::size_t nameCol = 0;

    friend constexpr bool operator==(const StackedTitleColumns&, const StackedTitleColumns&) = default;
};
[[nodiscard]] StackedTitleColumns stackedTitleColumns(const TwoPlayerSides& sides) noexcept;

// Write the two plates and the title into `map`, which holds the stored height screen: the rows' name cells
// back to the screen's own fill, then each plate at plateCol, and the title on one line, or `vs.` alone for a
// title that is stacked. Two sides with no username write the stored screen's own cells, so it is unchanged.
void writeHeightScreenNames(BackgroundMap& map, const TwoPlayerSides& sides);

// ── The victory and defeat screens ──────────────────────────────────────────────────────────────────

// The two plates: the other side's in the top banner and this side's in the bottom one. Each is five
// characters wide. A longer name takes a second line, on the row above, and its plate grows to hold both.
inline constexpr std::size_t kResultTopNameRow    = 2;
inline constexpr std::size_t kResultBottomNameRow = 16;
inline constexpr std::size_t kResultNameCol       = 1;
inline constexpr std::size_t kResultNameLength    = 5;

// The boxes beside each plate, one for every round that side has won: the row and column of the first one's
// top-left cell, and the columns from one to the next. A stamp fills a box's inside, two cells by two.
inline constexpr std::size_t kResultTopStampsRow    = 1;
inline constexpr std::size_t kResultBottomStampsRow = 15;
inline constexpr std::size_t kResultStampsCol       = 7;
inline constexpr std::size_t kResultStampPitch      = 3;

// How many of a side's boxes are stamped with its face at a tally of `wins` in a match played to `rules`. To
// four wins or fewer: one a win, and all four at the five a match to four is shown as. Past four wins: the
// face in the first box once the side has won a round, the tally's digits standing in the boxes after it
// (render/two_player_names.h, ResultTallies), and none before.
[[nodiscard]] std::uint8_t resultStamps(std::uint8_t wins, const GameRules& rules) noexcept;

// The boxes a side's row has: the face and three digits past four wins.
inline constexpr std::size_t kResultBoxes = 4;

// Where a won match's line starts: the winner's name, then WINS!, across the middle of the screen.
inline constexpr std::size_t kWinsTextRow = 5;
inline constexpr std::size_t kWinsTextCol = 5;

}  // namespace kirpich::systems
