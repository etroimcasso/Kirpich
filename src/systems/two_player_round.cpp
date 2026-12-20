#include "systems/two_player_round.h"

#include <cstddef>
#include <cstdint>
#include <optional>

#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>

#include "data/music.h"  // MusicId
#include "data/sfx.h"    // WaveSfxId
#include "state/playing_field_state.h"
#include "systems/game_state_dispatcher.h"
#include "systems/gameplay.h"      // handleStartSelect, applyTwoPlayerPause
#include "systems/line_clear.h"    // checkForCompletedRows, moveBlocksDownAfterLineClear
#include "systems/menu_screens.h"  // switchMusic
#include "systems/piece.h"         // rotateAndShiftPiece, dropPiece, lockPieceIntoBackground
#include "render/screens/room/room_screens.h"  // closeRoomMenuOverRound
#include "systems/picture.h"          // settingsOverTwoPlayerRound, roomMenuOverTwoPlayerRound
#include "systems/settings_screen.h"  // closeSettings

namespace kirpich::systems {

namespace {

// The object the frame writes the heart into (tetris.asm:1673-1680), and where. At y = 0 an object is
// above the top of the screen, so nothing ever shows it.
constexpr std::size_t  kHeartObject = 39;
constexpr std::uint8_t kHeartX      = 0x50;

// The round-end jingle's own timer, which the victory and defeat screens' cry animation starts from.
constexpr std::uint8_t kRoundEndTimer2 = 5;

// The two end-of-round bytes on the wire. They are RoundOutcome's two values read as bytes, with the
// meaning inverted: a side that finished its lines sends $77 (which it stores as WE_WON), and a side
// that topped out sends $AA (stored as WE_LOST). See RoundOutcome.
constexpr auto kLinesDoneByte = static_cast<std::uint8_t>(RoundOutcome::WE_LOST);  // $77
constexpr auto kToppedOutByte = static_cast<std::uint8_t>(RoundOutcome::WE_WON);   // $AA

// The largest attack the status byte is read as; five rows or more is ignored (tetris.asm:1885-1886).
constexpr std::uint8_t kAttackRowsLimit = 5;

// The rows of a received attack, in a staged byte whose bit 7 says "apply at this spawn".
constexpr std::uint8_t kStagedApplyBit  = 0x80;
constexpr std::uint8_t kStagedRowsMask  = 0x07;
constexpr std::uint8_t kAttackRowsMask  = 0x7F;

// The field wipe step an applied attack restarts the wipe at, which redraws the raised field.
constexpr std::uint8_t kAttackWipeStart = 2;

// The send request the in-round exchange writes. Any non-zero value asks.
constexpr std::uint8_t kSendRequest = 1;

std::uint64_t nowFrom(const NowNanos& now) { return now ? now() : 0; }

bool isMaster(const GameContext& game) { return game.multiplayer.role == SerialRole::MASTER; }

// .updateGauge and .label_C25 (tetris.asm:1809-1824): the first `height` gauge objects raised from the
// bottom, the rest parked.
void setGauge(GameContext& game, std::uint8_t height) {
    for (std::size_t i = 0; i < kGaugeObjects; ++i) {
        OamEntry& entry = game.engine.oam[kGaugeFirstObject + i];
        entry.y         = i < height ? static_cast<std::uint8_t>(kGaugeTopY - kGaugeStep * i)
                                     : kGaugeParkedY;
    }
}

// .label_C3A (tetris.asm:1834-1848): the received byte marked consumed, the status byte staged to go,
// and the master asks for a send.
void consumeAndStage(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;
    multiplayer.rx                = kSerialConsumed;
    multiplayer.tx                = multiplayer.outgoingStatus;
    if (isMaster(game)) {
        multiplayer.sendPending = kSendRequest;
    }
}

// .label_C2E (tetris.asm:1826-1833): a pending attack of this side's own becomes the status byte, then
// the consume-and-stage tail.
void composeAndSend(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;
    if (multiplayer.garbageRowsToSend != 0) {
        multiplayer.outgoingStatus =
            static_cast<std::uint8_t>(kAttackFlag | multiplayer.garbageRowsToSend);
        recordGarbageSent(game, multiplayer.garbageRowsToSend);
        multiplayer.garbageRowsToSend = 0;
    }
    consumeAndStage(game);
}

// GameState_1A.label_B83 (tetris.asm:1712-1721): the end of the round on this side clears the garbage
// pipeline, and the master asks for a send - with the role byte, which is what the original's
// accumulator holds there.
void endOfRoundTail(GameContext& game) {
    MultiplayerState& multiplayer  = game.multiplayer;
    multiplayer.garbageRowsToSend   = 0;
    multiplayer.garbageRowsReceived = 0;
    multiplayer.garbageRowsPending  = 0;
    multiplayer.garbageWipeActive   = false;
    if (isMaster(game)) {
        multiplayer.sendPending = static_cast<std::uint8_t>(SerialRole::MASTER);
    }
}

// Copy one board row's ten field cells over another's.
void copyFieldRow(PlayingFieldState& field, std::size_t from, std::size_t to) {
    for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
        field.board[to][kPlayingFieldOriginCol + col] = field.board[from][kPlayingFieldOriginCol + col];
    }
}

}  // namespace

void copyObjects(GameContext& game, std::size_t first, std::span<const OamObject> objects) {
    for (std::size_t i = 0; i < objects.size(); ++i) {
        OamEntry& entry = game.engine.oam[first + i];
        entry           = OamEntry{};
        entry.y         = objects[i].y;
        entry.x         = objects[i].x;
        entry.tile      = objects[i].tile;
        entry.xflip     = objects[i].xflip;
    }
}

void twoPlayerGame(GameContext& game, const TwoPlayerWiring& wiring) {
    MultiplayerState& multiplayer = game.multiplayer;

    // The heart object, written every frame at y = 0, where nothing shows it (tetris.asm:1673-1680).
    OamEntry& heart = game.engine.oam[kHeartObject];
    heart           = OamEntry{};
    heart.x         = kHeartX;
    heart.tile      = static_cast<std::uint8_t>(CharTile::HEART);

    if (!handleStartSelect(game, wiring.softReset, wiring.now)) {
        return;
    }
    if (game.flow.paused) {
        return;
    }

    // The one-player frame's steps, in its order, without the score award and the demo hooks
    // (tetris.asm:1683-1687).
    rotateAndShiftPiece(game);
    dropPiece(game);
    checkForCompletedRows(game);
    lockPieceIntoBackground(game);
    moveBlocksDownAfterLineClear(game);

    measureStackHeight(game, wiring.currentMusic);

    // The round's end on this side (tetris.asm:1689-1721).
    if (multiplayer.linesGoalReached) {
        multiplayer.tx             = kLinesDoneByte;
        multiplayer.outgoingStatus = kLinesDoneByte;
        multiplayer.roundOutcome   = RoundOutcome::WE_WON;
        game.flow.gameState        = GameState::TWO_PLAYER_END_JINGLE;
        game.flow.timer2           = kRoundEndTimer2;
        endRound(game, nowFrom(wiring.now));
        endOfRoundTail(game);
    } else if (game.flow.gameState == GameState::INIT_GAME_OVER) {
        // This frame's lock topped the stack out, and the curtain is already on its way.
        multiplayer.tx             = kToppedOutByte;
        multiplayer.outgoingStatus = kToppedOutByte;
        multiplayer.roundOutcome   = RoundOutcome::WE_LOST;
        endRound(game, nowFrom(wiring.now));
        endOfRoundTail(game);
    }

    readRoundStatus(game, nowFrom(wiring.now));
    applyReceivedGarbage(game);
}

void measureStackHeight(GameContext& game, const MusicQuery& currentMusic) {
    const auto    empty  = static_cast<std::uint8_t>(CharTile::SPACE);
    std::uint8_t  height = 0;
    for (std::size_t row = 0; row < kPlayingFieldRows && height == 0; ++row) {
        for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
            if (game.field.fieldCell(row, col) != empty) {
                height = static_cast<std::uint8_t>(kPlayingFieldRows - row);
                break;
            }
        }
    }
    game.multiplayer.outgoingStatus = height;

    const std::optional<MusicId> playing = currentMusic ? currentMusic() : std::nullopt;
    const bool                   danger  = playing == MusicId::DANGER;
    if (height >= kDangerHeight) {
        if (danger || game.audioCues.wave == WaveSfxId::GAME_OVER) {
            return;
        }
        game.audioCues.music = MusicId::DANGER;
        return;
    }
    if (danger) {
        switchMusic(game);
    }
}

void readRoundStatus(GameContext& game, std::uint64_t nowNanos) {
    MultiplayerState& multiplayer = game.multiplayer;
    if (multiplayer.transferCompleted == 0) {
        return;
    }
    multiplayer.transferCompleted = 0;

    const std::uint8_t byte = multiplayer.rx;

    if (byte == kToppedOutByte) {
        // .label_C64 (tetris.asm:1864-1876): having topped out too, the round is drawn.
        if (multiplayer.roundOutcome == RoundOutcome::WE_LOST) {
            multiplayer.winDoesNotCount = true;
            composeAndSend(game);
            return;
        }
        multiplayer.roundOutcome = RoundOutcome::WE_WON;
        game.flow.gameState      = GameState::TWO_PLAYER_END_JINGLE;
        game.flow.timer2         = kRoundEndTimer2;
        setGauge(game, static_cast<std::uint8_t>(kGaugeObjects));
        endRound(game, nowNanos);
        composeAndSend(game);
        return;
    }

    if (byte == kLinesDoneByte) {
        // .label_C50 (tetris.asm:1850-1858): having finished too, the round is drawn. Otherwise this
        // side starts its own curtain, which closes its round.
        if (multiplayer.roundOutcome == RoundOutcome::WE_WON) {
            multiplayer.winDoesNotCount = true;
            composeAndSend(game);
            return;
        }
        multiplayer.roundOutcome = RoundOutcome::WE_LOST;
        game.flow.gameState      = GameState::INIT_GAME_OVER;
        composeAndSend(game);
        return;
    }

    if (byte == 0) {
        setGauge(game, 0);
        composeAndSend(game);
        return;
    }

    if ((byte & kAttackFlag) != 0) {
        // .label_C82 (tetris.asm:1883-1888).
        const auto rows = static_cast<std::uint8_t>(byte & kAttackRowsMask);
        if (rows >= kAttackRowsLimit) {
            composeAndSend(game);
            return;
        }
        multiplayer.garbageRowsReceived = rows;
        consumeAndStage(game);
        return;
    }

    if (byte <= kGaugeObjects) {
        setGauge(game, byte);
    }
    composeAndSend(game);
}

void onPauseArrived(GameContext& game, bool held) { game.link.pausedThere = held; }

void twoPlayerPauseBeat(GameContext& game, const NowNanos& now) {
    const bool covered = settingsOverTwoPlayerRound(game) || roomMenuOverTwoPlayerRound(game);
    if (game.flow.gameState != GameState::TWO_PLAYER_GAME && !covered) {
        return;
    }

    LinkState& link = game.link;
    if (link.pausedHere && link.pausedThere && !isMaster(game)) {
        link.pausedHere = false;
        link.sendPause  = true;
    }
    // The round is about to run again, so whatever is over it comes down first.
    if (covered && !link.pausedHere && !link.pausedThere) {
        if (roomMenuOverTwoPlayerRound(game)) {
            closeRoomMenuOverRound(game);
        } else {
            closeSettings(game);
        }
    }
    applyTwoPlayerPause(game, now);
}

void applyReceivedGarbage(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;

    if (multiplayer.garbageRowsPending == 0) {
        // .label_C98 (tetris.asm:1899-1906): an attack just read is staged for the next spawn.
        if (multiplayer.garbageRowsReceived != 0) {
            multiplayer.garbageRowsPending  = multiplayer.garbageRowsReceived;
            multiplayer.garbageRowsReceived = 0;
        }
        return;
    }
    if ((multiplayer.garbageRowsPending & kStagedApplyBit) == 0) {
        return;  // staged; the next spawn sets bit 7
    }

    // .label_CA2 (tetris.asm:1908-1960): board rows 1-17 move up `rows` rows. A row whose new place is
    // above row 0 is gone: the original writes it into the memory before the board ($C7E2 onward for
    // two rows), which nothing reads, and the port's board has no rows there.
    const std::size_t rows = multiplayer.garbageRowsPending & kStagedRowsMask;
    PlayingFieldState& field = game.field;
    for (std::size_t row = 1; row < kPlayingFieldRows; ++row) {
        if (row >= rows) {
            copyFieldRow(field, row, row - rows);
        }
    }
    // The bottom rows become the attack row, its hole in the same column every time.
    for (std::size_t row = kPlayingFieldRows - rows; row < kPlayingFieldRows; ++row) {
        for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
            field.fieldCell(row, col) = field.attackRow[col];
        }
    }

    game.flow.wipeCounter          = kAttackWipeStart;
    multiplayer.garbageWipeActive  = true;
    multiplayer.garbageRowsPending = 0;
    recordGarbageReceived(game, static_cast<std::uint8_t>(rows));
}

void installTwoPlayerRoundHandler(GameStateDispatcher& dispatcher, TwoPlayerWiring wiring) {
    dispatcher.setHandler(GameState::TWO_PLAYER_GAME,
                          [wiring = std::move(wiring)](GameContext& g) { twoPlayerGame(g, wiring); });
}

}  // namespace kirpich::systems
