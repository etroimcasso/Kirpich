#pragma once

// The state of the link cable itself, which the original keeps in hardware registers and the port
// keeps here: whether the other copy is on the cable, the shift register's byte, whether the serial
// interrupt is enabled, the wait a master keeps for the handshake's answer, where the round start's
// bulk transfer stands, and the frames the protocol asks the link to carry this tick - the one-byte
// frames in order, and the three whole messages (the garbage block, the piece list and the round's
// heart rule) by flag. It also keeps what the two copies tell each other beside the protocol: who the
// other player is, which of them is holding the round paused, and the opponent's field as the other copy
// last sent it. It also declares the screen a room's watchers are sent (ScreenFrame). The bytes two Game Boys exchange through the cable are MultiplayerState's
// (state/multiplayer_state.h); this struct is the cable, not the conversation.
//
// `staged` is the serial shift register: the byte the OTHER side reads at the next transfer. Game code
// on the original writes it directly (SB) at a handful of sites and the slave's interrupt loads it from
// the transmit byte; see docs/contracts/serial-multiplayer-state.md and systems/serial_link.h for
// the lag that makes it a field of its own.
//
// Every member defaults to boot: no peer, the interrupt enabled, nothing staged, nothing waiting,
// nothing queued, nobody pausing, no opponent's profile and an empty opponent's field. reset() returns a
// live instance there; a whole-image reset of GameContext does the same.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include <kirpich/char_tile.h>

#include "data/bounded_vec.h"
#include "state/player_profile.h"       // LinkedProfile
#include "state/playing_field_state.h"  // kPlayingFieldRows, kPlayingFieldCols

namespace kirpich {

// The two one-byte messages a transfer is made of (systems/link_transport.h names them on the wire):
// a CLOCK is the byte a master shifts out, and a SHIFT is the byte the other side's register held,
// which goes back as the reply.
enum class LinkByteKind : std::uint8_t {
    CLOCK,
    SHIFT,
};

// One one-byte frame the protocol queued this tick, in the order it queued them.
struct LinkByte {
    LinkByteKind kind = LinkByteKind::CLOCK;
    std::uint8_t byte = 0;

    friend constexpr bool operator==(const LinkByte&, const LinkByte&) = default;
};

// Where the round start's bulk transfer stands (systems/two_player_setup.h, twoPlayerBulkTransfer).
enum class BulkStep : std::uint8_t {
    NONE,            // no bulk transfer is running
    SYNC_BOARD,      // the master clocks MASTER until it reads SLAVE; the slave stages SLAVE and waits for MASTER
    BOARD,           // the master sends the hundred-cell block; the slave waits for it
    SYNC_LIST,       // as SYNC_BOARD, before the piece list
    LIST,            // the master sends the 256-entry list; the slave waits for it
    SYNC_DONE,       // the master clocks kSerialBulkDone until it reads kSerialBulkDoneAck; the slave stages the ack
};

// The cells of one field, and the parts of one falling piece.
inline constexpr std::size_t kFieldCells =
    static_cast<std::size_t>(kPlayingFieldRows) * kPlayingFieldCols;
inline constexpr std::size_t kFieldPieceParts = 4;

// One side's field as the other side sees it: the eighteen rows of ten of its displayed map's field
// window, top row first, as the tile indices the map holds, and the falling piece's four objects as
// its object buffer holds them. Defaults to an empty field - every cell the space, which is not tile 0
// - and a piece with no part on the screen.
struct FieldFrame {
    std::array<std::uint8_t, kFieldCells> cells = [] {
        std::array<std::uint8_t, kFieldCells> empty{};
        empty.fill(static_cast<std::uint8_t>(CharTile::SPACE));
        return empty;
    }();
    std::array<std::uint8_t, kFieldPieceParts> pieceY{};
    std::array<std::uint8_t, kFieldPieceParts> pieceX{};
    std::array<std::uint8_t, kFieldPieceParts> pieceTile{};
    std::array<bool, kFieldPieceParts>         pieceXflip{};

    friend bool operator==(const FieldFrame&, const FieldFrame&) = default;
};

// The Game Boy's screen: the displayed map's top-left twenty columns of eighteen rows, and the forty objects of
// the object buffer.
inline constexpr std::size_t kScreenCols    = 20;
inline constexpr std::size_t kScreenRows    = 18;
inline constexpr std::size_t kScreenCells   = kScreenCols * kScreenRows;
inline constexpr std::size_t kScreenObjects = 40;

// A ScreenFrame's count while its copy is not counting down to a round.
inline constexpr std::uint8_t kNoCountdown = 0xFF;

// One copy's whole screen as a watcher draws it (systems/spectate.h): the displayed map's visible window, row
// by row from the top, as the tile indices the map holds; the forty entries of the object buffer, each one's
// place, tile and three flags; the tile set the display reads (a TileSheet); whether the two-player round's own
// screen is up, so the opponent's field stands beside it; and the countdown's number, 3, 2 or 1, while the copy
// counts down to a round, kNoCountdown otherwise. While `celebration` is set the screen is its copy's victory
// screen at a match's end, and the rest is what a watcher needs to draw over it what that copy draws: the
// copy's role (a SerialRole), its tally and the other side's (MultiplayerState::ourWins, theirWins), and the
// big winner's pose (the sprite in SpriteRendererState's kBigWinnerSlot). Defaults to a screen of spaces with
// every object at 0, 0 and no celebration.
struct ScreenFrame {
    std::array<std::uint8_t, kScreenCells> cells = [] {
        std::array<std::uint8_t, kScreenCells> empty{};
        empty.fill(static_cast<std::uint8_t>(CharTile::SPACE));
        return empty;
    }();
    std::array<std::uint8_t, kScreenObjects> objectY{};
    std::array<std::uint8_t, kScreenObjects> objectX{};
    std::array<std::uint8_t, kScreenObjects> objectTile{};
    std::array<bool, kScreenObjects>         objectXflip{};
    std::array<bool, kScreenObjects>         objectYflip{};
    std::array<bool, kScreenObjects>         objectPalette1{};
    std::uint8_t                             sheet         = 0;
    bool                                     roundOnScreen = false;
    std::uint8_t                             countdown     = kNoCountdown;
    bool                                     celebration   = false;
    std::uint8_t                             role          = 0;
    std::uint8_t                             ourWins       = 0;
    std::uint8_t                             theirWins     = 0;
    std::uint8_t                             winnerPose    = 0;

    friend bool operator==(const ScreenFrame&, const ScreenFrame&) = default;
};

struct LinkState {
    bool roomClosedByHost = false;  // the dropped-link notice is up because the room's host closed the room (systems/link_notice.h)
    bool linked = false;            // a peer is accepted and connected (systems/link_transport.h); the transport writes it each tick
    bool serialEnabled = true;      // the serial interrupt is enabled (rIE bit 3); the one-player config screen disables it, and boot and every frame with the two-player flag set enable it
    std::uint8_t staged = 0;        // the shift register: what the other side reads at the next transfer
    std::uint8_t handshakeWait = 0; // ticks a master still waits for the handshake's answer; 0 is not waiting
    BulkStep bulk = BulkStep::NONE;
    bool sendBoard = false;         // the master has reached BOARD this tick and the block goes out
    bool sendList = false;          // the master has reached LIST this tick and the list goes out
    bool sendRules = false;         // the master has laid a round this tick and the round's rules go out
    bool pausedHere = false;        // this copy is holding the round paused; only it can let go (systems/two_player_round.h)
    bool pausedThere = false;       // the other copy is, as it last said
    bool sendPause = false;         // pausedHere has changed, and the other copy has yet to be sent it
    BoundedVec<LinkByte, 4> outgoing{};  // the one-byte frames queued this tick, in order
    FieldFrame opponent{};          // the other side's field, as it last sent it this round (systems/opponent_field.h)

    // The other player's profile: set by the transport while a joiner is held or the host that holds this
    // copy has sent its own, kept for as long as the two are linked, and cleared when nobody is held,
    // dialed or accepted.
    std::optional<LinkedProfile> opponentProfile{};

    // A profile with an icon of the player's own has arrived and the icon is not uploaded yet. The host
    // program uploads it and clears this.
    bool opponentIconPending = false;

    void reset() { *this = LinkState{}; }

    friend bool operator==(const LinkState&, const LinkState&) = default;
};

}  // namespace kirpich
