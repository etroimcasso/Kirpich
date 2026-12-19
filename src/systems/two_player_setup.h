#pragma once

// The two-player setup: every screen from both copies leaving the title screen to the first piece of a
// round. Each is one game state, so these are free functions on GameContext like the one-player menus
// and round init (systems/menu_screens.h, systems/gameplay.h), and none of them touches the link: they
// read and write MultiplayerState's transfer flag and buffers exactly as the original's handlers do,
// and the cable (systems/serial_link.h, systems/link_transport.h) carries the bytes. The round itself
// is systems/two_player_round.h, and the end of the round and the match is
// systems/two_player_victory.h.
//
// The flow, with the master on one copy and the slave on the other:
//
//   INIT_2P_MUSIC_SELECTION  the config screen's music box, the game-type cursor hidden
//   SELECT_2P_MUSIC          the master picks the music; the slave follows it; the master confirms
//   INIT_2P_DIFFICULTY       the master draws the round's 256 pieces; both lay the height screen
//   SELECT_2P_HEIGHT         each side picks its own starting height and sees the other's; the
//                            master's Start begins the round
//   GET_READY                the countdown, `get ready` 3, 2 and 1 and then `go!`, half a second each; then
//                            the
//                            master lays its starting garbage (render/screens/get_ready/get_ready.h)
//   INIT_2P_GAME             the round's screen, panel and pieces, at level 1 and thirty lines, and
//                            the master's heart rule for the round, which goes to the slave
//   INIT_2P_GAME_2           the master sends its starting garbage and its piece list; at its end
//                            both sides start recording the round
//   PREPARE_GARBAGE          the field is revealed; both sides meet at a barrier; the round starts
//
// A rematch takes a shorter path. The difficulty init lays its brick row and then goes straight to the
// countdown: no height screen, no face pair, no music call and no tally clear, and when the countdown ends
// the copy passes through the round init in the same tick. The next round therefore starts after the
// countdown with the last round's heights and music, and with a fresh piece list.
//
// The exact protocol - each code, the one-transfer lag, the barriers - is in
// docs/contracts/serial-multiplayer-state.md; the guide is docs/engine/two-player.md.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

#include "data/music.h"            // MusicId
#include "state/player_profile.h"  // PlayerProfile
#include "systems/game_context.h"
#include "systems/gameplay.h"        // SoftResetHook
#include "systems/link_transport.h"  // BoardFrame, PieceListFrame, RulesFrame
#include "systems/stats.h"           // NowNanos

namespace kirpich::systems {

class GameStateDispatcher;

// The song the sound driver is playing now, or nothing when it plays none.
using MusicQuery = std::function<std::optional<MusicId>()>;

// What two-player play needs from systems outside it. The host passes the same ones the one-player
// round uses.
struct TwoPlayerWiring {
    // The piece randomizer's byte source, which the master's piece list is drawn from.
    std::function<std::uint8_t()> draw;

    // The garbage fill's per-cell pick, which lays the master's starting garbage.
    std::function<std::uint8_t()> garbageFold;

    // The clock a two-player round is timed against. Unset, every round is recorded at a length of
    // zero; everything else about it is still counted.
    NowNanos now{};

    // The song the driver is playing, for the danger-music law (systems/two_player_round.h). Unset, it
    // answers no song.
    MusicQuery currentMusic{};

    // The Start+Select+B+A chord, as the one-player frame has it.
    SoftResetHook softReset{};

    // This player's profile, read for their username and whether they have an icon of their own; it must
    // outlive the handlers. Unset, this side is MARIO or LUIGI, with the face.
    const PlayerProfile* profile = nullptr;
};

// ── State handlers ──────────────────────────────────────────────────────────────────────────────────

// GameState_2A (tetris.asm:880-904) — lay the music screen: the config screen's body with the
// game-type cursor hidden, the protocol at ACKNOWLEDGE, the shift register and the transmit byte
// zeroed, the received-garbage pipeline and the wipe cleared, and the sound driver reinitialized.
// No send is requested here: the first one comes from the music screen's first frame, which still sees
// the handshake's completed transfer.
void initTwoPlayerMusicSelection(GameContext& game);

// GameState_2B (tetris.asm:906-981) — the music screen. The master moves the music cursor and, on
// each completed transfer, sends its music byte, or kSerialMusicChosen once A or Start is pressed; the
// next completed transfer after that leaves for the difficulty screen. The slave answers every
// transfer with kSerialMusicAck, follows a music byte that differs from its own, and leaves on
// kSerialMusicChosen.
//
// The slave's first transfer reads whatever its receive byte held, which takes the music for one
// exchange to a byte outside the four choices; the music cursor and the music cue ignore such a byte,
// and the master's next byte corrects it.
void selectTwoPlayerMusic(GameContext& game);

// GameState_16 (tetris.asm:989-1056) — lay the height screen. The master draws three warm-up pieces
// and then the round's 256 into the piece list; both load the difficulty backdrop, empty the field,
// request a send, clear the protocol bytes and build the attack row of ten bricks.
//
// A rematch (subsequentRound) stops there and goes to the countdown, after which the master lays its garbage
// and both run the round init (beginRoundAfterCountdown). A first round goes on: the two players' names on the plates and in the
// title (systems/two_player_names.h), the music, a face for each side with no icon of its own, both height
// cursors, the tallies cleared, and the height screen. A side that has an icon gets no face objects; the
// frame draws its icon there (render/two_player_names.h).
void initTwoPlayerDifficulty(GameContext& game, const TwoPlayerWiring& wiring);

// GameState_17 (tetris.asm:1073-1196) — the height screen. Each side walks its own cursor over the two
// rows of three heights and sends its height on every completed transfer; the master's own height is
// marioStartHeight and the slave's luigiStartHeight, and each side takes the other's from the wire.
// The master's Start sends kSerialStartGame, and the transfer that carries it takes both to the countdown
// before the round.
void selectTwoPlayerHeight(GameContext& game);

// GameState_18 (tetris.asm:1217-1289) — lay the round: the piece slots from their templates, the
// score and the line-clear list cleared, the two-player backdrop in both maps with the pause message in
// the second, thirty lines, level 1, this side's face and starting height, Type B. The protocol goes to
// RECEIVE for the transfer that follows. The face is written only when `profile`, this player's, has no
// icon of its own, or is null; otherwise the frame draws the icon in its place.
//
// The master also sets the round's heart rule (GameFlowState::twoPlayerHeart) from its own heart
// setting and asks for it to be sent with the game's rules (GameFlowState::twoPlayerRules), through
// LinkState::sendRules; the slave keeps its own values until they arrive (onRulesArrived). Both take the
// round's gravity from the heart rule.
void initTwoPlayerRound(GameContext& game, const PlayerProfile* profile = nullptr);

// GameState_19 (tetris.asm:1299-1551) — the bulk transfer, one step per tick (LinkState::bulk): a
// sync, the master's ten rows of garbage, a sync, the master's piece list, and a closing sync. Each side
// places the garbage by its own starting height. When the last sync crosses, the floor row is restored,
// the first two pieces go into the piece slots, both sides start recording the round
// (beginTwoPlayerRound, timed by `now`), and both go to PREPARE_GARBAGE.
void twoPlayerBulkTransfer(GameContext& game, const NowNanos& now = {});

// GameState_1C (tetris.asm:1609-1667) — while the field is revealed, build the height gauge and punch
// the attack row's hole (at the wipe's fifth step), then wait for both sides at the round-start barrier
// and start the round.
void prepareTwoPlayerRound(GameContext& game);

// The countdown has ended (render/screens/get_ready/get_ready.h): the master lays its starting garbage, then a
// first round goes to INIT_2P_GAME, and a rematch runs the round init (initTwoPlayerRound) in this same tick.
void beginRoundAfterCountdown(GameContext& game, const TwoPlayerWiring& wiring);

// ── The bulk transfer's two messages ────────────────────────────────────────────────────────────────

// The master's starting garbage as it goes out: board rows 8-17, columns 2-11, top row first.
[[nodiscard]] BoardFrame roundStartBlock(const GameContext& game);

// The piece list as it goes out: each entry's piece byte, in play order.
[[nodiscard]] PieceListFrame pieceListFrame(const GameContext& game);

// The block has arrived on the slave. Placed by luigiStartHeight: its ten rows land on board rows
// 18 - 2 * height to 27 - 2 * height, and rows 8 to 17 - 2 * height are emptied, so 2 * height rows of
// it show above the floor and the rest wait below it. Ignored anywhere but the transfer's BOARD step.
void onBoardArrived(GameContext& game, const BoardFrame& frame);

// The piece list has arrived on the slave and becomes its own. Ignored anywhere but the transfer's
// LIST step.
void onPieceListArrived(GameContext& game, const PieceListFrame& frame);

// The round's rules have arrived on the slave: the heart rule and the game's rules become the slave's
// own, a wins of zero read as kWinsLow, and the gravity is taken from the heart rule again as the round init took it - nothing has moved
// yet, so the change cannot be seen. Ignored on the master.
void onRulesArrived(GameContext& game, const RulesFrame& frame);

// Which of the attack row's ten cells is its hole, from the last entry of the piece list: the byte is
// counted down to zero across the ten cells, wrapping every ten, and the hole is where the count ends
// (tetris.asm:1651-1661). A byte of 1 is column 0, 10 is column 9, and 0 counts 256.
[[nodiscard]] std::size_t attackRowHoleColumn(std::uint8_t pieceByte);

// ── Installer ───────────────────────────────────────────────────────────────────────────────────────

// Install the seven handlers above into their dispatch slots ($2A, $2B, $16, $17, $18, $19, $1C), and the
// countdown into GET_READY (installGetReady).
void installTwoPlayerSetupHandlers(GameStateDispatcher& dispatcher, TwoPlayerWiring wiring);

}  // namespace kirpich::systems
