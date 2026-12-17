#pragma once

// The players' icons and names drawn over the cartridge's two-player screens.
//
// Most of a username's places are cells of the background map, which the handlers write
// (systems/two_player_names.h). What is here is what a cell cannot be:
//
//   - a player's icon, which has no tile, where their face would stand, the jumping winner's included;
//   - the height screen's two names when its title does not fit on one line, which stand four pixels off the
//     eight-pixel grid;
//   - the names on a victory or defeat screen, whose art has no font.
//
// The icons and the names go among the frame's sprites. The stacked title's plates are regions of the
// background layer, so they cover the screen's pattern and the names stand over them.

#include <cstdint>

#include "render/icon_sheet.h"
#include "render/sprites.h"  // kSpriteSizePx
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/multiplayer_state.h"
#include "systems/game_context.h"
#include "systems/two_player_names.h"

namespace kirpich::render {

// ── When ────────────────────────────────────────────────────────────────────────────────────────────

// Whether the height screen is the one up: from SELECT_2P_HEIGHT, whose init laid it, through INIT_2P_GAME,
// which shows it until its handler draws the round.
[[nodiscard]] bool twoPlayerHeightScreenShown(const systems::GameContext& game) noexcept;

// Whether the height screen's boxes hold their faces, which is when an icon stands in one: SELECT_2P_HEIGHT
// alone. The round start clears the face objects as it leaves for INIT_2P_GAME, so they go a frame before the
// screen does.
[[nodiscard]] bool twoPlayerHeightFacesShown(const systems::GameContext& game) noexcept;

// Whether a victory or defeat screen is up: the link-cable art is loaded in two-player play. Drawing the
// screen loads it and the next height screen or round replaces it, so this holds through the rematch's wait,
// while the screen still shows. The Buran launch scene loads the same art in one-player play.
[[nodiscard]] bool twoPlayerResultShown(const systems::GameContext& game) noexcept;

// ── The icons ───────────────────────────────────────────────────────────────────────────────────────

// Where a face stands, in screen pixels: in the height screen's two boxes, and in the round's own box beside
// the field. They are the places of the objects in src/data/misc.h.
inline constexpr int kHeightMasterFaceX = 32;
inline constexpr int kHeightMasterFaceY = 48;
inline constexpr int kHeightSlaveFaceX  = 32;
inline constexpr int kHeightSlaveFaceY  = 104;
inline constexpr int kRoundFaceX        = 124;
inline constexpr int kRoundFaceY        = 8;

// The icons on the height screen: the master's in the upper box and the slave's in the lower, each only for a
// side with an icon of its own, over that side's sheet. Keyed `2p-icon-master` and `2p-icon-slave`. A sheet
// that holds no upload draws nothing.
[[nodiscard]] Sprites HeightScreenIcons(const systems::TwoPlayerSides& sides, const IconSheet& masterSheet,
                                        const IconSheet& slaveSheet, const TileAtlas& atlas,
                                        std::uint8_t ramp);

// This player's icon in the round's box, only for a side with an icon of its own. Keyed `2p-icon-round`.
[[nodiscard]] Sprites RoundIcon(const systems::TwoPlayerSide& own, const IconSheet& ownSheet,
                                const TileAtlas& atlas, std::uint8_t ramp);

// ── The stacked title ───────────────────────────────────────────────────────────────────────────────

// The top of the title's row, and how far each name stands from it: the master's above, the slave's below.
// The row between them keeps `vs.`, and the lower name ends clear of the box under it.
inline constexpr int kHeightTitleY = static_cast<int>(systems::kHeightTitleRow) * kSpriteSizePx;
inline constexpr int kStackedLift  = 4;

// The two names of a title that does not fit on one line, in ink, both from the stacked name column
// (systems::stackedTitleColumns); nothing while it fits.
[[nodiscard]] Sprites StackedTitleNames(const systems::TwoPlayerSides& sides, const TileAtlas& atlas,
                                        std::uint8_t ramp);

// The plate under each of those names: a filled rectangle the name's width and a glyph high, in the ramp's
// lightest shade, so the name stands on white as a font cell of the map does. Keyed `2p-plate-master` and
// `2p-plate-slave`; nothing while the title fits. They belong on the background layer.
[[nodiscard]] Regions StackedTitlePlates(const systems::TwoPlayerSides& sides, const TileAtlas& atlas,
                                         std::uint8_t ramp);

// ── The victory and defeat screens ──────────────────────────────────────────────────────────────────

// Where the names start across, on the plates and in a won match's line, and the line's top.
inline constexpr int kResultNameX = static_cast<int>(systems::kResultNameCol) * kSpriteSizePx;
inline constexpr int kWinsNameX   = static_cast<int>(systems::kWinsTextCol) * kSpriteSizePx;
inline constexpr int kWinsNameY   = static_cast<int>(systems::kWinsTextRow) * kSpriteSizePx;

// The usernames on a victory or defeat screen, in ink, over the cells its handler leaves blank: the other
// side's on the top plate and this side's, by `multiplayer.role`, on the bottom one. A name longer than five
// characters is on two lines, its first five on the row above the rest. At a tally of five the winner's name
// is also written out before WINS!. A side with no username draws nothing, its plate reading the banner's own
// letters.
[[nodiscard]] Sprites ResultNames(const systems::TwoPlayerSides& sides, const MultiplayerState& multiplayer,
                                  const TileAtlas& atlas, std::uint8_t ramp);

// The players' icons on a victory or defeat screen: one in a box of a side's row for each round it has won
// (systems::resultStamps), over that side's sheet, only for a side with an icon of its own. Keyed
// `2p-stamp-top-<n>` and `2p-stamp-bottom-<n>` from 0. The other side's boxes are the banner's face stamps.
[[nodiscard]] Sprites ResultIcons(const systems::TwoPlayerSides& sides, const MultiplayerState& multiplayer,
                                  const IconSheet& masterSheet, const IconSheet& slaveSheet,
                                  const TileAtlas& atlas, std::uint8_t ramp);

// The depth the winner's icon is drawn at: over every object, whose depths run from 0 to one less than this
// (render/sprites.h).
inline constexpr std::int32_t kWinnerIconZ = 40;

// How far below the top of the big winner's head tiles the icon stands, by whose body it is on. Mario's head
// is drawn lower in its tiles than Luigi's, and the icon's foot meets the shoulders of each.
inline constexpr int kMarioHeadDrop = 2;
inline constexpr int kLuigiHeadDrop = 0;

// This player's icon for a head on the big winner of a victory screen, only with an icon of their own. It
// stands where the game's own object for the head is this frame, so it jumps with the body and goes when the
// objects are cleared. Nothing on a defeat screen: its big character is the loser, and its small winner is
// drawn from behind. Keyed `2p-icon-winner-<y>`, so it arrives at each end of a jump as the body does rather
// than easing there.
[[nodiscard]] Sprites WinnerIcon(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                                 const IconSheet& ownSheet, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
