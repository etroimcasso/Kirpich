#pragma once

// The cable, carried by the engine's link: the six messages the two-player protocol crosses between
// two copies of the game, and the adapter that moves them between a retropp::net::Link and the game's
// state.
//
// Two of the messages make up a transfer (systems/serial_link.h): a CLOCK is the byte a master shifts
// out, and a SHIFT is the byte the other side's shift register held, sent back as the reply. Two carry
// the round start's bulk transfer whole: BOARD is the master's ten rows of starting garbage, and
// PIECE_LIST is the 256 pieces both sides play. RULES carries the round's heart rule from the master,
// which sends it at the end of the tick that laid the round. LEFT says this copy is leaving the link
// though the connection stays up - its reset sends it. On the wire each is the engine's three-byte
// header and then its fields, so a CLOCK, SHIFT, RULES or LEFT is four bytes, a BOARD 103 and a
// PIECE_LIST 259.
//
// The other copy leaving reaches the game as peerLeft (systems/link_notice.h), called by drain when a
// LEFT arrives or when the connection to a peer that was connected falls.
//
// The host owns one LinkTransport and calls it twice a tick, around the frame's dispatch:
//
//     transport.drain(game);    // every arrival since the last tick, into the protocol
//     dispatcher.tick(game, held);
//     kirpich::systems::linkBeat(game);
//     transport.send(game);     // what the protocol queued this tick, to the peer
//
// The host's reset closure calls announceLeaving before it resets. Nothing else reads or writes the
// link: the state handlers see only MultiplayerState and LinkState.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "retropp/messages.h"
#include "systems/game_context.h"
#include "systems/link_notice.h"  // LinkNoticeWiring

namespace kirpich::systems {

// How many cells the round start's garbage block holds - ten rows of ten, top row first - and how many
// entries the shared piece list holds.
inline constexpr std::size_t kBoardBlockCells  = 100;
inline constexpr std::size_t kPieceListEntries = 256;

// The game's messages, as the engine's link names them.
enum class LinkMessage : std::uint8_t { CLOCK, SHIFT, BOARD, PIECE_LIST, RULES, LEFT };

// Why a copy is leaving the link. A reset is the one reason a copy announces.
inline constexpr std::uint8_t kLeftByReset = 1;

struct ClockFrame {
    std::uint8_t byte = 0;
};
struct ShiftFrame {
    std::uint8_t byte = 0;
};
struct BoardFrame {
    std::array<std::uint8_t, kBoardBlockCells> cells{};  // ten rows of ten, top row first
};
struct PieceListFrame {
    std::array<std::uint8_t, kPieceListEntries> pieces{};  // each entry's piece byte, in play order
};
struct RulesFrame {
    std::uint8_t heart = 0;  // the round's heart rule, GameFlowState::twoPlayerHeart
};
struct LeftFrame {
    std::uint8_t reason = 0;  // kLeftByReset
};

// The six messages and their wire formats, one row each.
[[nodiscard]] retropp::net::MessageMap linkMessages();

// One end of the link, and the copy's half of the conversation: what arrived goes into the protocol and
// what the protocol queued goes out. Holds the engine's Link, which is neither copied nor moved, so a
// LinkTransport is neither either.
class LinkTransport {
public:
    // A link that speaks linkMessages(), with nothing open. `wiring` is handed to peerLeft when the
    // other copy leaves.
    explicit LinkTransport(LinkNoticeWiring wiring = {});

    LinkTransport(const LinkTransport&)            = delete;
    LinkTransport& operator=(const LinkTransport&) = delete;

    // Open one end of the engine's named in-process pair. `asDialer` says which copy this is for the
    // tie-break serial_link.h describes: give exactly one of the two ends true. Answers what the
    // engine's open answered.
    [[nodiscard]] retropp::net::Status openInProcess(std::string_view pair, bool asDialer);

    // LinkState::linked is set from whether the peer is connected. Then every message that arrived
    // since the last call is applied in the order the peer sent them: a CLOCK to onClockArrived, a
    // SHIFT to onShiftArrived, a BOARD to onBoardArrived, a PIECE_LIST to onPieceListArrived, a RULES
    // to onRulesArrived and a LEFT to peerLeft. Last, a peer that was connected at the previous call
    // and is not now is read as having left, and peerLeft runs; the first call that sees a peer
    // connected is what arms this.
    void drain(GameContext& game);

    // Send what the protocol queued this tick - LinkState::outgoing in order, then the garbage block if
    // sendBoard is set, the piece list if sendList is and the heart rule if sendRules is - and clear
    // all four. A send the link refuses - no peer, or a peer whose outgoing bytes are full - sends
    // nothing.
    void send(GameContext& game);

    // Tell a connected peer that this copy is leaving the link, at once, outside the tick's queue. The
    // reset calls it before it resets, because the reset empties the queue. Does nothing with no peer
    // connected.
    void announceLeaving();

    // Whether this copy opened the link toward the other.
    [[nodiscard]] bool dialed() const noexcept;

private:
    // One message read this tick, by where it sits in what the peer sent.
    struct Arrival {
        std::uint64_t sequence = 0;
        LinkMessage   message  = LinkMessage::CLOCK;
        std::size_t   index    = 0;  // into that message's arrived span
    };

    std::optional<retropp::net::Link> link_;
    LinkNoticeWiring                  wiring_;
    bool                              dialed_       = false;
    bool                              wasConnected_ = false;  // the peer was connected at the last drain
    std::vector<Arrival>              arrivals_;  // reused tick to tick
};

}  // namespace kirpich::systems
