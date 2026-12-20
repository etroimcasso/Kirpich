#include "render/two_player_names.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>
#include <kirpich/sprite_id.h>

#include "data/misc.h"     // the face objects
#include "data/sprites.h"  // getSprite
#include "render/components/glyphs.h"
#include "render/components/profile_icon.h"
#include "render/raised_arm_pixels.h"   // kRaisedArmSide
#include "render/raised_hand_pixels.h"  // kRaisedHandWidth, kRaisedHandHeight
#include "render/shoulders_pixels.h"    // Shoulders, kShouldersWidth, kShouldersHeight
#include "state/engine_state.h"
#include "systems/two_player_round.h"  // winningTally
#include "systems/two_player_victory.h"  // kBigWinnerSlot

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

// The big winner is the victory screen's first two scene sprites, its two halves, so its parts are the object
// buffer's first entries. Its second part is the upper left quarter of the head.
constexpr std::size_t kWinnerHeadObject  = 1;
constexpr std::size_t kBigWinnerObjects  = 2 * getSprite(SpriteId::JUMPING_LARGE_MARIO_1).parts.size();

constexpr auto kObjectCount = static_cast<std::int32_t>(std::tuple_size_v<decltype(EngineState::oam)>);
static_assert(kWinnerShouldersZ == kObjectCount, "over every object");
static_assert(kWinnerUnderArmsZ == kObjectCount - 1 - static_cast<std::int32_t>(kBigWinnerObjects),
              "under the big winner's lowest object");
// The head's two tiles in every pose of either body: the second and fourth parts, the column beside the middle.
constexpr bool headAt(SpriteId id) {
    const auto& parts = getSprite(id).parts;
    return parts[kWinnerHeadObject].x == 8 && parts[kWinnerHeadObject].y == 0 &&
           parts[kWinnerHeadObject + 2].x == 8 && parts[kWinnerHeadObject + 2].y == 8;
}
static_assert(headAt(SpriteId::JUMPING_LARGE_MARIO_1) && headAt(SpriteId::JUMPING_LARGE_MARIO_2) &&
                  headAt(SpriteId::JUMPING_LARGE_LUIGI_1) && headAt(SpriteId::JUMPING_LARGE_LUIGI_2),
              "the head is the second and fourth part of every pose");

// The raised hand's tile in Mario's arms-up pose: the third part, the outer tile of the second row.
constexpr std::size_t kWinnerHandObject = 2;
static_assert(getSprite(SpriteId::JUMPING_LARGE_MARIO_2).parts[kWinnerHandObject].x == 0 &&
                  getSprite(SpriteId::JUMPING_LARGE_MARIO_2).parts[kWinnerHandObject].y == kSpriteSizePx,
              "the raised hand is the third part of Mario's arms-up pose");

static_assert(getSprite(SpriteId::JUMPING_LARGE_MARIO_2).parts.size() * 2 == kBigWinnerObjects &&
                  getSprite(SpriteId::JUMPING_LARGE_LUIGI_1).parts.size() * 2 == kBigWinnerObjects &&
                  getSprite(SpriteId::JUMPING_LARGE_LUIGI_2).parts.size() * 2 == kBigWinnerObjects,
              "every pose of either body is as many objects");

// Whose body the big winner is, how far down its head tiles its icon stands, and whether its arms are up.
struct WinnerBody {
    Shoulders who;
    int       headDrop = 0;
    bool      armsUp   = false;
};

// The big winner's body, or nothing for any other sprite.
std::optional<WinnerBody> winnerBody(SpriteId id) {
    switch (id) {
        case SpriteId::JUMPING_LARGE_MARIO_1:
            return WinnerBody{.who = Shoulders::MARIO, .headDrop = kMarioHeadDrop, .armsUp = false};
        case SpriteId::JUMPING_LARGE_MARIO_2:
            return WinnerBody{.who = Shoulders::MARIO, .headDrop = kMarioHeadDrop, .armsUp = true};
        case SpriteId::JUMPING_LARGE_LUIGI_1:
            return WinnerBody{.who = Shoulders::LUIGI, .headDrop = kLuigiHeadDrop, .armsUp = false};
        case SpriteId::JUMPING_LARGE_LUIGI_2:
            return WinnerBody{.who = Shoulders::LUIGI, .headDrop = kLuigiHeadDrop, .armsUp = true};
        default:
            return std::nullopt;
    }
}

// Where the big winner's icon stands this frame, and its body, or nothing while no icon is drawn there.
struct WinnerHead {
    int        x = 0;
    int        y = 0;
    WinnerBody body;
};

std::optional<WinnerHead> winnerHead(const systems::GameContext& game, const systems::TwoPlayerSide& own) {
    const std::optional<WinnerBody> body = winnerBody(game.spriteRenderer.slots[systems::kBigWinnerSlot].spriteId);
    const OamEntry&                 head = game.engine.oam[kWinnerHeadObject];
    if (!own.ownIcon || !body || head.y == 0 || !twoPlayerResultShown(game)) {
        return std::nullopt;
    }
    return WinnerHead{.x    = head.x - kSpriteScreenOffsetX,
                      .y    = head.y - kSpriteScreenOffsetY + body->headDrop,
                      .body = *body};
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
                   const GameRules& rules, std::size_t row, const IconSheet& sheet, const TileAtlas& atlas,
                   std::uint8_t ramp) {
    Sprites out;
    if (!side.ownIcon) {
        return out;
    }
    for (std::size_t i = 0; i < systems::resultStamps(wins, rules); ++i) {
        const std::size_t col = systems::kResultStampsCol + systems::kResultStampPitch * i;
        add(out, ProfileIcon(std::string{keyStem} + std::to_string(i), static_cast<int>(col) * kSpriteSizePx,
                             static_cast<int>(row) * kSpriteSizePx, sheet, atlas, ramp));
    }
    return out;
}

// A side's tally as digits, one a box from the second box on, each centered in its box's inside, along the
// row whose first box's inside starts at `row`. Nothing at a tally of zero.
Sprites tallyDigits(std::string_view keyStem, std::uint8_t wins, std::size_t row, const TileAtlas& atlas,
                    std::uint8_t ramp) {
    Sprites out;
    if (wins == 0) {
        return out;
    }
    const std::string digits = std::to_string(wins);
    for (std::size_t i = 0; i < digits.size(); ++i) {
        const std::size_t col = systems::kResultStampsCol + systems::kResultStampPitch * (1 + i);
        Sprites           digit =
            Glyphs(std::string_view{digits}.substr(i, 1), static_cast<int>(col) * kSpriteSizePx + kTallyInset,
                   static_cast<int>(row) * kSpriteSizePx + kTallyInset, kSpriteSizePx, atlas, ramp);
        for (retropp::Sprite& sprite : digit) {
            sprite.key = retropp::ObjectKey{std::string{keyStem} + std::to_string(i)};
        }
        add(out, digit);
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
                    const GameRules& rules, const TileAtlas& atlas, std::uint8_t ramp) {
    const bool                    master = multiplayer.role == SerialRole::MASTER;
    const systems::TwoPlayerSide& ours   = master ? sides.master : sides.slave;
    const systems::TwoPlayerSide& theirs = master ? sides.slave : sides.master;

    Sprites out = plateName(theirs, systems::kResultTopNameRow, atlas, ramp);
    add(out, plateName(ours, systems::kResultBottomNameRow, atlas, ramp));

    const std::uint8_t            won    = systems::winningTally(rules);
    const systems::TwoPlayerSide* winner = multiplayer.ourWins == won     ? &ours
                                           : multiplayer.theirWins == won ? &theirs
                                                                          : nullptr;
    if (winner != nullptr && winner->name) {
        add(out, Glyphs(usernameText(*winner->name), kWinsNameX, kWinsNameY, kSpriteSizePx, atlas, ramp));
    }
    return out;
}

Sprites ResultIcons(const systems::TwoPlayerSides& sides, const MultiplayerState& multiplayer,
                    const GameRules& rules, const IconSheet& masterSheet, const IconSheet& slaveSheet,
                    const TileAtlas& atlas, std::uint8_t ramp) {
    const bool master = multiplayer.role == SerialRole::MASTER;
    Sprites    out    = stampIcons("2p-stamp-top-", master ? sides.slave : sides.master, multiplayer.theirWins, rules,
                                   systems::kResultTopStampsRow, master ? slaveSheet : masterSheet, atlas, ramp);
    add(out, stampIcons("2p-stamp-bottom-", master ? sides.master : sides.slave, multiplayer.ourWins, rules,
                        systems::kResultBottomStampsRow, master ? masterSheet : slaveSheet, atlas, ramp));
    return out;
}

Sprites ResultTallies(const MultiplayerState& multiplayer, const GameRules& rules, const TileAtlas& atlas,
                      std::uint8_t ramp) {
    if (rules.wins <= kDefaultWins) {
        return {};
    }
    Sprites out = tallyDigits("2p-tally-top-", multiplayer.theirWins, systems::kResultTopStampsRow, atlas, ramp);
    add(out, tallyDigits("2p-tally-bottom-", multiplayer.ourWins, systems::kResultBottomStampsRow, atlas, ramp));
    return out;
}

Sprites WinnerIcon(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                   const IconSheet& ownSheet, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::optional<WinnerHead> head = winnerHead(game, own);
    if (!head) {
        return {};
    }
    Sprites out = ProfileIcon("2p-icon-winner-" + std::to_string(head->y), head->x, head->y, ownSheet, atlas, ramp);
    for (retropp::Sprite& sprite : out) {
        sprite.z = kWinnerIconZ;
    }
    return out;
}

std::vector<std::size_t> winnerHeadObjects(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                                           const IconSheet& ownSheet) {
    if (!ownSheet.uploaded || !winnerHead(game, own)) {
        return {};
    }
    // Each half's parts are laid down in order, its first at the half's first entry; the head is its second and
    // fourth part, the upper and lower tile of the column beside the middle.
    const std::size_t half = kBigWinnerObjects / 2;
    return {kWinnerHeadObject, kWinnerHeadObject + 2, half + kWinnerHeadObject, half + kWinnerHeadObject + 2};
}

Sprites WinnerShoulders(const systems::GameContext& game, const systems::TwoPlayerSide& own, bool wearsShoulders,
                        const TileAtlas& atlas, std::uint8_t ramp) {
    const std::optional<WinnerHead> head = winnerHead(game, own);
    if (!head || !wearsShoulders) {
        return {};
    }
    const std::optional<retropp::AtlasId>& sheet = head->body.who == Shoulders::MARIO ? atlas.marioShoulders
                                                   : head->body.armsUp ? atlas.luigiArmsUpShoulders
                                                                       : atlas.luigiShoulders;
    if (!sheet) {
        return {};
    }
    const int y = head->y + kShouldersBelowIcon;
    return {retropp::Sprite{
        .key     = retropp::ObjectKey{"2p-shoulders-winner-" + std::to_string(y)},
        .x       = head->x,
        .y       = y,
        .z       = head->body.armsUp ? kWinnerUnderArmsZ : kWinnerShouldersZ,
        .size    = {kShouldersWidth, kShouldersHeight},
        .atlas   = *sheet,
        .tile    = 0,
        .palette = palettesFor(atlas, ramp).content,
    }};
}

namespace {

// Whether the big Mario's raised hands are drawn from their picture this frame.
bool raisedHandsDrawn(const std::optional<WinnerHead>& head, bool wearsShoulders, const TileAtlas& atlas) {
    return head && wearsShoulders && head->body.who == Shoulders::MARIO && head->body.armsUp &&
           atlas.marioRaisedHand.has_value();
}

}  // namespace

Sprites WinnerRaisedHands(const systems::GameContext& game, const systems::TwoPlayerSide& own, bool wearsShoulders,
                          const TileAtlas& atlas, std::uint8_t ramp) {
    const std::optional<WinnerHead> head = winnerHead(game, own);
    if (!raisedHandsDrawn(head, wearsShoulders, atlas)) {
        return {};
    }
    // The icon's place is the head's column, one tile in from the body's left edge, and headDrop below the top
    // of the body's tiles.
    const int         left = head->x - kSpriteSizePx;
    const int         y    = head->y - head->body.headDrop + kSpriteSizePx;
    const std::size_t half = kBigWinnerObjects / 2;
    const auto        hand = [&](std::string_view side, int x, std::size_t object, bool mirrored) {
        return retropp::Sprite{
            .key     = retropp::ObjectKey{"2p-hand-winner-" + std::string{side} + "-" + std::to_string(y)},
            .x       = x,
            .y       = y,
            .z       = kObjectCount - 1 - static_cast<std::int32_t>(object),
            .size    = {kRaisedHandWidth, kRaisedHandHeight},
            .atlas   = *atlas.marioRaisedHand,
            .tile    = 0,
            .palette = palettesFor(atlas, ramp).content,
            .flipX   = mirrored,
        };
    };
    return {hand("left", left, kWinnerHandObject, false),
            hand("right", left + kRaisedHandWidth, half + kWinnerHandObject, true)};
}

std::vector<std::size_t> winnerHandObjects(const systems::GameContext& game, const systems::TwoPlayerSide& own,
                                           bool wearsShoulders, const TileAtlas& atlas) {
    if (!raisedHandsDrawn(winnerHead(game, own), wearsShoulders, atlas)) {
        return {};
    }
    return {kWinnerHandObject, kBigWinnerObjects / 2 + kWinnerHandObject};
}

Sprites WinnerRaisedArms(const systems::GameContext& game, const systems::TwoPlayerSide& own, bool wearsShoulders,
                         const TileAtlas& atlas, std::uint8_t ramp) {
    const std::optional<WinnerHead> head = winnerHead(game, own);
    if (!head || !wearsShoulders || head->body.who != Shoulders::LUIGI || !head->body.armsUp ||
        !atlas.luigiRaisedArm) {
        return {};
    }
    // The head's lower tile in each half: under the icon's column, and the one beside it.
    const std::size_t lower = kWinnerHeadObject + 2;
    const std::size_t half  = kBigWinnerObjects / 2;
    const int         y     = head->y - head->body.headDrop + kSpriteSizePx;
    const auto        arm   = [&](std::string_view side, int x, std::size_t object, bool mirrored) {
        return retropp::Sprite{
            .key     = retropp::ObjectKey{"2p-arm-winner-" + std::string{side} + "-" + std::to_string(y)},
            .x       = x,
            .y       = y,
            .z       = kObjectCount - 1 - static_cast<std::int32_t>(object),
            .size    = {kRaisedArmSide, kRaisedArmSide},
            .atlas   = *atlas.luigiRaisedArm,
            .tile    = 0,
            .palette = palettesFor(atlas, ramp).content,
            .flipX   = mirrored,
        };
    };
    return {arm("left", head->x, lower, false), arm("right", head->x + kRaisedArmSide, half + lower, true)};
}

}  // namespace kirpich::render
