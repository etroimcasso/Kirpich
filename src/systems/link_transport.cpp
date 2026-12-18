#include "systems/link_transport.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <utility>

#include "state/link_state.h"
#include "systems/opponent_field.h"    // fieldCrossesThisTick, fieldFrame, onFieldArrived, forgetOldOpponentField
#include "systems/serial_link.h"       // onClockArrived, onShiftArrived
#include "systems/text_field.h"        // textFieldValue
#include "systems/two_player_round.h"  // onPauseArrived
#include "systems/two_player_setup.h"  // onBoardArrived, onPieceListArrived, onRulesArrived, roundStartBlock, pieceListFrame

namespace kirpich::systems {

namespace net = retropp::net;

namespace {

// A send answers Undeclared only when the message or its struct is not the map's - a mistake in this
// file, never a condition of the network. WouldBlock and Closed are the network's, and a tick that
// meets either sends nothing more of that message.
void expectDeclared([[maybe_unused]] net::Status status) {
    assert(status != net::Status::Undeclared && "a link message is missing from linkMessages()");
}

constexpr char lowered(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

// A password as it compares: up to its last character that is neither a space nor a zero.
std::string_view trimmed(std::string_view text) noexcept {
    const std::size_t end = text.find_last_not_of(std::string_view(" \0", 2));
    return end == std::string_view::npos ? std::string_view{} : text.substr(0, end + 1);
}

bool samePassword(std::string_view a, std::string_view b) noexcept {
    a = trimmed(a);
    b = trimmed(b);
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](char x, char y) { return lowered(x) == lowered(y); });
}

ConnectStatus refusalStatus(std::uint8_t reason) noexcept {
    switch (reason) {
        case kRefusedPassword: return ConnectStatus::REFUSED_PASSWORD;
        case kRefusedVersion:  return ConnectStatus::REFUSED_VERSION;
        case kRefusedBusy:     return ConnectStatus::REFUSED_BUSY;
        case kRefusedDeclined: return ConnectStatus::DECLINED;
        default:               return ConnectStatus::NO_ANSWER;
    }
}

}  // namespace

net::MessageMap linkMessages() {
    return net::MessageMap{
        {LinkMessage::CLOCK, net::wire(&ClockFrame::byte)},
        {LinkMessage::SHIFT, net::wire(&ShiftFrame::byte)},
        {LinkMessage::BOARD, net::wire(&BoardFrame::cells)},
        {LinkMessage::PIECE_LIST, net::wire(&PieceListFrame::pieces)},
        {LinkMessage::RULES, net::wire(&RulesFrame::heart, &RulesFrame::ghost, &RulesFrame::wins)},
        {LinkMessage::LEFT, net::wire(&LeftFrame::reason)},
        {LinkMessage::HELLO, net::wire(&HelloFrame::password, &HelloFrame::version)},
        {LinkMessage::WELCOME, net::wire(&WelcomeFrame::version, &WelcomeFrame::ghost, &WelcomeFrame::wins)},
        {LinkMessage::REFUSED, net::wire(&RefusedFrame::reason)},
        {LinkMessage::FIELD, net::wire(&FieldFrame::cells, &FieldFrame::pieceY, &FieldFrame::pieceX,
                                       &FieldFrame::pieceTile, &FieldFrame::pieceXflip)},
        {LinkMessage::PAUSE, net::wire(&PauseFrame::held)},
        {LinkMessage::CONFIRM, net::wire(&ConfirmFrame::accepted)},
        {LinkMessage::PROFILE,
         net::wire(&ProfileFrame::name, &ProfileFrame::iconEdited, &ProfileFrame::icon,
                   &ProfileFrame::score, &ProfileFrame::achievements, &ProfileFrame::playSeconds,
                   &ProfileFrame::onePlayerRounds, &ProfileFrame::onePlayerScore, &ProfileFrame::onePlayerLines,
                   &ProfileFrame::onePlayerTetrises, &ProfileFrame::matches, &ProfileFrame::matchesWon,
                   &ProfileFrame::matchesLost, &ProfileFrame::twoPlayerRounds, &ProfileFrame::singlePlayerShown)},
    };
}

ProfileFrame profileFrame(const LinkedProfile& profile) noexcept {
    ProfileFrame frame{
        .iconEdited   = profile.iconEdited,
        .icon         = packIcon(profile.icon),
        .score        = profile.figures.score,
        .achievements = static_cast<std::uint16_t>(std::min<std::size_t>(
            profile.figures.achievements, std::numeric_limits<std::uint16_t>::max())),
        .playSeconds  = profile.figures.playSeconds,
        .onePlayerRounds   = profile.figures.onePlayerRounds,
        .onePlayerScore    = profile.figures.onePlayerScore,
        .onePlayerLines    = profile.figures.onePlayerLines,
        .onePlayerTetrises = profile.figures.onePlayerTetrises,
        .matches           = profile.figures.matches,
        .matchesWon        = profile.figures.matchesWon,
        .matchesLost       = profile.figures.matchesLost,
        .twoPlayerRounds   = profile.figures.twoPlayerRounds,
        .singlePlayerShown = profile.singlePlayerShown,
    };
    frame.name.fill(' ');
    if (profile.name) {
        frame.name = *profile.name;
    }
    return frame;
}

LinkedProfile linkedProfileOf(const ProfileFrame& frame) noexcept {
    std::array<std::uint8_t, kUsernameLength> name{};
    std::transform(frame.name.begin(), frame.name.end(), name.begin(),
                   [](char c) { return static_cast<std::uint8_t>(c); });
    return {.name       = usernameFromBytes(name),
            .iconEdited = frame.iconEdited,
            .icon       = unpackIcon(frame.icon),
            .figures    = {.score             = frame.score,
                           .achievements      = frame.achievements,
                           .playSeconds       = frame.playSeconds,
                           .onePlayerRounds   = frame.onePlayerRounds,
                           .onePlayerScore    = frame.onePlayerScore,
                           .onePlayerLines    = frame.onePlayerLines,
                           .onePlayerTetrises = frame.onePlayerTetrises,
                           .matches           = frame.matches,
                           .matchesWon        = frame.matchesWon,
                           .matchesLost       = frame.matchesLost,
                           .twoPlayerRounds   = frame.twoPlayerRounds},
            .singlePlayerShown = frame.singlePlayerShown};
}

std::optional<std::uint8_t> pairingRefusal(const HelloFrame& hello, bool hostKeyed,
                                           std::string_view hostPassword, bool busy) noexcept {
    if (hello.version != kLinkWireVersion) {
        return kRefusedVersion;
    }
    if (busy) {
        return kRefusedBusy;
    }
    if (hostKeyed &&
        !samePassword(std::string_view(hello.password.data(), hello.password.size()), hostPassword)) {
        return kRefusedPassword;
    }
    return std::nullopt;
}

LinkTransport::LinkTransport(LinkNoticeWiring wiring, OwnProfile ownProfile)
    : wiring_(std::move(wiring)), ownProfile_(std::move(ownProfile)) {
    reopen();
}

net::Status LinkTransport::openInProcess(std::string_view pair, bool asDialer, bool paired,
                                         std::string_view password) {
    const net::Joined joined = link_->open(net::InProcess{.pair = std::string{pair}});
    if (joined.status != net::Status::Ok) {
        return joined.status;
    }
    dialed_ = asDialer;
    if (paired) {
        accepted_ = true;
        agreed_   = true;
        peer_     = joined.peer;
    } else if (asDialer) {
        pending_ = joined.peer;
        sendHello(password);
    } else {
        hosting_ = true;
    }
    return joined.status;
}

std::optional<std::uint16_t> LinkTransport::host(std::uint16_t port) {
    const net::Taken taken = link_->listen({.port = port});
    if (taken.status != net::Status::Ok) {
        return std::nullopt;
    }
    hosting_ = true;
    port_    = taken.port;
    return taken.port;
}

net::Status LinkTransport::dial(std::string_view hostName, std::uint16_t port,
                                std::string_view password) {
    const net::Joined joined =
        link_->open(net::Tcp{.host = std::string{hostName}, .port = port, .timeout = kDialTimeout});
    if (joined.status == net::Status::Ok) {
        dialed_  = true;
        pending_ = joined.peer;
        sendHello(password);
    }
    return joined.status;
}

void LinkTransport::reopen() {
    link_.reset();
    link_.emplace();
    link_->messages(linkMessages());
    hosting_      = false;
    dialed_       = false;
    accepted_     = false;
    agreed_       = false;
    wasConnected_ = false;
    peer_         = -1;
    pending_      = -1;
    knocking_     = -1;
    port_         = 0;
    refused_.clear();
}

void LinkTransport::hangUp(GameContext& game) {
    reopen();
    game.link.linked = false;
}

void LinkTransport::sendHello(std::string_view password) {
    HelloFrame hello;
    hello.password.fill(' ');
    std::copy_n(password.begin(), std::min(password.size(), hello.password.size()),
                hello.password.begin());
    expectDeclared(link_->peer(pending_).send(LinkMessage::HELLO, hello));
    sendProfile(pending_);
}

void LinkTransport::sendProfile(int peer) {
    const LinkedProfile own = ownProfile_ ? ownProfile_() : LinkedProfile{};
    expectDeclared(link_->peer(peer).send(LinkMessage::PROFILE, profileFrame(own)));
}

void LinkTransport::takeProfile(GameContext& game, const ProfileFrame& frame) {
    game.link.opponentProfile     = linkedProfileOf(frame);
    game.link.opponentIconPending = frame.iconEdited;
}

void LinkTransport::approve(GameContext& game) {
    if (knocking_ < 0) {
        return;
    }
    net::Peer joiner = link_->peer(knocking_);
    if (!joiner.connected()) {
        return;  // gone since the last drain; the next one lets it go
    }
    expectDeclared(
        joiner.send(LinkMessage::WELCOME, WelcomeFrame{.ghost = game.flow.twoPlayerRules.ghost,
                                                       .wins  = game.flow.twoPlayerRules.wins}));
    accepted_     = true;
    wasConnected_ = true;  // so a joiner that goes before the next drain is read as gone by it
    peer_         = knocking_;
    knocking_     = -1;
}

void LinkTransport::decline() {
    if (knocking_ < 0) {
        return;
    }
    refuse(knocking_, kRefusedDeclined);
    knocking_ = -1;
}

void LinkTransport::confirm() {
    if (!accepted_ || !link_->peer(peer_).connected()) {
        return;
    }
    expectDeclared(link_->peer(peer_).send(LinkMessage::CONFIRM, ConfirmFrame{}));
    agreed_ = true;
}

// A host listens on after its joiner has gone, so a HELLO can arrive while its player is on a screen
// where nothing would show the joiner asking.
bool LinkTransport::hostBusy(const GameContext& game) const noexcept {
    return accepted_ || knocking_ >= 0 || game.flow.gameState != GameState::HOST_WAITING;
}

void LinkTransport::refuse(int peer, std::uint8_t reason) {
    expectDeclared(link_->peer(peer).send(LinkMessage::REFUSED, RefusedFrame{.reason = reason}));
    refused_.push_back(Refused{.peer = peer});
}

// A refused joiner hangs up when it reads why. One that has not by the end of its drains is hung up on.
void LinkTransport::dropRefused() {
    std::erase_if(refused_, [this](Refused& joiner) {
        net::Peer peer = link_->peer(joiner.peer);
        if (peer.connected() && --joiner.drainsLeft > 0) {
            return false;
        }
        peer.close();
        return true;
    });
}

void LinkTransport::pairAsHost(GameContext& game) {
    dropRefused();

    const std::span<const net::Arrived<HelloFrame>> hellos =
        link_->arrived<HelloFrame>(LinkMessage::HELLO);
    for (const net::Arrived<HelloFrame>& hello : hellos) {
        net::Peer from = link_->peer(hello.peer);
        if (!from.connected() || hello.peer == knocking_ || (accepted_ && hello.peer == peer_)) {
            continue;
        }
        const std::optional<std::uint8_t> refusal =
            pairingRefusal(hello.value, game.connect.hostKeyed,
                           textFieldValue(game.connect.password), hostBusy(game));
        if (!refusal) {
            // The joiner's waiting screen shows who it is waiting on, so the host's profile goes now
            // rather than with the WELCOME.
            knocking_ = hello.peer;
            sendProfile(knocking_);
            continue;
        }
        refuse(hello.peer, *refusal);
    }

    // The joiner's profile is sent behind its HELLO, so it is here by now or a drain later. The host's
    // player is asked only once it is, with the profile to show.
    const std::span<const net::Arrived<ProfileFrame>> profiles =
        link_->arrived<ProfileFrame>(LinkMessage::PROFILE);
    for (const net::Arrived<ProfileFrame>& profile : profiles) {
        if (profile.peer != knocking_) {
            continue;
        }
        takeProfile(game, profile.value);
        game.connect.joinerName     = addressPlaces(link_->peer(knocking_).address().host);
        game.connect.joinerKnocking = true;
    }

    if (knocking_ >= 0 && !link_->peer(knocking_).connected()) {
        knocking_                   = -1;
        game.connect.joinerKnocking = false;
    }
}

void LinkTransport::pairAsJoiner(GameContext& game) {
    if (accepted_ || pending_ < 0) {
        return;
    }
    net::Peer host = link_->peer(pending_);
    const std::span<const net::Arrived<ProfileFrame>> profiles =
        host.arrived<ProfileFrame>(LinkMessage::PROFILE);
    if (!profiles.empty()) {
        takeProfile(game, profiles.front().value);
    }
    const std::span<const net::Arrived<WelcomeFrame>> welcomes =
        host.arrived<WelcomeFrame>(LinkMessage::WELCOME);
    if (!welcomes.empty()) {
        game.flow.twoPlayerRules.ghost = welcomes.front().value.ghost;
        game.flow.twoPlayerRules.wins  = std::max(welcomes.front().value.wins, kWinsLow);

        accepted_ = true;
        peer_     = pending_;
        pending_  = -1;
        return;
    }
    const std::span<const net::Arrived<RefusedFrame>> refusals =
        host.arrived<RefusedFrame>(LinkMessage::REFUSED);
    if (!refusals.empty()) {
        game.connect.status = refusalStatus(refusals.front().value.reason);
        reopen();
        return;
    }
    if (!host.connected()) {
        game.connect.status = ConnectStatus::NO_ANSWER;
        reopen();
    }
}

void LinkTransport::drain(GameContext& game) {
    if (hosting_) {
        pairAsHost(game);
    } else if (dialed_) {
        pairAsJoiner(game);
    }

    // Nobody is on the other end: a declined or departed joiner, a link given up or one that fell takes
    // its player's profile with it.
    if (!accepted_ && knocking_ < 0 && pending_ < 0) {
        game.link.opponentProfile.reset();
        game.link.opponentIconPending = false;
    }

    const bool connected = accepted_ && link_->peer(peer_).connected();
    game.link.linked     = connected;
    forgetOldOpponentField(game);

    if (accepted_) {
        applyArrivals(game);
    }

    // An accepted peer that was there at the last drain and is gone now has left - the other copy
    // closed, or the network between the two fell. Nothing is accepted from here, so a host takes the
    // next joiner that dials in. One that goes before both have accepted the game has left no game.
    if (wasConnected_ && !connected) {
        if (agreed_) {
            peerLeft(game, wiring_);
        }
        accepted_ = false;
        agreed_   = false;
        peer_     = -1;
    }
    wasConnected_ = connected;
}

void LinkTransport::applyArrivals(GameContext& game) {
    net::Peer from = link_->peer(peer_);

    // Each message is read on its own, so the nine reads are merged back into the order the peer sent
    // them: the interrupt has to see a clock and a reply in the order they crossed, and a block, a list
    // or the rules in its place between the syncs around it. The nine spans stay valid together because
    // each is a different message.
    const std::span<const net::Arrived<ClockFrame>> clocks =
        from.arrived<ClockFrame>(LinkMessage::CLOCK);
    const std::span<const net::Arrived<ShiftFrame>> shifts =
        from.arrived<ShiftFrame>(LinkMessage::SHIFT);
    const std::span<const net::Arrived<BoardFrame>> boards =
        from.arrived<BoardFrame>(LinkMessage::BOARD);
    const std::span<const net::Arrived<PieceListFrame>> lists =
        from.arrived<PieceListFrame>(LinkMessage::PIECE_LIST);
    const std::span<const net::Arrived<RulesFrame>> rules =
        from.arrived<RulesFrame>(LinkMessage::RULES);
    const std::span<const net::Arrived<LeftFrame>> lefts =
        from.arrived<LeftFrame>(LinkMessage::LEFT);
    const std::span<const net::Arrived<FieldFrame>> fields =
        from.arrived<FieldFrame>(LinkMessage::FIELD);
    const std::span<const net::Arrived<PauseFrame>> pauses =
        from.arrived<PauseFrame>(LinkMessage::PAUSE);
    const std::span<const net::Arrived<ConfirmFrame>> confirms =
        from.arrived<ConfirmFrame>(LinkMessage::CONFIRM);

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
    collect(fields, LinkMessage::FIELD);
    collect(pauses, LinkMessage::PAUSE);
    collect(confirms, LinkMessage::CONFIRM);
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
            case LinkMessage::FIELD:
                onFieldArrived(game, fields[arrival.index].value);
                break;
            case LinkMessage::PAUSE:
                onPauseArrived(game, pauses[arrival.index].value.held != 0);
                break;
            case LinkMessage::CONFIRM:
                agreed_                      = true;
                game.connect.joinerConfirmed = true;
                break;
            case LinkMessage::HELLO:
            case LinkMessage::WELCOME:
            case LinkMessage::REFUSED:
            case LinkMessage::PROFILE:
                break;  // the pairing's, read before anything the accepted peer sends
        }
    }
}

void LinkTransport::send(GameContext& game) {
    LinkState& state = game.link;

    if (accepted_) {
        net::Peer to = link_->peer(peer_);
        for (const LinkByte& byte : state.outgoing) {
            if (byte.kind == LinkByteKind::CLOCK) {
                expectDeclared(to.send(LinkMessage::CLOCK, ClockFrame{.byte = byte.byte}));
            } else {
                expectDeclared(to.send(LinkMessage::SHIFT, ShiftFrame{.byte = byte.byte}));
            }
        }
        if (state.sendBoard) {
            expectDeclared(to.send(LinkMessage::BOARD, roundStartBlock(game)));
        }
        if (state.sendList) {
            expectDeclared(to.send(LinkMessage::PIECE_LIST, pieceListFrame(game)));
        }
        if (state.sendRules) {
            expectDeclared(to.send(LinkMessage::RULES,
                                   RulesFrame{.heart = game.flow.twoPlayerHeart,
                                              .ghost = game.flow.twoPlayerRules.ghost,
                                              .wins  = game.flow.twoPlayerRules.wins}));
        }
        if (state.sendPause) {
            const net::Status sent = to.send(
                LinkMessage::PAUSE,
                PauseFrame{.held = static_cast<std::uint8_t>(state.pausedHere ? 1 : 0)});
            expectDeclared(sent);
            state.sendPause = sent == net::Status::WouldBlock;
        }
        if (fieldCrossesThisTick(game)) {
            expectDeclared(to.send(LinkMessage::FIELD, fieldFrame(game)));
        }
    }

    state.outgoing  = {};
    state.sendBoard = false;
    state.sendList  = false;
    state.sendRules = false;
}

void LinkTransport::announceLeaving() {
    if (!accepted_ || !link_->peer(peer_).connected()) {
        return;
    }
    expectDeclared(link_->peer(peer_).send(LinkMessage::LEFT, LeftFrame{.reason = kLeftByReset}));
}

bool LinkTransport::dialed() const noexcept { return dialed_; }

bool LinkTransport::accepted() const noexcept { return accepted_; }

std::uint16_t LinkTransport::listeningPort() const noexcept { return port_; }

}  // namespace kirpich::systems
