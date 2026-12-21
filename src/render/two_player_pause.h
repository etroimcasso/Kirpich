#pragma once

// The pause screen of a two-player round: what a one-player pause shows, over the round.
//
// A one-player pause switches to a map of its own - the field blank, the message saying Start continues
// the game, the settings hint under it, and neither piece on screen. A two-player pause stays on the map
// in play, so the same picture is drawn over it: the field's ten columns, and the next-piece box
// emptied. The player's face, the gauge and the rest of the panel stay as they are.
//
// It is drawn and never written into the map, because the map is what the other copy is sent of this
// field (systems/opponent_field.h).

#include <cstdint>

#include "render/sprites.h"  // kSpriteLayerZ
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/playing_field_state.h"  // kPlayingFieldRows, kPlayingFieldCols
#include "systems/game_context.h"

namespace kirpich::render {

// The next-piece box's inside, on the two-player panel.
inline constexpr int kPreviewBoxCol    = 15;
inline constexpr int kPreviewBoxRow    = 13;
inline constexpr int kPreviewBoxWidth  = 4;
inline constexpr int kPreviewBoxHeight = 4;

// Over the field and over both pieces.
inline constexpr std::int32_t kTwoPlayerPauseZ = kSpriteLayerZ + 1;

// Whether the pause screen is up: a two-player round is on screen and paused, on either copy.
[[nodiscard]] bool twoPlayerPauseShown(const systems::GameContext& game) noexcept;

// The paused field, ten cells across and eighteen down, as the one-player paused screen has it. The
// message that Start continues the game is there only with `canContinue`: in a two-player round that is
// the copy that paused (LinkState::pausedHere), and Start does nothing on the other. The settings hint
// is there on both. While `mouseHere` (ScreenUiState::pauseMouseHere) the message and the hint say to click, and
// otherwise they name Start and A. The
// room hint, "hit select" over "room" under it, is there only with `roomHint`: on a room host's copy
// (systems::hostsRoomRound), whichever copy paused, since Select opens the Room menu there.
[[nodiscard]] Cells PausedField(bool canContinue, bool roomHint, bool mouseHere, const TileAtlas& atlas,
                                std::uint8_t ramp);

// The pause screen's two layers, each placed where it goes on the Game Boy's screen: the paused field
// (`pause-field`) and the emptied next-piece box (`pause-preview`).
[[nodiscard]] Layers TwoPlayerPauseScreen(bool canContinue, bool roomHint, bool mouseHere, const TileAtlas& atlas,
                                          std::uint8_t ramp);

}  // namespace kirpich::render
