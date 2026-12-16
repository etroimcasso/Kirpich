#pragma once

// The opponent's side of the two-player picture: their field in its frame, and their falling piece.
//
// It fills the 96 pixels beside the Game Boy's screen: twelve columns, a frame column either side of
// the ten the field has, by the screen's eighteen rows. Both components draw what the other copy last
// sent (LinkState::opponent) through the gameplay art and the player's own palette, so the two fields
// look alike. The host draws them only while the round is on screen (src/main.cpp).

#include <cstdint>

#include "render/background.h"  // kBackgroundLayerZ
#include "render/picture.h"     // kTwoPlayerPicture
#include "render/sprites.h"     // kScreenWidthPx, kSpriteSizePx
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/link_state.h"
#include "state/playing_field_state.h"  // kPlayingFieldOriginCol

namespace kirpich::render {

// A frame column, the ten field columns and a frame column.
inline constexpr int kOpponentFieldCols = static_cast<int>(kPlayingFieldCols) + 2;

// The first pixel past the Game Boy's screen.
inline constexpr int kOpponentFieldX = kScreenWidthPx;
static_assert(kOpponentFieldX + kOpponentFieldCols * kSpriteSizePx == kTwoPlayerPicture.width,
              "the opponent's field fills the added width exactly");

// The column of the round's own screen the field's left frame is on: the one before the field's first.
inline constexpr int kFieldFrameLeftCol = static_cast<int>(kPlayingFieldOriginCol) - 1;

// How far right of its place on its own screen the opponent's piece is drawn, so it falls in their
// field here: their frame's left column goes to kOpponentFieldX.
inline constexpr int kOpponentPieceOffsetX = kOpponentFieldX - kFieldFrameLeftCol * kSpriteSizePx;

// The background's own depth. The two never share a pixel, and the engine draws layers of one depth in
// the order they were submitted.
inline constexpr const char*  kOpponentFieldLayerKey = "opponent-field";
inline constexpr std::int32_t kOpponentFieldLayerZ   = kBackgroundLayerZ;

// The field in its frame, row-major, kOpponentFieldCols across and kVisibleRows down. The frame's two
// columns are the round's own backdrop's (kMultiplayerGameplayTilemap), so it is the player's frame.
[[nodiscard]] Cells OpponentField(const FieldFrame& field, const TileAtlas& atlas,
                                  std::uint8_t ramp);

// The falling piece: each of its four parts that is on the opponent's screen, kOpponentPieceOffsetX to
// the right, through the first object palette. A piece they have hidden draws nothing. `tick` must
// increment once per simulation tick: it goes into every part's key, so a piece lands on its next cell
// rather than gliding there, as every object of this game does (composeSprites, render/sprites.h).
[[nodiscard]] Sprites OpponentPiece(const FieldFrame& field, std::uint16_t tick,
                                    const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
