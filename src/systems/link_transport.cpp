#include "systems/link_transport.h"

#include <algorithm>
#include <cassert>
#include <span>
#include <string>

#include "state/link_state.h"
#include "systems/serial_link.h"       // onClockArrived, onShiftArrived
#include "systems/two_player_setup.h"  // onBoardArrived, onPieceListArrived, onRulesArrived, roundStartBlock, pieceListFrame

namespace kirpich::systems {

namespace net = retropp::net;

namespace {

// The only peer a two-player link has.
constexpr int kPeer = 0;

// A send answers Undeclared only when the message or its struct is not the map's - a mistake in this
// file, never a condition of the network. WouldBlock and Closed are the network's, and a tick that
// meets either sends nothing more of that message.
void expectDeclared([[maybe_unused]] net::Status status) {
    assert(status != net::Status::Undeclared && "a link message is missing from linkMessages()");
}

}  // namespace

net::MessageMap linkMessages() {
    return net::MessageMap{
        {LinkMessage::CLOCK, net::wire(&ClockFrame::byte)},
        {LinkMessage::SHIFT, net::wire(&ShiftFrame::byte)},
        {LinkMessage::BOARD, net::wire(&BoardFrame::cells)},
        {LinkMessage::PIECE_LIST, net::wire(&PieceListFrame::pieces)},
        {LinkMessage::RULES, net::wire(&RulesFrame::heart)},
        {LinkMessage::LEFT, net::wire(&LeftFrame::reason)},
    };
}

LinkTransport::LinkTransport(LinkNoticeWiring wiring) : wiring_(std::move(wiring)) {
    link_.emplace();
    link_->messages(linkMessages());
}

net::Status LinkTransport::openInProcess(std::string_view pair, bool asDialer) {
    const net::Joined joined = link_->open(net::InProcess{.pair = std::string{pair}});
    if (joined.status == net::Status::Ok) {
        dialed_ = asDialer;
    }
    return joined.status;
}

void LinkTransport::drain(GameContext& game) {
    const bool connected = link_->peer(kPeer).connected();
    game.link.linked     = connected;

    // Each message is read on its own, so the six reads are merged back into the order the peer sent
    // them: the interrupt has to see a clock and a reply in the order they crossed, and a block, a list
    // or the rules in its place between the syncs around it. The six spans stay valid together because
    // each is a different message.
    const std::span<const net::Arrived<ClockFrame>> clocks =
        link_->arrived<ClockFrame>(LinkMessage::CLOCK);
    const std::span<const net::Arrived<ShiftFrame>> shifts =
        link_->arrived<ShiftFrame>(LinkMessage::SHIFT);
    const std::span<const net::Arrived<BoardFrame>> boards =
        link_->arrived<BoardFrame>(LinkMessage::BOARD);
    const std::span<const net::Arrived<PieceListFrame>> lists =
        link_->arrived<PieceListFrame>(LinkMessage::PIECE_LIST);
    const std::span<const net::Arrived<RulesFrame>> rules =
        link_->arrived<RulesFrame>(LinkMessage::RULES);
    const std::span<const net::Arrived<LeftFrame>> lefts =
        link_->arrived<LeftFrame>(LinkMessage::LEFT);

    arrivals_.clear();
    const auto collect = [this](const auto& span, LinkMessage message) {
        for (std::size_t i = 0; i < span.size(); ++i) {
            arrivals_.push_back(Arrival{.sequence = span[i].sequence, .message = message, .index = i});
        }
    };
    collect(clocks, LinkMessage::CLOCK);
    collect(shifts, LinkMessage::SHIFT);
    collect(boards, LinkMessage::BOARD);
    collect(lists, LinkMessage::PIECE_LIST);
    collect(rules, LinkMessage::RULES);
    collect(lefts, LinkMessage::LEFT);
    std::sort(arrivals_.begin(), arrivals_.end(),
              [](const Arrival& a, const Arrival& b) { return a.sequence < b.sequence; });

    for (const Arrival& arrival : arrivals_) {
        switch (arrival.message) {
            case LinkMessage::CLOCK:
                onClockArrived(game, clocks[arrival.index].value.byte, dialed_);
                break;
            case LinkMessage::SHIFT:
                onShiftArrived(game, shifts[arrival.index].value.byte);
                break;
            case LinkMessage::BOARD:
                onBoardArrived(game, boards[arrival.index].value);
                break;
            case LinkMessage::PIECE_LIST:
                onPieceListArrived(game, lists[arrival.index].value);
                break;
            case LinkMessage::RULES:
                onRulesArrived(game, rules[arrival.index].value);
                break;
            case LinkMessage::LEFT:
                peerLeft(game, wiring_);
                break;
        }
    }

    // A peer that was there at the last drain and is gone now has left - the other copy closed, or
    // the network between the two fell.
    if (wasConnected_ && !connected) {
        peerLeft(game, wiring_);
    }
    wasConnected_ = connected;
}

void LinkTransport::send(GameContext& game) {
    LinkState& state = game.link;

    for (const LinkByte& byte : state.outgoing) {
        if (byte.kind == LinkByteKind::CLOCK) {
            expectDeclared(link_->send(LinkMessage::CLOCK, ClockFrame{.byte = byte.byte}));
        } else {
            expectDeclared(link_->send(LinkMessage::SHIFT, ShiftFrame{.byte = byte.byte}));
        }
    }
    if (state.sendBoard) {
        expectDeclared(link_->send(LinkMessage::BOARD, roundStartBlock(game)));
    }
    if (state.sendList) {
        expectDeclared(link_->send(LinkMessage::PIECE_LIST, pieceListFrame(game)));
    }
    if (state.sendRules) {
        expectDeclared(link_->send(LinkMessage::RULES, RulesFrame{.heart = game.flow.twoPlayerHeart}));
    }

    state.outgoing  = {};
    state.sendBoard = false;
    state.sendList  = false;
    state.sendRules = false;
}

void LinkTransport::announceLeaving() {
    if (!link_->peer(kPeer).connected()) {
        return;
    }
    expectDeclared(link_->send(LinkMessage::LEFT, LeftFrame{.reason = kLeftByReset}));
}

bool LinkTransport::dialed() const noexcept { return dialed_; }

}  // namespace kirpich::systems
