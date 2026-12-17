#include "systems/boot.h"

#include <optional>

#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/game_type.h>
#include <kirpich/music_type.h>

#include "state/achievement_persistence.h"
#include "state/high_score_persistence.h"
#include "state/stats_persistence.h"

namespace kirpich::systems {

// ClearTilemap9800 (tetris.asm:6343-6344), which loads $9BFF and falls into ClearTilemap
// (:6345-6354): $400 bytes of the character map's space glyph, walked downward.
//
// The value is the space glyph, not zero - the routine writes `" "` through the character map, which
// puts $2F in every cell. The walk's direction is not reproduced: nothing writes the map between the
// first cell and the last, so the order cannot be observed and the fill says what it means.
//
// This covers the FIRST map only. At boot the second was zeroed by the video-memory clear (:329-338)
// and nothing fills it here, which is why the two maps hold different values after a boot.
void clearFirstBackgroundMap(DisplayState& display) {
    for (auto& row : display.map) {
        row.fill(static_cast<std::uint8_t>(CharTile::SPACE));
    }
}

void coldBoot(GameContext& game) {
    // The six clear loops at :265-274, :311-317, :319-327, :329-338, :340-345 and :347-352, together.
    // Each one covers a whole region of the original's memory and every piece of state this port holds
    // boots to zero, so one whole-image reset is all six - contract §3 maps each loop to the members it
    // reaches. The two that land on nothing the port models (the sprite-attribute overrun and the byte
    // below high memory) are recorded there rather than spelled here.
    //
    // The same reset returns the cable to boot (LinkState): nothing staged or queued, and the serial
    // interrupt enabled, which is the startup's own interrupt-enable write (:369-370). A soft reset
    // comes through here too, so a copy that turned the interrupt off for one-player play has it back.
    game.reset();

    clearFirstBackgroundMap(game.display);

    // The sound driver's startup: the hardware writes at :301-306, the work-RAM clear at :311-317, and
    // the InitAudio call at :367. All three are the driver's own startup routine here
    // (src/vm/audio_boot.asm), which the frame's sound step asks to be run again.
    //
    // Not the plain initialization the game asks for elsewhere. That entry leaves the driver's
    // pause-tune timer latched, and a driver with that byte set never reaches its sound routines
    // again — every effect and the music stop for good. The work-RAM clear is what the original clears
    // it with, and only the whole startup performs one.
    //
    // It arrives a frame later than the original's inline call, and contract §12 argues why nothing
    // can observe that.
    game.audioCues.driverRestartRequested = true;

    // What the boot leaves behind (:371-376). The two selections double as cursor positions and sprite
    // numbers on the screens that read them, which is why they carry these byte values.
    game.flow.gameType  = GameType::TYPE_A;      // :371-372, $37
    game.flow.musicType = MusicType::MUSIC_A;    // :373-374, $1C
    game.flow.gameState = GameState::INIT_COPYRIGHT;  // :375-376, $24
}

void softReset(GameContext& game) {
    // The one difference between the two entry points. The cold entry clears the work-RAM bank holding
    // the cartridge's two tables (:265-274) and .softReset enters below it, so those tables survive a
    // reset where the rest of the game state does not. Type C's table is the port's own and keeps the
    // same company: a reset that wiped it while sparing the other two would be arbitrary.
    //
    // Saved by member, never by structure: HighScoreState's four high-memory bytes are inside the
    // clear at :347-352, which this path DOES run, so they return to boot with everything else. See the
    // note on this function's declaration.
    auto typeA = game.highScores.typeA;
    auto typeB = game.highScores.typeB;
    auto typeC = game.highScores.typeC;

    // The heart top-score tables outlive a reset the same way, for the same reason: they are the
    // player's scores, kept by the same chord that keeps the cartridge ones.
    auto typeAHeart = game.highScores.typeAHeart;
    auto typeBHeart = game.highScores.typeBHeart;
    auto typeCHeart = game.highScores.typeCHeart;

    // The statistics keep the same company for the same reason: they outlive a launch, so a reset
    // that emptied them would lose a player's history to a button chord. The whole struct is kept,
    // the session's own timing included - a zeroed stamp would make the next reading measure from
    // the clock's origin rather than from this session. The heart and two-player tables are inside it,
    // so they ride along with no extra handling. So does an open two-player match block; the host
    // closes it as abandoned before it calls this.
    auto stats = game.stats;

    // The unlocked achievements keep the same company for the same reason: they are the player's, they
    // outlive a launch, and a reset that emptied them would let the next round-end write destroy the
    // file. Only the records are kept - the round block returns to boot with everything else, which is
    // correct, because a reset ends any round in progress.
    auto achievements = game.achievements.unlocked;

    // The two-player game's rules are the host's for as long as the two copies are linked, and a link
    // outlasts a reset. Either copy can start the next match, and the one that does sends its rules to
    // the other, so a joiner that reset and started first would otherwise turn the host's off.
    const bool      linked = game.link.linked;
    const GameRules rules  = linked ? game.flow.twoPlayerRules : GameRules{};

    // So is the other player's profile. It crosses once, as two copies pair, and a reset does not part them.
    const auto opponentProfile = linked ? game.link.opponentProfile : std::nullopt;
    const bool opponentIcon    = linked && game.link.opponentIconPending;

    coldBoot(game);

    game.highScores.typeA = typeA;
    game.highScores.typeB = typeB;
    game.highScores.typeC = typeC;
    game.highScores.typeAHeart = typeAHeart;
    game.highScores.typeBHeart = typeBHeart;
    game.highScores.typeCHeart = typeCHeart;
    game.stats                 = stats;
    game.achievements.unlocked = achievements;
    game.flow.twoPlayerRules   = rules;

    game.link.opponentProfile     = opponentProfile;
    game.link.opponentIconPending = opponentIcon;
}

void bootGame(GameContext& game, retropp::SaveStore& saves) {
    coldBoot(game);
    loadTopScores(saves, game.highScores);
    loadStats(saves, game.stats);
    // The heart documents load beside the cartridge ones. Each loader sets the store's version to its
    // own immediately before its read, so reading these after the two above is safe (an absent
    // document is ordinary until the first heart round is recorded).
    loadTopScoresHeart(saves, game.highScores);
    loadStatsHeart(saves, game.stats);
    // The two-player tables load after the heart ones, by the same rule (an absent document is
    // ordinary until the first two-player round is recorded).
    loadStatsTwoPlayer(saves, game.stats);
    // The achievements document loads beside the others; its loader sets the store's version to its
    // own immediately before its read, so reading it after the five above is safe (an absent document
    // is ordinary until the first achievement is earned).
    loadAchievements(saves, game.achievements);
}

}  // namespace kirpich::systems
