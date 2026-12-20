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

#include <cstddef>
#include <cstdint>
#include <vector>

#include "render/icon_sheet.h"
#include "render/sprites.h"  // kSpriteSizePx
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/game_rules.h"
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
// characters is on two lines, its first five on the row above the rest. At the tally that wins a match played
// to `rules` (systems::winningTally) the winner's name is also written out before WINS!. A side with no
// username draws nothing, its plate reading the banner's own letters.
[[nodiscard]] Sprites ResultNames(const systems::TwoPlayerSides& sides, const MultiplayerState& multiplayer,
                                  const GameRules& rules, const TileAtlas& atlas, std::uint8_t ramp);

// The players' icons on a victory or defeat screen: in the boxes of a side's row its face would be stamped in
// (systems::resultStamps) - one a round won, or past four wins the first box alone - over that side's sheet,
// only for a side with an icon of its own. Keyed `2p-stamp-top-<n>` and `2p-stamp-bottom-<n>` from 0. The
// other side's boxes are the banner's face stamps.
[[nodiscard]] Sprites ResultIcons(const systems::TwoPlayerSides& sides, const MultiplayerState& multiplayer,
                                  const GameRules& rules, const IconSheet& masterSheet,
                                  const IconSheet& slaveSheet, const TileAtlas& atlas, std::uint8_t ramp);

// Past four wins, each side's tally on a victory or defeat screen: its decimal digits in ink, a digit a box
// from the second box on, each centered in its box's inside (kTallyInset from the inside's corner), after the
// face or icon in the first. The other side's on the top row and this side's on the bottom one, by
// `multiplayer.role`. A tally of zero draws nothing; to four wins or fewer nothing is drawn, the stamps
// counting the rounds. Keyed `2p-tally-top-<n>` and `2p-tally-bottom-<n>` from 0, the first digit 0.
inline constexpr int kTallyInset = 4;
[[nodiscard]] Sprites ResultTallies(const MultiplayerState& multiplayer, const GameRules& rules,
                                    const TileAtlas& atlas, std::uint8_t ramp);

// The depths the big winner's shoulders and icon are drawn at. The objects' depths run from 0 to one less than
// kWinnerShouldersZ (render/sprites.h), the big winner's own the top sixteen of them, kWinnerUnderArmsZ + 1 up.
// While the winner stands its shoulders are over every object and its icon over those; while it jumps with its
// arms up the shoulders are under every object of its, so the raised arms are drawn over them.
inline constexpr std::int32_t kWinnerShouldersZ = 40;
inline constexpr std::int32_t kWinnerIconZ      = kWinnerShouldersZ + 1;
inline constexpr std::int32_t kWinnerUnderArmsZ = 23;

// How far below the top of the big winner's head tiles the icon stands, by whose body it is on. Mario's head
// is drawn lower in its tiles than Luigi's.
inline constexpr int kMarioHeadDrop = 4;
inline constexpr int kLuigiHeadDrop = 0;

// How far below the top of the icon the shoulders stand: their top half under its bottom half.
inline constexpr int kShouldersBelowIcon = 8;

// This player's icon for a head on the big winner of a victory screen, only with an icon of their own. It
// stands where the game's own object for the head is this frame, so it jumps with the body and goes when the
// objects are cleared. Nothing on a defeat screen: its big character is the loser, and its small winner is
// drawn from behind. Keyed `2p-icon-winner-<y>`, so it arrives at each end of a jump as the body does rather
// than easing there.
[[nodiscard]] Sprites WinnerIcon(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                                 const IconSheet& ownSheet, const TileAtlas& atlas, std::uint8_t ramp);

// The object buffer's entries that draw the big winner's head - the upper and lower head tile of each of its
// two halves - while this player's icon is drawn in its place (WinnerIcon, the same conditions and an uploaded
// sheet), and nothing otherwise. The host leaves them out of the frame's objects (composeSprites,
// render/sprites.h), so the cartridge's head does not show through the icon's transparent pixels. The same four
// entries on Mario's victory screen and Luigi's.
[[nodiscard]] std::vector<std::size_t> winnerHeadObjects(const systems::GameContext& game,
                                                         const systems::TwoPlayerSide& own,
                                                         const IconSheet&             ownSheet);

// The shoulders under that icon (render/shoulders_pixels.h): Mario's or Luigi's by whose body the big winner
// is, and Luigi's arms-up picture while his arms are up, one 16 x 8 sprite at the icon's x and
// kShouldersBelowIcon under its top, through the same palette as the icon. They are drawn whenever the icon
// is, unless `wearsShoulders` is false - the icon is one of the game's own faces, which carry their own
// (iconWearsShoulders, render/icon_library.h) - or the pose's picture is not loaded (TileAtlas::marioShoulders,
// TileAtlas::luigiShoulders, TileAtlas::luigiArmsUpShoulders). Standing, they are at kWinnerShouldersZ; with the
// arms up, at kWinnerUnderArmsZ. Keyed `2p-shoulders-winner-<y>`, so they arrive with the icon.
[[nodiscard]] Sprites WinnerShoulders(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                                      bool wearsShoulders, const TileAtlas& atlas, std::uint8_t ramp);

// The big Mario's two raised hands (render/raised_hand_pixels.h), drawn in place of the hand's own objects
// while his arms are up beside an icon that wears shoulders: the 16 x 8 picture on the second row of the
// body's tiles at its left edge, and the same picture mirrored beside it, through the same palette as the
// icon. Each is at the depth of the object it stands for, so the icon is over it and the shoulders under.
// Nothing with the arms down, on Luigi, when `wearsShoulders` is false, or when the picture is not loaded
// (TileAtlas::marioRaisedHand). Keyed `2p-hand-winner-left-<y>` and `2p-hand-winner-right-<y>`, so they
// arrive with the body.
[[nodiscard]] Sprites WinnerRaisedHands(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                                        bool wearsShoulders, const TileAtlas& atlas, std::uint8_t ramp);

// The lower part of the big Luigi's two raised arms (render/raised_arm_pixels.h), drawn where the head's lower
// tiles were while his arms are up beside an icon that wears shoulders: the 8 x 8 picture at the place of the
// left half's tile, and the same picture mirrored at the right half's, through the same palette as the icon.
// Each is at the depth of the object it stands for, so the icon is over it and the shoulders under. Nothing
// with the arms down, on Mario, when `wearsShoulders` is false, or when the picture is not loaded
// (TileAtlas::luigiRaisedArm). Keyed `2p-arm-winner-left-<y>` and `2p-arm-winner-right-<y>`, so they arrive
// with the body.
[[nodiscard]] Sprites WinnerRaisedArms(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                                       bool wearsShoulders, const TileAtlas& atlas, std::uint8_t ramp);

// The object buffer's entries that draw the big Mario's raised hands - the outer tile of the second row in
// each of its two halves - while WinnerRaisedHands draws them (the same conditions), and nothing otherwise.
// The host leaves them out of the frame's objects with winnerHeadObjects' entries.
[[nodiscard]] std::vector<std::size_t> winnerHandObjects(const systems::GameContext& game,
                                                         const systems::TwoPlayerSide& own,
                                                         bool wearsShoulders, const TileAtlas& atlas);

}  // namespace kirpich::render
