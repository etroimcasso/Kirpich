#include "systems/two_player_victory.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>
#include <kirpich/sprite_id.h>

#include "data/misc.h"  // kPushStartObjects, kMarioWinsText, kLuigiWinsText
#include "data/music.h"
#include "data/scene_sprites.h"
#include "data/sfx.h"
#include "data/tilemaps.h"  // kMultiplayerVictoryTopTilemap, kMultiplayerVictoryBottomTilemap
#include "retropp/input.h"  // actionId
#include "systems/boot.h"   // clearFirstBackgroundMap
#include "systems/game_state_dispatcher.h"
#include "systems/menu_screens.h"     // loadSceneSprites, clearOamObjects
#include "systems/screen.h"           // loadTileSheet
#include "systems/serial_link.h"      // linkBarrier
#include "systems/sprite_renderer.h"  // renderSprites
#include "systems/stats.h"            // recordTwoPlayerOutcome, recordMatchEnd
#include "systems/two_player_round.h"  // copyObjects, kGaugeTile, kMatchWonTally

namespace kirpich::systems {

namespace {

// The frames between beats of a victory or defeat screen's animation, and between two frames of a
// cry (tetris.asm:2097, :2154).
constexpr std::uint8_t kBeatFrames = 25;
constexpr std::uint8_t kCryFrames  = 15;

// What the round-end barrier leaves for the screen to come: timer1's wait before the screen is drawn,
// and the beats a won match's screen runs before it leaves (tetris.asm:2000-2003).
constexpr std::uint8_t kScreenDelayFrames      = 40;
constexpr std::uint8_t kVictoryCountdownBeats  = 29;

// The tally a match is promoted from: four wins win the match, and the screen shows five.
constexpr std::uint8_t kPromotedTally = kMatchWonTally - 1;

// Where the victory screen's two banner strips go in the first map ($9800 and $9980), and where each
// side's name sits in them ($9841, $9A01) - the master writes the names the other way round, so its
// own, MARIO, is at the bottom.
constexpr std::size_t kTopStripRow    = 0;
constexpr std::size_t kBottomStripRow = 12;
constexpr std::size_t kTopNameRow     = 2;
constexpr std::size_t kBottomNameRow  = 16;
constexpr std::size_t kNameCol        = 1;
constexpr std::size_t kNameLength     = 5;

// Where a side's stamps start: this side's along the bottom banner ($99E7), the other side's along
// the top one ($9827). A stamp is two by two tiles, and the next one is three columns along.
constexpr std::size_t kOurStampsRow   = 15;
constexpr std::size_t kTheirStampsRow = 1;
constexpr std::size_t kStampsCol      = 7;
constexpr std::size_t kStampPitch     = 3;

// The four tiles of a face stamp start here: the face on Luigi's tiles and the face on Mario's. Each
// side stamps the other side's face for the rounds it took (tetris.asm:2430-2435, :2471-2476).
constexpr std::uint8_t kLuigiFaceStampTile = 0x8F;
constexpr std::uint8_t kMarioFaceStampTile = 0x93;

// A won match's text, NAME WINS!, over the middle of the screen ($98A5), underlined by the same bar
// tile the height gauge is drawn with.
constexpr std::size_t  kWinsTextRow  = 5;
constexpr std::size_t  kWinsTextCol  = 5;
constexpr std::uint8_t kUnderlineTile = kGaugeTile;

// The scene sprites the two screens load: the winner's three (the big winner's two halves and the
// small loser), and the loser's two (the big loser and the small winner).
constexpr std::size_t kVictorySprites = 3;
constexpr std::size_t kDefeatSprites  = 2;
constexpr std::size_t kBigWinnerSlot     = 0;
constexpr std::size_t kBigWinnerLowSlot  = 1;
constexpr std::size_t kSmallLoserSlot    = 2;
constexpr std::size_t kBigLoserSlot      = 0;
constexpr std::size_t kSmallWinnerSlot   = 1;

// PUSH START: nine objects from entry 24 (tetris.asm:2332-2355).
constexpr std::size_t kPushStartFirstObject = 24;

// The victory screen's bounce: the big winner's y toggles between $50 and $60, and PUSH START shows on
// the $60 half. The defeat screen's small winner toggles between $60 and $68.
constexpr std::uint8_t kVictoryBounce   = 0x30;
constexpr std::uint8_t kVictoryShowAtY  = 0x60;
constexpr std::uint8_t kDefeatBounce    = 0x08;
constexpr std::uint8_t kDefeatShowAtY   = 0x68;

// The loser's sink at a won match (tetris.asm:2117-2148, :2268-2306). The beat at which the crash
// smoke goes or comes, the last beat the cry runs on before the sink, the y at which the loser is
// below the ground, where the smoke stands, and how fast each sinks.
constexpr std::uint8_t kSmallLoserHideBeat = 6;
constexpr std::uint8_t kBigLoserHideBeat   = 5;
constexpr std::uint8_t kBigLoserSmokeBeat  = 6;
constexpr std::uint8_t kCryUntilBeat       = 8;
constexpr std::uint8_t kSunkY              = 0x72;
constexpr std::uint8_t kSmallSmokeY        = 0x69;  // the small loser starts at $68 and sinks by 2, so it never lands on $69
constexpr std::uint8_t kBigSmokeY          = 0x61;
constexpr std::uint8_t kSmallSinkStep      = 2;
constexpr std::uint8_t kBigSinkStep        = 4;

// A character's two animation frames are a pair of sprite ids that differ in bit 0 alone.
constexpr std::uint8_t kFrameBit = 0x01;

constexpr bool pairsInBitZero(SpriteId first, SpriteId second) {
    return (static_cast<std::uint8_t>(first) ^ static_cast<std::uint8_t>(second)) == kFrameBit &&
           (static_cast<std::uint8_t>(first) & kFrameBit) == 0;
}
static_assert(pairsInBitZero(SpriteId::JUMPING_LARGE_MARIO_1, SpriteId::JUMPING_LARGE_MARIO_2));
static_assert(pairsInBitZero(SpriteId::JUMPING_LARGE_LUIGI_1, SpriteId::JUMPING_LARGE_LUIGI_2));
static_assert(pairsInBitZero(SpriteId::CRYING_LARGE_MARIO_1, SpriteId::CRYING_LARGE_MARIO_2));
static_assert(pairsInBitZero(SpriteId::CRYING_LARGE_LUIGI_1, SpriteId::CRYING_LARGE_LUIGI_2));
static_assert(pairsInBitZero(SpriteId::JUMPING_SMALL_MARIO_1, SpriteId::JUMPING_SMALL_MARIO_2));
static_assert(pairsInBitZero(SpriteId::JUMPING_SMALL_LUIGI_1, SpriteId::JUMPING_SMALL_LUIGI_2));
static_assert(pairsInBitZero(SpriteId::CRYING_SMALL_MARIO_1, SpriteId::CRYING_SMALL_MARIO_2));
static_assert(pairsInBitZero(SpriteId::CRYING_SMALL_LUIGI_1, SpriteId::CRYING_SMALL_LUIGI_2));

bool isMaster(const GameContext& game) { return game.multiplayer.role == SerialRole::MASTER; }

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

SpriteId otherFrame(SpriteId id) {
    return static_cast<SpriteId>(static_cast<std::uint8_t>(id) ^ kFrameBit);
}

// LoadTilemap.columnLoop: a banner strip's rows into the first map from `firstRow` on.
void stampRows(BackgroundMap& map, std::size_t firstRow, const auto& strip) {
    for (std::size_t row = 0; row < strip.size(); ++row) {
        for (std::size_t col = 0; col < strip[row].size(); ++col) {
            map[firstRow + row][col] = strip[row][col];
        }
    }
}

// PrintUnderlinedText (tetris.asm:2599-2617): the text, and the underline tile under each of its
// characters.
void printUnderlinedText(BackgroundMap& map, std::size_t row, std::size_t col,
                         std::span<const std::uint8_t> text) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        map[row][col + i]     = text[i];
        map[row + 1][col + i] = kUnderlineTile;
    }
}

// DrawVictoryStamps (tetris.asm:2505-2526): `count` stamps from the cell at `row`, `col`, each one the
// four tiles from `baseTile` - two on its row and two on the row below - and the next stamp three
// columns along. The original parks the base tile in the completed-row count's byte ($FFA0) as
// scratch; it is a parameter here.
void drawVictoryStamps(BackgroundMap& map, std::size_t row, std::size_t col, std::uint8_t baseTile,
                       std::uint8_t count) {
    for (std::uint8_t stamp = 0; stamp < count; ++stamp) {
        const std::size_t at = col + kStampPitch * stamp;
        map[row][at]         = baseTile;
        map[row][at + 1]     = static_cast<std::uint8_t>(baseTile + 1);
        map[row + 1][at]     = static_cast<std::uint8_t>(baseTile + 2);
        map[row + 1][at + 1] = static_cast<std::uint8_t>(baseTile + 3);
    }
}

// Call_1085 (tetris.asm:2530-2570): a tally of four becomes five - this side's first, then the other
// side's. The routine's other branches read the advantage and deuce bytes, which nothing ever sets
// (see the contract's dead-path note), so they are not ported; the zeroing of those bytes on this
// path is kept.
void promoteFourWins(MultiplayerState& multiplayer) {
    if (multiplayer.ourWins == kPromotedTally) {
        multiplayer.ourWins = kMatchWonTally;
    } else if (multiplayer.theirWins == kPromotedTally) {
        multiplayer.theirWins = kMatchWonTally;
    } else {
        return;
    }
    multiplayer.advantageOurs   = 0;
    multiplayer.advantageTheirs = 0;
    multiplayer.deuce           = 0;
}

// One side's stamps: at five, NAME WINS! underlined and four stamps; otherwise one stamp a win.
void drawSideWins(BackgroundMap& map, std::uint8_t wins, std::span<const std::uint8_t> winsText,
                  std::size_t stampsRow, std::uint8_t faceTile) {
    if (wins == 0) {
        return;
    }
    std::uint8_t stamps = wins;
    if (wins == kMatchWonTally) {
        printUnderlinedText(map, kWinsTextRow, kWinsTextCol, winsText);
        stamps = kPromotedTally;
    }
    drawVictoryStamps(map, stampsRow, kStampsCol, faceTile, stamps);
}

// DrawVictoryScreen (tetris.asm:2369-2502): the link-cable art, the first map cleared and the two
// banners drawn into it, the names swapped on the master, a tally of four promoted to five, each side's
// stamps and - at five - its WINS text, and the objects cleared. The advantage and deuce branches read
// bytes nothing sets and are not ported (the contract's dead-path note).
void drawVictoryScreen(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;
    BackgroundMap&    map         = game.display.map;
    const bool        master      = isMaster(game);

    loadTileSheet(game.display, TileSheet::MULTIPLAYER_BURAN);
    clearFirstBackgroundMap(game.display);
    stampRows(map, kTopStripRow, kMultiplayerVictoryTopTilemap);
    stampRows(map, kBottomStripRow, kMultiplayerVictoryBottomTilemap);

    if (master) {
        for (std::size_t i = 0; i < kNameLength; ++i) {
            map[kTopNameRow][kNameCol + i]    = kLuigiWinsText[i];
            map[kBottomNameRow][kNameCol + i] = kMarioWinsText[i];
        }
    }

    if (!multiplayer.winDoesNotCount) {
        promoteFourWins(multiplayer);
    }

    drawSideWins(map, multiplayer.ourWins, master ? kMarioWinsText : kLuigiWinsText, kOurStampsRow,
                 master ? kLuigiFaceStampTile : kMarioFaceStampTile);
    drawSideWins(map, multiplayer.theirWins, master ? kLuigiWinsText : kMarioWinsText,
                 kTheirStampsRow, master ? kMarioFaceStampTile : kLuigiFaceStampTile);

    clearOamObjects(game);
}

bool matchWon(const MultiplayerState& multiplayer) {
    return multiplayer.ourWins == kMatchWonTally || multiplayer.theirWins == kMatchWonTally;
}

// ShowPushStart / HidePushStart (tetris.asm:2320-2367). Only the master's Start leaves the screen, so
// only the master shows the words, and never once the match has been won.
void showPushStart(GameContext& game) {
    if (matchWon(game.multiplayer) || !isMaster(game)) {
        return;
    }
    copyObjects(game, kPushStartFirstObject, kPushStartObjects);
}

void hidePushStart(GameContext& game) {
    for (std::size_t i = 0; i < kPushStartObjects.size(); ++i) {
        game.engine.oam[kPushStartFirstObject + i].y = 0;
    }
}

// .animateLoserCry: the next frame of a cry every kCryFrames frames.
void cry(GameContext& game, SpriteSlot& crier) {
    if (game.flow.timer2 != 0) {
        return;
    }
    game.flow.timer2 = kCryFrames;
    crier.spriteId   = otherFrame(crier.spriteId);
}

// AnimateVictoryScreen (tetris.asm:2091-2160).
void animateVictoryScreen(GameContext& game) {
    GameFlowState& flow  = game.flow;
    auto&          slots = game.spriteRenderer.slots;

    if (flow.timer1 == 0) {
        --flow.coarseCountdown;
        flow.timer1 = kBeatFrames;
        hidePushStart(game);
        SpriteSlot& winner = slots[kBigWinnerSlot];
        winner.y           = static_cast<std::uint8_t>(winner.y ^ kVictoryBounce);
        if (winner.y == kVictoryShowAtY) {
            showPushStart(game);
        }
        winner.spriteId = otherFrame(winner.spriteId);
        // Both halves of the big winner move together.
        slots[kBigWinnerLowSlot].spriteId = winner.spriteId;
        slots[kBigWinnerLowSlot].y        = winner.y;
    }

    SpriteSlot& loser = slots[kSmallLoserSlot];
    if (game.multiplayer.ourWins == kMatchWonTally) {
        const std::uint8_t beat = flow.coarseCountdown;
        if (beat == kSmallLoserHideBeat) {
            loser.hidden = true;
            return;
        }
        if (beat < kCryUntilBeat) {
            if (loser.y >= kSunkY) {
                loser.y               = kSmallSmokeY;
                loser.spriteId        = SpriteId::VICTORY_CRASH_SMOKE_SMALL;
                game.audioCues.square = SquareSfxId::LINE_CLEAR;  // the loser sinking into the ground
                return;
            }
            if (loser.y == kSmallSmokeY) {
                return;
            }
            loser.y = static_cast<std::uint8_t>(loser.y + kSmallSinkStep);
            return;
        }
    }
    cry(game, loser);
}

// AnimateDefeatScreen (tetris.asm:2248-2318).
void animateDefeatScreen(GameContext& game) {
    GameFlowState& flow  = game.flow;
    auto&          slots = game.spriteRenderer.slots;

    if (flow.timer1 == 0) {
        --flow.coarseCountdown;
        flow.timer1 = kBeatFrames;
        hidePushStart(game);
        SpriteSlot& winner = slots[kSmallWinnerSlot];
        winner.y           = static_cast<std::uint8_t>(winner.y ^ kDefeatBounce);
        if (winner.y == kDefeatShowAtY) {
            showPushStart(game);
        }
        winner.spriteId = otherFrame(winner.spriteId);
    }

    SpriteSlot& loser = slots[kBigLoserSlot];
    if (game.multiplayer.theirWins == kMatchWonTally) {
        const std::uint8_t beat = flow.coarseCountdown;
        if (beat == kBigLoserHideBeat) {
            loser.hidden = true;
            return;
        }
        if (beat == kBigLoserSmokeBeat) {
            loser.hidden          = false;
            loser.y               = kBigSmokeY;
            loser.spriteId        = SpriteId::VICTORY_CRASH_SMOKE_LARGE;
            game.audioCues.square = SquareSfxId::LINE_CLEAR;  // the loser sinking into the ground
            return;
        }
        if (beat < kCryUntilBeat) {
            if (loser.y >= kSunkY) {
                loser.hidden = true;
                return;
            }
            if (loser.y == kBigSmokeY) {
                return;
            }
            loser.y = static_cast<std::uint8_t>(loser.y + kBigSinkStep);
            return;
        }
    }
    cry(game, loser);
}

// GameState_1D / GameState_1E: one body for the two, by whether this side won.
void initResultScreen(GameContext& game, bool won) {
    MultiplayerState& multiplayer = game.multiplayer;
    if (game.flow.timer1 != 0) {
        return;
    }
    if (!multiplayer.winDoesNotCount) {
        ++(won ? multiplayer.ourWins : multiplayer.theirWins);
    }
    drawVictoryScreen(game);

    const bool master = isMaster(game);
    loadSceneSprites(game.spriteRenderer,
                     won ? (master ? marioVictorySprites() : luigiVictorySprites())
                         : (master ? marioDefeatSprites() : luigiDefeatSprites()));
    game.flow.timer1 = kBeatFrames;
    // A round that does not count has no loser to cry: the small loser on the victory screen, the small
    // winner on the defeat screen.
    if (multiplayer.winDoesNotCount) {
        game.spriteRenderer.slots[won ? kSmallLoserSlot : kSmallWinnerSlot].hidden = true;
    }
    renderSprites(game, won ? kVictorySprites : kDefeatSprites);

    game.flow.gameState = won ? GameState::TWO_PLAYER_VICTORY : GameState::TWO_PLAYER_DEFEAT;
    const std::uint8_t tally = won ? multiplayer.ourWins : multiplayer.theirWins;
    game.audioCues.music = tally == kMatchWonTally ? MusicId::MULTIPLAYER_VICTORY : MusicId::ROUND_OVER;
}

// GameState_20 / GameState_21: one body for the two. The original tests the transfer flag at the top
// with a load that sets no condition flags, so that branch never fires (the contract's note); it is not
// ported.
void resultScreen(GameContext& game, bool won) {
    MultiplayerState& multiplayer = game.multiplayer;

    bool leave = false;
    if (isMaster(game)) {
        const std::uint8_t tally = won ? multiplayer.ourWins : multiplayer.theirWins;
        leave = tally == kMatchWonTally ? game.flow.coarseCountdown == 0 : pressed(game, Action::Start);
        if (leave) {
            multiplayer.tx          = kSerialStartGame;
            multiplayer.sendPending = kSerialStartGame;
        }
    } else {
        // The slave reads its receive byte every frame, whether or not a transfer has completed.
        leave = multiplayer.rx == kSerialStartGame;
    }

    if (leave) {
        game.flow.gameState = GameState::INIT_2P_GAME_3;
        // The original stores the state byte it still holds into the transfer flag, a non-zero value
        // where a clear was meant (the contract's quirk).
        multiplayer.transferCompleted = static_cast<std::uint8_t>(GameState::INIT_2P_GAME_3);
        return;
    }

    if (won) {
        animateVictoryScreen(game);
    } else {
        animateDefeatScreen(game);
    }
    renderSprites(game, won ? kVictorySprites : kDefeatSprites);
}

}  // namespace

void twoPlayerRoundEnd(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;
    if (game.flow.timer1 != 0) {
        return;
    }
    multiplayer.protocolState = SerialState::ACKNOWLEDGE;

    // Both sides ended the round the same way in the same exchange: this side topped out and read the
    // other's top-out, or finished its lines and read the other's (tetris.asm:1970-1986).
    const bool bothToppedOut =
        multiplayer.roundOutcome == RoundOutcome::WE_LOST &&
        multiplayer.rx == static_cast<std::uint8_t>(RoundOutcome::WE_WON);
    const bool bothFinished =
        multiplayer.roundOutcome == RoundOutcome::WE_WON &&
        multiplayer.rx == static_cast<std::uint8_t>(RoundOutcome::WE_LOST);
    if (bothToppedOut || bothFinished) {
        multiplayer.winDoesNotCount = true;
    }

    if (!linkBarrier(game, kBarrierRoundEndSlave, kBarrierRoundEndMaster)) {
        return;
    }
    game.flow.wipeCounter = 0;
    recordTwoPlayerOutcome(game);
    game.flow.gameState = multiplayer.roundOutcome == RoundOutcome::WE_WON ? GameState::INIT_2P_VICTORY
                                                                          : GameState::INIT_2P_DEFEAT;
    game.flow.timer1          = kScreenDelayFrames;
    game.flow.coarseCountdown = kVictoryCountdownBeats;
}

void initTwoPlayerVictory(GameContext& game) { initResultScreen(game, /*won=*/true); }

void initTwoPlayerDefeat(GameContext& game) { initResultScreen(game, /*won=*/false); }

void twoPlayerVictoryScreen(GameContext& game) { resultScreen(game, /*won=*/true); }

void twoPlayerDefeatScreen(GameContext& game) { resultScreen(game, /*won=*/false); }

void twoPlayerRematch(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;
    if (game.flow.timer1 != 0) {
        return;
    }
    clearOamObjects(game);
    multiplayer.winDoesNotCount = false;
    if (!linkBarrier(game, kBarrierRematchSlave, kBarrierRematchMaster)) {
        return;
    }
    game.audioCues.resetRequested = true;  // InitAudio (:2647)
    if (matchWon(multiplayer)) {
        recordMatchEnd(game);
    } else {
        multiplayer.subsequentRound = true;
    }
    game.flow.gameState = GameState::INIT_2P_DIFFICULTY;
}

void installTwoPlayerVictoryHandlers(GameStateDispatcher& dispatcher) {
    dispatcher.setHandler(GameState::TWO_PLAYER_END_JINGLE, twoPlayerRoundEnd);
    dispatcher.setHandler(GameState::INIT_2P_VICTORY, initTwoPlayerVictory);
    dispatcher.setHandler(GameState::INIT_2P_DEFEAT, initTwoPlayerDefeat);
    dispatcher.setHandler(GameState::TWO_PLAYER_VICTORY, twoPlayerVictoryScreen);
    dispatcher.setHandler(GameState::TWO_PLAYER_DEFEAT, twoPlayerDefeatScreen);
    dispatcher.setHandler(GameState::INIT_2P_GAME_3, twoPlayerRematch);
}

}  // namespace kirpich::systems
