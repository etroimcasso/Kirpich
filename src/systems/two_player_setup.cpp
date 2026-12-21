#include "systems/two_player_setup.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/game_type.h>
#include <kirpich/music_type.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>
#include <kirpich/sprite_id.h>

#include "data/gravity.h"  // framesPerDrop
#include "data/misc.h"     // the face objects, the start-height cursor coordinates
#include "data/scene_sprites.h"
#include "data/sfx.h"
#include "data/tilemaps.h"  // kMultiplayerDifficultyTilemap, kMultiplayerGameplayTilemap
#include "render/screens/get_ready/get_ready.h"  // installGetReady
#include "retropp/input.h"  // actionId
#include "state/link_state.h"
#include "state/playing_field_state.h"
#include "state/sprite_renderer_state.h"
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"     // PointerState
#include "systems/gameplay.h"  // fillPlayingFieldAndWipe, clearBelowFieldRows, stampPauseMessage, loadSpriteTemplate
#include "systems/line_clear.h"       // clearLineClearsList
#include "systems/menu_screens.h"     // loadConfigScreenBody, selectMusicType, the cursor helpers
#include "systems/readouts.h"         // drawNumber
#include "systems/screen.h"           // loadScreenTilemap, loadTileSheet
#include "systems/scoring.h"          // clearScoreAndStats
#include "systems/serial_link.h"      // clockOut, linkBarrier
#include "systems/sprite_renderer.h"  // renderCursors, renderActivePieceSprite, renderPreviewPieceSprite
#include "systems/stats.h"            // beginTwoPlayerRound
#include "systems/two_player_names.h"  // twoPlayerSides, writeHeightScreenNames
#include "systems/two_player_round.h"  // copyObjects, the gauge
#include "vm/garbage_fill.h"          // initGarbage, kMultiplayerGarbageTopRow
#include "vm/piece_random.h"          // pickRandomPiece

namespace kirpich::systems {

namespace {

// The config screen's game-type cursor slot ($C210). On the height screen the first two slots carry the
// master's and the slave's height cursors.
constexpr std::size_t kGameTypeCursorSlot = 1;
constexpr std::size_t kMarioCursorSlot    = 0;
constexpr std::size_t kLuigiCursorSlot    = 1;

// The heights a side can choose, 0-5, as two rows of three.
constexpr std::uint8_t kStartHeightCount = 6;
constexpr std::uint8_t kStartHeightMax   = kStartHeightCount - 1;
constexpr std::uint8_t kStartHeightsPerRow = 3;

// The send request the difficulty init and the round preparation write. Any non-zero value asks; the
// original writes 3 at both sites.
constexpr std::uint8_t kSendRequest = 3;
// The send request the music and height screens write.
constexpr std::uint8_t kSendRequestOne = 1;

// How many pieces the master draws and throws away before it fills the list, so the list starts past
// the pipeline the previous round left (tetris.asm:995-997).
constexpr int kWarmUpDraws = 3;

// Where the face objects go in the object buffer: the height screen's pair of faces takes eight
// entries from 32, and a round's own face four (tetris.asm:1038, :1278).
constexpr std::size_t kFaceFirstObject = 32;

// The height screen's table holds the master's face, in the upper box, and then the slave's.
constexpr std::size_t kFaceObjects = kMarioFaceObjects.size();
static_assert(kMarioLuigiFaceObjects.size() == 2 * kFaceObjects);
static_assert(kMarioLuigiFaceObjects[0].tile == kMarioFaceObjects[0].tile);
static_assert(kMarioLuigiFaceObjects[kFaceObjects].tile == kLuigiFaceObjects[0].tile);

// The wipe step at which the round's preparation builds the gauge and punches the hole.
constexpr std::uint8_t kPrepareWipeStep = 5;

// The wipe step the bulk transfer leaves the field at, which starts the reveal.
constexpr std::uint8_t kRevealWipeStart = 2;

// A two-player round is thirty lines, starts at level 1 and plays as Type B (tetris.asm:1240-1262,
// :1281-1282).
constexpr std::uint16_t kTwoPlayerLines = 30;
constexpr std::uint8_t  kTwoPlayerLevel = 1;

// Where the two-player panel shows the line count ($9950, two digits) and this side's starting height
// ($98B0 and $9CB0, one digit).
constexpr std::size_t  kLinesRow        = 10;
constexpr std::size_t  kLinesCol        = 16;
constexpr std::uint8_t kLinesDigitPairs = 1;
constexpr std::size_t  kHeightRow       = 5;
constexpr std::size_t  kHeightCol       = 16;

// The row below the field, which the round start's garbage shift may have overwritten, and the solid
// block it is restored with (tetris.asm:1543-1551).
constexpr std::size_t  kFloorRow  = kPlayingFieldRows;
constexpr std::uint8_t kFloorTile = 0x80;

// The board rows the round start's garbage block comes from and returns to: the ten rows from the top
// of the fill to the bottom of the field.
constexpr std::size_t kBlockTopRow = vm::kMultiplayerGarbageTopRow;
constexpr std::size_t kBlockRows   = kPlayingFieldRows - kBlockTopRow;
static_assert(kBlockRows * kPlayingFieldCols == kBoardBlockCells,
              "the block on the wire is the fill's rows, all ten columns of each");

// The piece-list entries the first two pieces of a round come from, and the count that leaves.
constexpr std::uint8_t kPiecesSeeded = 2;

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

bool isMaster(const GameContext& game) { return game.multiplayer.role == SerialRole::MASTER; }

std::uint8_t space() { return static_cast<std::uint8_t>(CharTile::SPACE); }

// UpdatePlayerStartHeightCursors (tetris.asm:1206-1215): both height cursors to their heights, with
// no sound (the .afterSFX entry).
void updateTwoPlayerHeightCursors(GameContext& game) {
    updateDigitCursor(game, kMarioCursorSlot, kMarioStartHeightCursorCoordinates,
                      game.multiplayer.marioStartHeight, /*playSfx=*/false);
    updateDigitCursor(game, kLuigiCursorSlot, kLuigiStartHeightCursorCoordinates,
                      game.multiplayer.luigiStartHeight, /*playSfx=*/false);
}

// The received-garbage pipeline, cleared by the music and difficulty inits alike (tetris.asm:895-899,
// :1018-1022).
void clearGarbagePipeline(MultiplayerState& multiplayer) {
    multiplayer.garbageRowsToSend   = 0;
    multiplayer.garbageRowsReceived = 0;
    multiplayer.garbageRowsPending  = 0;
    multiplayer.garbageWipeActive   = false;
    multiplayer.linesGoalReached    = false;
}

// The height under a left click over the picture this frame, among `own` - the heights a copy's own
// cursor stands on - or nothing.
std::optional<std::uint8_t> clickedHeight(const GameContext& game,
                                          std::span<const SpriteCoordinate> own) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen || !mouse.clicked) {
        return std::nullopt;
    }
    return cursorChoiceAt(own, SpriteId::DIGIT_0, mouse.cursor.x, mouse.cursor.y);
}

// The height cursor walk (tetris.asm:1158-1196): right and left step one height within 0-5, up and down
// move between the two rows of three, and a move cues the menu sound. Every path redraws both cursors.
// A left click on one of the copy's own heights (`own`) moves its cursor there the same way; the other
// side's heights are not its to click.
void walkHeightCursor(GameContext& game, std::uint8_t& height,
                      std::span<const SpriteCoordinate> own) {
    std::uint8_t next = height;
    if (const std::optional<std::uint8_t> clicked = clickedHeight(game, own)) {
        next = *clicked;
    } else if (pressed(game, Action::MenuRight)) {
        if (next != kStartHeightMax) ++next;
    } else if (pressed(game, Action::MenuLeft)) {
        if (next != 0) --next;
    } else if (pressed(game, Action::MenuUp)) {
        if (next >= kStartHeightsPerRow) next -= kStartHeightsPerRow;
    } else if (pressed(game, Action::MenuDown)) {
        if (next < kStartHeightsPerRow) next += kStartHeightsPerRow;
    }
    if (next != height) {
        height                = next;
        game.audioCues.square = SquareSfxId::TINK;
    }
    updateTwoPlayerHeightCursors(game);
    renderCursors(game);
}

// GameState_17.startGameplay + 3 (tetris.asm:1113-1139), the round start. Reached from the height
// screen on a first round, after its object clear, and from the difficulty init on a rematch, which
// cleared the objects itself. A send still pending is withdrawn, so the master clocks no byte at the slave
// before the bulk transfer.
//
// The master lays its starting garbage. A first round then goes to the round init on the next tick; a
// rematch runs the whole round init now, in the same tick - the original jumps into GameState_18 just past
// its screen-off call ($828), which is the rest of it. Either way the round init ends in the countdown.
void roundStart(GameContext& game, const TwoPlayerWiring& wiring) {
    game.multiplayer.sendPending = 0;
    if (isMaster(game)) {
        game.flow.completedRowCount = 0;
        vm::initGarbage(game, wiring.garbageFold, vm::kMultiplayerGarbageTopRow);
    }
    if (!game.multiplayer.subsequentRound) {
        game.flow.gameState = GameState::INIT_2P_GAME;
        return;
    }
    initTwoPlayerRound(game, wiring.profile);
}

// .startGameplay (tetris.asm:1111-1112): the objects cleared, then the round start.
void startTwoPlayerRound(GameContext& game, const TwoPlayerWiring& wiring) {
    clearOamObjects(game);
    roundStart(game, wiring);
}

// The round start's garbage block lands by a side's own starting height (tetris.asm:1341-1386 on the
// master, :1457-1500 on the slave, which land in the same rows): its ten rows on board rows
// 18 - 2 * height to 27 - 2 * height, with rows 8 to 17 - 2 * height emptied above it. At height 5 the
// block stays where the fill put it and nothing is emptied. The rows that fall below the floor are
// written as the original writes them, and a later attack raises them into view.
void placeRoundStartGarbage(PlayingFieldState& field, const BoardFrame& block, std::uint8_t height) {
    const std::size_t top = kPlayingFieldRows - 2 * std::size_t{height};
    for (std::size_t row = 0; row < kBlockRows; ++row) {
        for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
            field.board[top + row][kPlayingFieldOriginCol + col] =
                block.cells[row * kPlayingFieldCols + col];
        }
    }
    for (std::size_t row = kBlockTopRow; row < top; ++row) {
        for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
            field.board[row][kPlayingFieldOriginCol + col] = space();
        }
    }
}

// One of the bulk transfer's syncs: the master clocks `masterCode` until it reads `slaveCode`, and the
// slave, having staged `slaveCode`, waits until it reads `masterCode`. Answers whether this side is
// through.
bool syncCrossed(GameContext& game, std::uint8_t masterCode, std::uint8_t slaveCode) {
    MultiplayerState& multiplayer = game.multiplayer;
    if (multiplayer.transferCompleted == 0) {
        return false;
    }
    multiplayer.transferCompleted = 0;
    if (isMaster(game)) {
        if (multiplayer.rx == slaveCode) {
            return true;
        }
        clockOut(game, masterCode);
        return false;
    }
    return multiplayer.rx == masterCode;
}

// GameState_19.nextState (tetris.asm:1430-1455): the bulk transfer is done. The floor row is restored,
// the reveal starts, the protocol goes to ACKNOWLEDGE, and the first two entries of the piece list
// become the active and preview pieces, which leaves the list's cursor at the third. Both sides start
// recording the round here: the heart rule has crossed by now, because the master sends it before the
// sync that precedes the piece list.
void finishBulkTransfer(GameContext& game, const NowNanos& now) {
    for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
        game.field.board[kFloorRow][kPlayingFieldOriginCol + col] = kFloorTile;
    }
    game.link.bulk                  = BulkStep::NONE;
    game.flow.gameState             = GameState::PREPARE_GARBAGE;
    game.flow.wipeCounter           = kRevealWipeStart;
    game.multiplayer.protocolState  = SerialState::ACKNOWLEDGE;
    game.spriteRenderer.slots[kActivePieceSlot].spriteId =
        static_cast<SpriteId>(game.engine.pieceList[0].raw);
    game.spriteRenderer.slots[kPreviewPieceSlot].spriteId =
        static_cast<SpriteId>(game.engine.pieceList[1].raw);
    game.flow.numPiecesPlayed = kPiecesSeeded;
    beginTwoPlayerRound(game, now ? now() : 0);
}

// The gravity a two-player round plays at: level 1's, at heart speed when the round's rule says so.
void setTwoPlayerGravity(GameFlowState& flow) {
    flow.framesPerDrop = framesPerDrop(flow.level, flow.twoPlayerHeart != 0);
    flow.dropTimer     = flow.framesPerDrop;
}

}  // namespace

void initTwoPlayerMusicSelection(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;
    multiplayer.protocolState     = SerialState::ACKNOWLEDGE;

    // The config screen's body, then its game-type cursor hidden: there is no choosing the game type in
    // two-player play (tetris.asm:887-890).
    loadConfigScreenBody(game);
    game.spriteRenderer.slots[kGameTypeCursorSlot].hidden = true;
    renderCursors(game);

    // The original stores whatever RenderCursors left in its accumulator here, which is zero, so no
    // send is requested (tetris.asm:891-892; the upstream marks the two lines as swapped).
    multiplayer.sendPending = 0;

    game.link.staged = 0;
    multiplayer.tx   = 0;
    clearGarbagePipeline(multiplayer);
    game.flow.wipeCounter         = 0;
    game.audioCues.resetRequested = true;  // InitAudio (:901)
    game.flow.gameState           = GameState::SELECT_2P_MUSIC;
}

void selectTwoPlayerMusic(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;

    // A left click on the choice the cursor is on confirms it, as A and Start do.
    const PointerState& mouse = game.joypad.pointer;
    const bool clickedOnCursor =
        mouse.onScreen && mouse.clicked &&
        musicTypeAt(mouse.cursor.x, mouse.cursor.y) == game.flow.musicType;
    const bool confirm =
        pressed(game, Action::Confirm) || pressed(game, Action::Start) || clickedOnCursor;

    // The cursor half: the master walks it (GameState_0F, whose Back is inert in two-player, and whose
    // mouse moves it onto another choice); the slave redraws it when the master's choice has changed its
    // own, without the menu sound, and takes neither the buttons nor the mouse.
    if (isMaster(game)) {
        if (!confirm) {
            selectMusicType(game);
        }
    } else if (multiplayer.musicSelectionChanged) {
        multiplayer.musicSelectionChanged = false;
        positionMusicTypeSprite(game, /*playSfx=*/false);
        switchMusic(game);
        renderCursors(game);
    }

    const auto music = static_cast<std::uint8_t>(game.flow.musicType);

    if (isMaster(game)) {
        if (confirm) {
            multiplayer.tx          = kSerialMusicChosen;
            multiplayer.sendPending = kSendRequestOne;
            return;
        }
        if (multiplayer.transferCompleted == 0) {
            return;
        }
        multiplayer.transferCompleted = 0;
        // The transfer that carried the confirmation has completed, so the slave has it too.
        if (multiplayer.tx == kSerialMusicChosen) {
            clearOamObjects(game);
            game.flow.gameState = GameState::INIT_2P_DIFFICULTY;
            return;
        }
        multiplayer.tx          = music;
        multiplayer.sendPending = kSendRequestOne;
        return;
    }

    if (multiplayer.transferCompleted == 0) {
        return;
    }
    multiplayer.transferCompleted = 0;
    multiplayer.tx                = kSerialMusicAck;
    if (multiplayer.rx == kSerialMusicChosen) {
        clearOamObjects(game);
        game.flow.gameState = GameState::INIT_2P_DIFFICULTY;
        return;
    }
    if (multiplayer.rx == music) {
        return;
    }
    game.flow.musicType               = static_cast<MusicType>(multiplayer.rx);
    multiplayer.musicSelectionChanged = true;
}

void initTwoPlayerDifficulty(GameContext& game, const TwoPlayerWiring& wiring) {
    MultiplayerState& multiplayer = game.multiplayer;
    multiplayer.protocolState     = SerialState::ACKNOWLEDGE;

    // Only the master draws: the slave plays the list the master sends it at the round start
    // (tetris.asm:995-1004).
    if (isMaster(game)) {
        for (int i = 0; i < kWarmUpDraws; ++i) {
            (void)vm::pickRandomPiece(wiring.draw, game.flow);
        }
        for (Piece& piece : game.engine.pieceList) {
            piece = vm::pickRandomPiece(wiring.draw, game.flow);
        }
    }

    loadTileSheet(game.display, TileSheet::GAMEPLAY);
    loadScreenTilemap(game.display, kMultiplayerDifficultyTilemap);
    clearOamObjects(game);

    // The field filled with spaces and no wipe: the original's fill entry does not arm one, and the
    // shared fill does, so the arm is undone at once (tetris.asm:1011-1012, :1023).
    fillPlayingFieldAndWipe(game, space());
    game.flow.wipeCounter = 0;

    multiplayer.sendPending       = kSendRequest;
    game.link.staged              = 0;
    multiplayer.tx                = 0;
    clearGarbagePipeline(multiplayer);
    multiplayer.transferCompleted = 0;

    // The attack row: the ten bricks every incoming attack is built from (tetris.asm:1025-1031).
    game.field.attackRow.fill(kAttackRowBrickTile);

    // A rematch goes straight to the round start from here (`jp nz, $76D`, tetris.asm:1032-1034).
    if (multiplayer.subsequentRound) {
        roundStart(game, wiring);
        return;
    }

    const TwoPlayerSides sides = twoPlayerSides(game, wiring.profile);
    writeHeightScreenNames(game.display.map, sides);

    switchMusic(game);
    // A face for each side with no icon of its own. Where a side has one, its entries stay as the clear left
    // them and the frame draws the icon there.
    const std::span<const OamObject> faces{kMarioLuigiFaceObjects};
    if (!sides.master.ownIcon) {
        copyObjects(game, kFaceFirstObject, faces.first(kFaceObjects));
    }
    if (!sides.slave.ownIcon) {
        copyObjects(game, kFaceFirstObject + kFaceObjects, faces.subspan(kFaceObjects));
    }
    loadSceneSprites(game.spriteRenderer, twoPlayerHeightSprites());
    updateTwoPlayerHeightCursors(game);
    renderCursors(game);

    multiplayer.ourWins         = 0;
    multiplayer.theirWins       = 0;
    multiplayer.advantageOurs   = 0;
    multiplayer.advantageTheirs = 0;
    multiplayer.deuce           = 0;
    game.flow.gameState         = GameState::SELECT_2P_HEIGHT;
}

void selectTwoPlayerHeight(GameContext& game, const TwoPlayerWiring& wiring) {
    MultiplayerState& multiplayer = game.multiplayer;

    if (isMaster(game)) {
        // A sends the start code as Start does, as it confirms the music on the screen before, and so
        // does a left click on the height the master's cursor is on.
        const bool start = pressed(game, Action::Confirm) || pressed(game, Action::Start) ||
                           clickedHeight(game, kMarioStartHeightCursorCoordinates) ==
                               multiplayer.marioStartHeight;
        if (start) {
            multiplayer.tx                = kSerialStartGame;
            multiplayer.transferCompleted = 0;
            multiplayer.sendPending       = kSendRequestOne;
        } else if (multiplayer.transferCompleted != 0) {
            // The transfer that carried the start code has completed, so the slave has it too.
            if (multiplayer.tx == kSerialStartGame) {
                startTwoPlayerRound(game, wiring);
                return;
            }
            if (multiplayer.rx < kStartHeightCount) {
                multiplayer.luigiStartHeight = multiplayer.rx;
            }
            multiplayer.tx                = multiplayer.marioStartHeight;
            multiplayer.transferCompleted = 0;
            multiplayer.sendPending       = kSendRequestOne;
        }
        blinkCursor(game, kMarioCursorSlot);
        walkHeightCursor(game, multiplayer.marioStartHeight, kMarioStartHeightCursorCoordinates);
        return;
    }

    // The slave's byte goes out on the master's next clock, so it requests no send.
    if (multiplayer.transferCompleted != 0) {
        if (multiplayer.rx == kSerialStartGame) {
            startTwoPlayerRound(game, wiring);
            return;
        }
        if (multiplayer.rx < kStartHeightCount) {
            multiplayer.marioStartHeight = multiplayer.rx;
        }
        multiplayer.tx                = multiplayer.luigiStartHeight;
        multiplayer.transferCompleted = 0;
    }
    blinkCursor(game, kLuigiCursorSlot);
    walkHeightCursor(game, multiplayer.luigiStartHeight, kLuigiStartHeightCursorCoordinates);
}

void initTwoPlayerRound(GameContext& game, const PlayerProfile* profile) {
    MultiplayerState& multiplayer = game.multiplayer;
    GameFlowState&    flow        = game.flow;

    // The entry clears, the bytes the one-player round init clears too (tetris.asm:1219-1225): the
    // preview's status, the lock stage, the blink phase, the top-out count that shares its byte with the
    // top-score pointer, and the line count's high byte.
    game.spriteRenderer.slots[kPreviewPieceSlot].hidden = false;
    flow.pieceLockStage  = 0;
    flow.blinkCounter    = 0;
    flow.topOutLockCount = 0;
    flow.lines           = 0;

    // The protocol's bytes (tetris.asm:1226-1231).
    multiplayer.transferCompleted = 0;
    game.link.staged              = 0;
    game.link.pausedHere          = false;
    game.link.pausedThere         = false;
    multiplayer.sendPending       = 0;
    multiplayer.rx                = 0;
    multiplayer.tx                = 0;
    multiplayer.roundOutcome      = RoundOutcome::NONE;

    clearScoreAndStats(game);
    clearLineClearsList(game);
    clearBelowFieldRows(game.field);
    flow.wipeCounter = 0;
    clearOamObjects(game);

    // The two-player backdrop in both maps, and the pause message in the second (tetris.asm:1238-1250).
    loadScreenTilemap(game.display.map, kMultiplayerGameplayTilemap);
    loadScreenTilemap(game.display.secondMap, kMultiplayerGameplayTilemap);
    stampPauseMessage(game.display.secondMap);

    loadSpriteTemplate(game.spriteRenderer.slots[kActivePieceSlot], activePieceSprite());
    loadSpriteTemplate(game.spriteRenderer.slots[kPreviewPieceSlot], previewPieceSprite());

    // Thirty lines, into the live map only (tetris.asm:1257-1262).
    flow.lines = kTwoPlayerLines;
    drawNumber(game.display.map, kLinesRow, kLinesCol, kTwoPlayerLines, kLinesDigitPairs);

    // Level 1, whatever was chosen for one player (upstream: "Why? Bug"), and the gravity it reads. The
    // master's heart setting is the round's heart rule; the slave's comes over the link, with the
    // master's copy of the game's rules.
    flow.level                = kTwoPlayerLevel;
    multiplayer.isMultiplayer = true;
    if (isMaster(game)) {
        flow.twoPlayerHeart = heartModeActive(game) ? 1 : 0;
        game.link.sendRules = true;
    }
    setTwoPlayerGravity(flow);
    flow.completedRowCount = 0;

    // This side's face and its own starting height, the master Mario and the slave Luigi
    // (tetris.asm:1266-1280). A player with an icon of their own has it there instead, drawn by the frame.
    const bool           master = isMaster(game);
    const std::uint8_t   height = master ? multiplayer.marioStartHeight : multiplayer.luigiStartHeight;
    const TwoPlayerSides sides  = twoPlayerSides(game, profile);
    if (!(master ? sides.master : sides.slave).ownIcon) {
        copyObjects(game, kFaceFirstObject, master ? std::span<const OamObject>{kMarioFaceObjects}
                                                   : std::span<const OamObject>{kLuigiFaceObjects});
    }
    game.display.map[kHeightRow][kHeightCol]       = height;
    game.display.secondMap[kHeightRow][kHeightCol] = height;

    flow.gameType             = GameType::TYPE_B;
    multiplayer.protocolState = SerialState::RECEIVE;

    // The countdown, from 3, over the round's screen; the bulk transfer follows it.
    game.getReady.reset();
    flow.gameState = GameState::GET_READY;
}

void twoPlayerBulkTransfer(GameContext& game, const NowNanos& now) {
    LinkState&         link   = game.link;
    const bool         master = isMaster(game);
    const auto         masterCode = static_cast<std::uint8_t>(SerialRole::MASTER);
    const auto         slaveCode  = static_cast<std::uint8_t>(SerialRole::SLAVE);

    switch (link.bulk) {
        case BulkStep::NONE:
            link.bulk = BulkStep::SYNC_BOARD;
            if (master) {
                clockOut(game, masterCode);
            } else {
                link.staged = slaveCode;
            }
            return;

        case BulkStep::SYNC_BOARD:
            if (syncCrossed(game, masterCode, slaveCode)) {
                link.bulk      = BulkStep::BOARD;
                link.sendBoard = master;
            }
            return;

        case BulkStep::BOARD:
            // The block went out at the end of the tick that reached this step; the master now moves its
            // own copy by its own height. The slave waits for the block (onBoardArrived).
            if (master) {
                placeRoundStartGarbage(game.field, roundStartBlock(game),
                                       game.multiplayer.marioStartHeight);
                link.bulk = BulkStep::SYNC_LIST;
                clockOut(game, masterCode);
            }
            return;

        case BulkStep::SYNC_LIST:
            if (syncCrossed(game, masterCode, slaveCode)) {
                link.bulk     = BulkStep::LIST;
                link.sendList = master;
            }
            return;

        case BulkStep::LIST:
            // The list went out at the end of the tick that reached this step. The slave waits for it
            // (onPieceListArrived).
            if (master) {
                link.bulk = BulkStep::SYNC_DONE;
                clockOut(game, kSerialBulkDone);
            }
            return;

        case BulkStep::SYNC_DONE:
            if (syncCrossed(game, kSerialBulkDone, kSerialBulkDoneAck)) {
                finishBulkTransfer(game, now);
            }
            return;
    }
}

void prepareTwoPlayerRound(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;

    // While the field is revealed: at the fifth step, the gauge and the hole, and a send to start the
    // exchange the barrier below reads (tetris.asm:1635-1667).
    if (game.flow.wipeCounter != 0) {
        if (game.flow.wipeCounter != kPrepareWipeStep) {
            return;
        }
        for (std::size_t i = 0; i < kGaugeObjects; ++i) {
            OamEntry& entry = game.engine.oam[kGaugeFirstObject + i];
            entry          = OamEntry{};
            entry.y        = kGaugeParkedY;
            entry.x        = kGaugeX;
            entry.tile     = kGaugeTile;
            entry.behindBg = true;
        }
        game.field.attackRow[attackRowHoleColumn(game.engine.pieceList.back().raw)] = space();
        multiplayer.sendPending = kSendRequest;
        return;
    }

    if (!linkBarrier(game, kBarrierRoundStartSlave, kBarrierRoundStartMaster)) {
        return;
    }
    multiplayer.protocolState = SerialState::EXCHANGE;
    if (game.engine.hidePreviewPiece) {
        game.spriteRenderer.slots[kPreviewPieceSlot].hidden = true;
    }
    renderActivePieceSprite(game);
    renderPreviewPieceSprite(game);
    switchMusic(game);
    multiplayer.subsequentRound = false;
    game.flow.gameState         = GameState::TWO_PLAYER_GAME;
}

BoardFrame roundStartBlock(const GameContext& game) {
    BoardFrame frame;
    for (std::size_t row = 0; row < kBlockRows; ++row) {
        for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
            frame.cells[row * kPlayingFieldCols + col] = game.field.fieldCell(kBlockTopRow + row, col);
        }
    }
    return frame;
}

PieceListFrame pieceListFrame(const GameContext& game) {
    PieceListFrame frame;
    for (std::size_t i = 0; i < kPieceListEntries; ++i) {
        frame.pieces[i] = game.engine.pieceList[i].raw;
    }
    return frame;
}

void onBoardArrived(GameContext& game, const BoardFrame& frame) {
    if (game.link.bulk != BulkStep::BOARD || isMaster(game)) {
        return;
    }
    placeRoundStartGarbage(game.field, frame, game.multiplayer.luigiStartHeight);
    game.link.bulk   = BulkStep::SYNC_LIST;
    game.link.staged = static_cast<std::uint8_t>(SerialRole::SLAVE);
}

void onPieceListArrived(GameContext& game, const PieceListFrame& frame) {
    if (game.link.bulk != BulkStep::LIST || isMaster(game)) {
        return;
    }
    for (std::size_t i = 0; i < kPieceListEntries; ++i) {
        game.engine.pieceList[i] = Piece{frame.pieces[i]};
    }
    game.link.bulk   = BulkStep::SYNC_DONE;
    game.link.staged = kSerialBulkDoneAck;
}

void onRulesArrived(GameContext& game, const RulesFrame& frame) {
    if (isMaster(game)) {
        return;
    }
    game.flow.twoPlayerHeart       = frame.heart;
    game.flow.twoPlayerRules.ghost = frame.ghost;
    game.flow.twoPlayerRules.wins  = std::max(frame.wins, kWinsLow);
    setTwoPlayerGravity(game.flow);
}

std::size_t attackRowHoleColumn(std::uint8_t pieceByte) {
    // The original decrements the byte once per cell, wrapping back to the first cell after the tenth,
    // and makes the hole where the byte reaches zero. A byte of zero reaches zero only after wrapping
    // through all 256 values.
    const std::size_t count = pieceByte == 0 ? std::size_t{256} : std::size_t{pieceByte};
    return (count - 1) % kPlayingFieldCols;
}

void installTwoPlayerSetupHandlers(GameStateDispatcher& dispatcher, TwoPlayerWiring wiring) {
    dispatcher.setHandler(GameState::INIT_2P_MUSIC_SELECTION, initTwoPlayerMusicSelection);
    dispatcher.setHandler(GameState::SELECT_2P_MUSIC, selectTwoPlayerMusic);
    dispatcher.setHandler(GameState::INIT_2P_DIFFICULTY, [wiring](GameContext& g) {
        initTwoPlayerDifficulty(g, wiring);
    });
    dispatcher.setHandler(GameState::SELECT_2P_HEIGHT, [wiring](GameContext& g) {
        selectTwoPlayerHeight(g, wiring);
    });
    dispatcher.setHandler(GameState::INIT_2P_GAME, [profile = wiring.profile](GameContext& g) {
        initTwoPlayerRound(g, profile);
    });
    dispatcher.setHandler(GameState::INIT_2P_GAME_2, [now = wiring.now](GameContext& g) {
        twoPlayerBulkTransfer(g, now);
    });
    dispatcher.setHandler(GameState::PREPARE_GARBAGE, prepareTwoPlayerRound);
    installGetReady(dispatcher);
}

}  // namespace kirpich::systems
