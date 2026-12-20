#include "render/screens/room/spectate_screen.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <kirpich/serial_role.h>
#include <kirpich/sprite_id.h>

#include "data/tilemaps.h"               // kMultiplayerGameplayTilemap
#include "render/background.h"            // kBackgroundLayerZ, kVisibleRows
#include "render/components/glyphs.h"     // paletteFrom
#include "render/components/player_card.h"
#include "render/components/profile_icon.h"
#include "render/components/sprite_layer.h"
#include "render/components/tile_layer.h"
#include "render/glyph_extras.h"
#include "render/icon_library.h"  // iconWearsShoulders
#include "render/opponent_field.h"
#include "render/screens/get_ready/layout.h"  // kOwnFieldX, kOtherFieldX
#include "render/screens/get_ready/screen.h"  // FieldCountdown
#include "render/screens/room/layout.h"
#include "render/sprites.h"           // kSpriteLayerZ
#include "render/two_player_names.h"  // kRoundFaceX, kRoundFaceY
#include "render/watched.h"
#include "state/player_profile.h"     // kLightestShade
#include "state/engine_state.h"       // OamEntry
#include "systems/game_context.h"
#include "systems/sprite_renderer.h"  // kPreviewPieceOamStart
#include "systems/two_player_names.h"    // TwoPlayerSides
#include "systems/two_player_victory.h"  // kBigWinnerSlot

namespace kirpich::render {

using namespace room;

namespace {

using kirpich::GameRules;
using kirpich::GameState;
using kirpich::RoomState;
using kirpich::ScreenFrame;
using kirpich::SerialRole;

constexpr std::size_t kMasterSeat     = 0;
constexpr std::size_t kChallengerSeat = 1;

// The next piece's four objects, which the challenger's portrait takes the place of.
constexpr std::array<std::size_t, 4> kPreviewObjects{
    systems::kPreviewPieceOamStart, systems::kPreviewPieceOamStart + 1, systems::kPreviewPieceOamStart + 2,
    systems::kPreviewPieceOamStart + 3};

const IconSheet& sheetOf(std::span<const IconSheet> sheets, std::size_t seat) {
    static const IconSheet kNone{};
    return seat < sheets.size() ? sheets[seat] : kNone;
}

void add(Sprites& out, const Sprites& more) { out.insert(out.end(), more.begin(), more.end()); }

// The match's two sides as the room holds them: the master the first seat, the challenger the second.
systems::TwoPlayerSides sidesOf(const RoomState& room) {
    systems::TwoPlayerSides sides;
    if (room.roster.size() > kMasterSeat) {
        sides.master = {.name = room.roster[kMasterSeat].name, .ownIcon = room.roster[kMasterSeat].iconEdited};
    }
    if (room.roster.size() > kChallengerSeat) {
        sides.slave = {.name = room.roster[kChallengerSeat].name, .ownIcon = room.roster[kChallengerSeat].iconEdited};
    }
    return sides;
}

// The winner's copy as far as its victory screen's own drawing reads it, rebuilt from the screen it sent: the
// object buffer, the tile set, the big winner's pose, its role and both tallies.
systems::GameContext celebratingCopy(const ScreenFrame& frame) {
    systems::GameContext copy;
    for (std::size_t i = 0; i < kScreenObjects; ++i) {
        copy.engine.oam[i] = OamEntry{.y        = frame.objectY[i],
                                      .x        = frame.objectX[i],
                                      .tile     = frame.objectTile[i],
                                      .yflip    = frame.objectYflip[i],
                                      .xflip    = frame.objectXflip[i],
                                      .palette1 = frame.objectPalette1[i]};
    }
    copy.spriteRenderer.slots[systems::kBigWinnerSlot].spriteId = static_cast<SpriteId>(frame.winnerPose);
    copy.display.sheet                                          = watchedSheet(frame);
    copy.flow.gameState                                         = GameState::TWO_PLAYER_VICTORY;
    copy.multiplayer.isMultiplayer                              = true;
    copy.multiplayer.role                                       = static_cast<SerialRole>(frame.role);
    copy.multiplayer.ourWins                                    = frame.ourWins;
    copy.multiplayer.theirWins                                  = frame.theirWins;
    return copy;
}

// The winner's victory screen: its map and objects, and over them what the winner's own copy draws there - the
// two names, the icons in the stamps' boxes, the tallies past four, and the big winner's icon with its shoulders,
// raised hands and arms in place of the cartridge's head and hands, which are left out.
Layers Celebration(const RoomState& room, const GameRules& rules, std::span<const IconSheet> roomIcons,
                   const IconLibrary& library, std::uint16_t tick, const TileAtlas& atlas, std::uint8_t ramp) {
    const ScreenFrame&             frame  = room.watched.screen;
    const systems::GameContext     copy   = celebratingCopy(frame);
    const systems::TwoPlayerSides  sides  = sidesOf(room);
    const bool                     master = copy.multiplayer.role == SerialRole::MASTER;
    const systems::TwoPlayerSide&  own    = master ? sides.master : sides.slave;
    const std::size_t              seat   = master ? kMasterSeat : kChallengerSeat;
    const IconSheet&               sheet  = sheetOf(roomIcons, seat);
    const bool shoulders = seat < room.roster.size() && iconWearsShoulders(library, room.roster[seat].icon);

    std::vector<std::size_t> hidden = winnerHeadObjects(copy, own, sheet);
    const std::vector<std::size_t> hands = winnerHandObjects(copy, own, shoulders, atlas);
    hidden.insert(hidden.end(), hands.begin(), hands.end());

    Sprites over = ResultNames(sides, copy.multiplayer, rules, atlas, ramp);
    add(over, ResultIcons(sides, copy.multiplayer, rules, sheetOf(roomIcons, kMasterSeat),
                          sheetOf(roomIcons, kChallengerSeat), atlas, ramp));
    add(over, ResultTallies(copy.multiplayer, rules, atlas, ramp));
    add(over, WinnerShoulders(copy, own, shoulders, atlas, ramp));
    add(over, WinnerRaisedHands(copy, own, shoulders, atlas, ramp));
    add(over, WinnerRaisedArms(copy, own, shoulders, atlas, ramp));
    add(over, WinnerIcon(copy, own, sheet, atlas, ramp));

    return {
        TileLayer("watched-screen", kBackgroundLayerZ, WatchedScreen(frame, atlas, ramp),
                  static_cast<int>(kScreenCols), static_cast<int>(kScreenRows)),
        SpriteLayer("watched-objects", kSpriteLayerZ, {WatchedObjects(frame, tick, atlas, ramp, hidden), over}),
    };
}

// Whether the bar's strip shows the round's backdrop - nothing the round has printed there.
bool stripIsBlank(const ScreenFrame& frame) {
    for (int col = kBarStripFirstCol; col < kBarStripFirstCol + kBarStripCols; ++col) {
        const auto at = static_cast<std::size_t>(kBarStripRow) * kScreenCols + static_cast<std::size_t>(col);
        if (frame.cells[at] != kMultiplayerGameplayTilemap[kBarStripRow][static_cast<std::size_t>(col)]) {
            return false;
        }
    }
    return true;
}

// The glasses' two halves, in the ramp's lightest shade: the palette that reads that shade first inks the
// extras sheet's one ink index with it.
Sprites Glasses(const TileAtlas& atlas, std::uint8_t ramp) {
    const retropp::PaletteId lightest =
        paletteFrom(PaletteColor{.palette = palettesFor(atlas, ramp).content, .index = kirpich::kLightestShade});
    Sprites out;
    for (const auto& [cell, key, dx] : {std::tuple{kGlassesLeftCell, std::string_view{"watched-glasses-left"}, 0},
                                        std::tuple{kGlassesRightCell, std::string_view{"watched-glasses-right"},
                                                   kGlyphExtraSide}}) {
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{std::string{key}},
            .x       = kGlassesX + dx,
            .y       = kGlassesY,
            .atlas   = atlas.glyphExtras,
            .tile    = cell,
            .palette = lightest,
        });
    }
    return out;
}

}  // namespace

bool spectateShown(GameState state) noexcept { return state == GameState::SPECTATING; }

Layers SpectateScreen(const RoomState& room, const GameRules& rules, std::span<const IconSheet> roomIcons,
                      const IconLibrary& library, std::uint16_t tick, const TileAtlas& atlas, std::uint8_t ramp) {
    const ScreenFrame& frame = room.watched.screen;
    if (frame.celebration) {
        return Celebration(room, rules, roomIcons, library, tick, atlas, ramp);
    }
    const bool round = frame.roundOnScreen;

    Layers layers{TileLayer("watched-screen", kBackgroundLayerZ, WatchedScreen(frame, atlas, ramp),
                            static_cast<int>(kScreenCols), static_cast<int>(kScreenRows))};
    if (round) {
        layers.push_back(TileLayer(kOpponentFieldLayerKey, kOpponentFieldLayerZ,
                                   OpponentField(room.watched.field, atlas, ramp), kOpponentFieldCols,
                                   static_cast<int>(kVisibleRows), {.scroll = {.x = -kOpponentFieldX}}));
    }

    Sprites over;
    if (round) {
        add(over, OpponentPiece(room.watched.field, tick, atlas, ramp));
        if (room.roster.size() > kMasterSeat && room.roster[kMasterSeat].iconEdited) {
            add(over, ProfileIcon("watched-master", kRoundFaceX, kRoundFaceY, sheetOf(roomIcons, kMasterSeat), atlas,
                                  ramp));
        }
        if (room.roster.size() > kChallengerSeat) {
            add(over, PlayerPicture("watched-challenger", room.roster[kChallengerSeat], SerialRole::SLAVE,
                                    sheetOf(roomIcons, kChallengerSeat), kPortraitX, kPortraitY, atlas, ramp));
        }
        if (stripIsBlank(frame)) {
            add(over, Glasses(atlas, ramp));
        }
    }
    if (frame.countdown != kirpich::kNoCountdown) {
        add(over, FieldCountdown(get_ready::kOwnFieldX, frame.countdown, atlas, ramp));
        add(over, FieldCountdown(get_ready::kOtherFieldX, frame.countdown, atlas, ramp));
    }

    const std::span<const std::size_t> hidden =
        round ? std::span<const std::size_t>(kPreviewObjects) : std::span<const std::size_t>{};
    layers.push_back(
        SpriteLayer("watched-objects", kSpriteLayerZ, {WatchedObjects(frame, tick, atlas, ramp, hidden), over}));
    return layers;
}

}  // namespace kirpich::render
