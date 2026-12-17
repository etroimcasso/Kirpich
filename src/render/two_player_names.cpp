#include "render/two_player_names.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>
#include <kirpich/sprite_id.h>

#include "data/misc.h"  // the face objects
#include "render/components/glyphs.h"
#include "render/components/profile_icon.h"
#include "state/engine_state.h"
#include "systems/two_player_round.h"  // kMatchWonTally

namespace kirpich::render {

namespace {

// A face's place is its first object's, less the offsets the display subtracts.
constexpr bool standsAt(const OamObject& object, int x, int y) {
    return object.x - kSpriteScreenOffsetX == x && object.y - kSpriteScreenOffsetY == y;
}
static_assert(standsAt(kMarioLuigiFaceObjects[0], kHeightMasterFaceX, kHeightMasterFaceY));
static_assert(standsAt(kMarioLuigiFaceObjects[4], kHeightSlaveFaceX, kHeightSlaveFaceY));
static_assert(standsAt(kMarioFaceObjects[0], kRoundFaceX, kRoundFaceY));
static_assert(standsAt(kLuigiFaceObjects[0], kRoundFaceX, kRoundFaceY));

// The big winner is the victory screen's first scene sprite, so its parts are the object buffer's first
// entries. Its second part is the upper left quarter of the head.
constexpr std::size_t kBigWinnerSlot     = 0;
constexpr std::size_t kWinnerHeadObject  = 1;

static_assert(kWinnerIconZ == static_cast<std::int32_t>(std::tuple_size_v<decltype(EngineState::oam)>));

// How far down its head tiles a big winner's icon stands, or nothing for any other sprite.
std::optional<int> winnerHeadDrop(SpriteId id) {
    switch (id) {
        case SpriteId::JUMPING_LARGE_MARIO_1:
        case SpriteId::JUMPING_LARGE_MARIO_2:
            return kMarioHeadDrop;
        case SpriteId::JUMPING_LARGE_LUIGI_1:
        case SpriteId::JUMPING_LARGE_LUIGI_2:
            return kLuigiHeadDrop;
        default:
            return std::nullopt;
    }
}

// The master's name and the slave's, as the title has them.
std::string_view masterName(const systems::TwoPlayerSides& sides) {
    return systems::sideName(sides.master, SerialRole::MASTER);
}
std::string_view slaveName(const systems::TwoPlayerSides& sides) {
    return systems::sideName(sides.slave, SerialRole::SLAVE);
}

int stackedNameX(const systems::TwoPlayerSides& sides) {
    return static_cast<int>(systems::stackedTitleColumns(sides).nameCol) * kSpriteSizePx;
}

retropp::Region plate(std::string_view key, std::string_view name, int x, int y, retropp::Rgba8 color) {
    return retropp::Region{
        .key   = retropp::ObjectKey{std::string{key}},
        .shape = retropp::ShapePoints::rectangle(
            retropp::Point{static_cast<float>(x), static_cast<float>(y)},
            static_cast<float>(name.size()) * kSpriteSizePx, static_cast<float>(kSpriteSizePx)),
        .effects =
            {
                retropp::ScreenSpaceEffect{.kind = retropp::ScreenSpaceEffectKind::ColorFill,
                                           .fill = color},
            },
    };
}

void add(Sprites& out, const Sprites& more) { out.insert(out.end(), more.begin(), more.end()); }

// A username on the plate whose name row is `row`.
Sprites plateName(const systems::TwoPlayerSide& side, std::size_t row, const TileAtlas& atlas,
                  std::uint8_t ramp) {
    if (!side.name) {
        return {};
    }
    const std::string_view name = usernameText(*side.name);
    const int              y    = static_cast<int>(row) * kSpriteSizePx;
    if (name.size() <= systems::kResultNameLength) {
        return Glyphs(name, kResultNameX, y, kSpriteSizePx, atlas, ramp);
    }
    Sprites out = Glyphs(name.substr(0, systems::kResultNameLength), kResultNameX, y - kSpriteSizePx,
                         kSpriteSizePx, atlas, ramp);
    add(out, Glyphs(name.substr(systems::kResultNameLength), kResultNameX, y, kSpriteSizePx, atlas, ramp));
    return out;
}

// A side's icon in each box it has won, along the row whose first box's inside starts at `row`.
Sprites stampIcons(std::string_view keyStem, const systems::TwoPlayerSide& side, std::uint8_t wins,
                   std::size_t row, const IconSheet& sheet, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    if (!side.ownIcon) {
        return out;
    }
    for (std::size_t i = 0; i < systems::resultStamps(wins); ++i) {
        const std::size_t col = systems::kResultStampsCol + systems::kResultStampPitch * i;
        add(out, ProfileIcon(std::string{keyStem} + std::to_string(i), static_cast<int>(col) * kSpriteSizePx,
                             static_cast<int>(row) * kSpriteSizePx, sheet, atlas, ramp));
    }
    return out;
}

}  // namespace

bool twoPlayerHeightScreenShown(const systems::GameContext& game) noexcept {
    return game.flow.gameState == GameState::SELECT_2P_HEIGHT ||
           game.flow.gameState == GameState::INIT_2P_GAME;
}

bool twoPlayerHeightFacesShown(const systems::GameContext& game) noexcept {
    return game.flow.gameState == GameState::SELECT_2P_HEIGHT;
}

bool twoPlayerResultShown(const systems::GameContext& game) noexcept {
    return game.multiplayer.isMultiplayer && game.display.sheet == TileSheet::MULTIPLAYER_BURAN;
}

Sprites HeightScreenIcons(const systems::TwoPlayerSides& sides, const IconSheet& masterSheet,
                          const IconSheet& slaveSheet, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    if (sides.master.ownIcon) {
        add(out, ProfileIcon("2p-icon-master", kHeightMasterFaceX, kHeightMasterFaceY, masterSheet, atlas,
                             ramp));
    }
    if (sides.slave.ownIcon) {
        add(out, ProfileIcon("2p-icon-slave", kHeightSlaveFaceX, kHeightSlaveFaceY, slaveSheet, atlas, ramp));
    }
    return out;
}

Sprites RoundIcon(const systems::TwoPlayerSide& own, const IconSheet& ownSheet, const TileAtlas& atlas,
                  std::uint8_t ramp) {
    return own.ownIcon ? ProfileIcon("2p-icon-round", kRoundFaceX, kRoundFaceY, ownSheet, atlas, ramp)
                       : Sprites{};
}

Sprites StackedTitleNames(const systems::TwoPlayerSides& sides, const TileAtlas& atlas, std::uint8_t ramp) {
    if (systems::heightTitleFits(sides)) {
        return {};
    }
    const int x   = stackedNameX(sides);
    Sprites   out = Glyphs(masterName(sides), x, kHeightTitleY - kStackedLift, kSpriteSizePx, atlas, ramp);
    add(out, Glyphs(slaveName(sides), x, kHeightTitleY + kStackedLift, kSpriteSizePx, atlas, ramp));
    return out;
}

Regions StackedTitlePlates(const systems::TwoPlayerSides& sides, const TileAtlas& atlas, std::uint8_t ramp) {
    if (systems::heightTitleFits(sides)) {
        return {};
    }
    const int            x     = stackedNameX(sides);
    const retropp::Rgba8 white = shadesOf(atlas, ramp)[kLightestShade];
    return {
        plate("2p-plate-master", masterName(sides), x, kHeightTitleY - kStackedLift, white),
        plate("2p-plate-slave", slaveName(sides), x, kHeightTitleY + kStackedLift, white),
    };
}

Sprites ResultNames(const systems::TwoPlayerSides& sides, const MultiplayerState& multiplayer,
                    const TileAtlas& atlas, std::uint8_t ramp) {
    const bool                    master = multiplayer.role == SerialRole::MASTER;
    const systems::TwoPlayerSide& ours   = master ? sides.master : sides.slave;
    const systems::TwoPlayerSide& theirs = master ? sides.slave : sides.master;

    Sprites out = plateName(theirs, systems::kResultTopNameRow, atlas, ramp);
    add(out, plateName(ours, systems::kResultBottomNameRow, atlas, ramp));

    const systems::TwoPlayerSide* winner = multiplayer.ourWins == systems::kMatchWonTally     ? &ours
                                           : multiplayer.theirWins == systems::kMatchWonTally ? &theirs
                                                                                              : nullptr;
    if (winner != nullptr && winner->name) {
        add(out, Glyphs(usernameText(*winner->name), kWinsNameX, kWinsNameY, kSpriteSizePx, atlas, ramp));
    }
    return out;
}

Sprites ResultIcons(const systems::TwoPlayerSides& sides, const MultiplayerState& multiplayer,
                    const IconSheet& masterSheet, const IconSheet& slaveSheet, const TileAtlas& atlas,
                    std::uint8_t ramp) {
    const bool master = multiplayer.role == SerialRole::MASTER;
    Sprites    out    = stampIcons("2p-stamp-top-", master ? sides.slave : sides.master, multiplayer.theirWins,
                                   systems::kResultTopStampsRow, master ? slaveSheet : masterSheet, atlas, ramp);
    add(out, stampIcons("2p-stamp-bottom-", master ? sides.master : sides.slave, multiplayer.ourWins,
                        systems::kResultBottomStampsRow, master ? masterSheet : slaveSheet, atlas, ramp));
    return out;
}

Sprites WinnerIcon(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                   const IconSheet& ownSheet, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::optional<int> drop = winnerHeadDrop(game.spriteRenderer.slots[kBigWinnerSlot].spriteId);
    const OamEntry&          head = game.engine.oam[kWinnerHeadObject];
    if (!own.ownIcon || !drop || head.y == 0 || !twoPlayerResultShown(game)) {
        return {};
    }
    const int y   = head.y - kSpriteScreenOffsetY + *drop;
    Sprites   out = ProfileIcon("2p-icon-winner-" + std::to_string(y), head.x - kSpriteScreenOffsetX, y, ownSheet,
                                atlas, ramp);
    for (retropp::Sprite& sprite : out) {
        sprite.z = kWinnerIconZ;
    }
    return out;
}

}  // namespace kirpich::render
