#include "systems/link_transport.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "state/link_state.h"
#include "systems/opponent_field.h"    // fieldCrossesThisTick, fieldFrame, onFieldArrived, forgetOldOpponentField
#include "systems/serial_link.h"       // onClockArrived, onShiftArrived
#include "systems/spectate.h"          // screenCrossesThisTick, screenFrame, onScreenArrived, setWatching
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
        case kRefusedFull:     return ConnectStatus::ROOM_FULL;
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
        {LinkMessage::WELCOME, net::wire(&WelcomeFrame::version, &WelcomeFrame::ghost, &WelcomeFrame::wins,
                                         &WelcomeFrame::kind, &WelcomeFrame::count, &WelcomeFrame::maxPlayers)},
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
        {LinkMessage::SEAT,
         net::wire(&SeatFrame::seat, &SeatFrame::name, &SeatFrame::iconEdited, &SeatFrame::icon, &SeatFrame::score,
                   &SeatFrame::achievements, &SeatFrame::playSeconds, &SeatFrame::onePlayerRounds,
                   &SeatFrame::onePlayerScore, &SeatFrame::onePlayerLines, &SeatFrame::onePlayerTetrises,
                   &SeatFrame::matches, &SeatFrame::matchesWon, &SeatFrame::matchesLost, &SeatFrame::twoPlayerRounds,
                   &SeatFrame::singlePlayerShown, &SeatFrame::seriesWins, &SeatFrame::seriesLosses,
                   &SeatFrame::eliminated)},
        {LinkMessage::SEAT_LEFT, net::wire(&SeatLeftFrame::seat)},
        {LinkMessage::ROOM,
         net::wire(&RoomFrame::ownSeat, &RoomFrame::maxPlayers, &RoomFrame::kind, &RoomFrame::standing,
                   &RoomFrame::games, &RoomFrame::gamesPlayed, &RoomFrame::phase, &RoomFrame::winner)},
        {LinkMessage::MATCH_START, net::wire(&MatchStartFrame::opponentSeat, &MatchStartFrame::clocks)},
        {LinkMessage::MATCH_END, net::wire(&MatchEndFrame::winner, &MatchEndFrame::loser, &MatchEndFrame::next)},
        {LinkMessage::DEPARTED, net::wire(&DepartedFrame::name)},
        {LinkMessage::OPPONENT_LEFT, net::wire(&OpponentLeftFrame::reason)},
        {LinkMessage::RESULT, net::wire(&ResultFrame::won)},
        {LinkMessage::SCREEN,
         net::wire(&ScreenFrame::cells, &ScreenFrame::objectY, &ScreenFrame::objectX, &ScreenFrame::objectTile,
                   &ScreenFrame::objectXflip, &ScreenFrame::objectYflip, &ScreenFrame::objectPalette1,
                   &ScreenFrame::sheet, &ScreenFrame::roundOnScreen, &ScreenFrame::countdown,
                   &ScreenFrame::celebration, &ScreenFrame::role, &ScreenFrame::ourWins, &ScreenFrame::theirWins,
                   &ScreenFrame::winnerPose)},
        {LinkMessage::REMOVED, net::wire(&RemovedFrame::reason)},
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

SeatFrame seatFrame(std::uint8_t seat, const LinkedProfile& profile, const RoomSeatStanding& standing) noexcept {
    const ProfileFrame p = profileFrame(profile);
    return SeatFrame{.seat              = seat,
                     .name              = p.name,
                     .iconEdited        = p.iconEdited,
                     .icon              = p.icon,
                     .score             = p.score,
                     .achievements      = p.achievements,
                     .playSeconds       = p.playSeconds,
                     .onePlayerRounds   = p.onePlayerRounds,
                     .onePlayerScore    = p.onePlayerScore,
                     .onePlayerLines    = p.onePlayerLines,
                     .onePlayerTetrises = p.onePlayerTetrises,
                     .matches           = p.matches,
                     .matchesWon        = p.matchesWon,
                     .matchesLost       = p.matchesLost,
                     .twoPlayerRounds   = p.twoPlayerRounds,
                     .singlePlayerShown = p.singlePlayerShown,
                     .seriesWins        = standing.seriesWins,
                     .seriesLosses      = standing.seriesLosses,
                     .eliminated        = standing.eliminated};
}

LinkedProfile linkedProfileOf(const SeatFrame& frame) noexcept {
    return linkedProfileOf(ProfileFrame{.name              = frame.name,
                                        .iconEdited        = frame.iconEdited,
                                        .icon              = frame.icon,
                                        .score             = frame.score,
                                        .achievements      = frame.achievements,
                                        .playSeconds       = frame.playSeconds,
                                        .onePlayerRounds   = frame.onePlayerRounds,
                                        .onePlayerScore    = frame.onePlayerScore,
                                        .onePlayerLines    = frame.onePlayerLines,
                                        .onePlayerTetrises = frame.onePlayerTetrises,
                                        .matches           = frame.matches,
                                        .matchesWon        = frame.matchesWon,
                                        .matchesLost       = frame.matchesLost,
                                        .twoPlayerRounds   = frame.twoPlayerRounds,
                                        .singlePlayerShown = frame.singlePlayerShown});
}

RoomSeatStanding standingOf(const SeatFrame& frame) noexcept {
    return RoomSeatStanding{
        .seriesWins = frame.seriesWins, .seriesLosses = frame.seriesLosses, .eliminated = frame.eliminated};
}

std::optional<std::uint8_t> pairingRefusal(const HelloFrame& hello, bool hostKeyed,
                                           std::string_view hostPassword, bool busy, bool full) noexcept {
    if (hello.version != kLinkWireVersion) {
        return kRefusedVersion;
    }
    if (busy) {
        return kRefusedBusy;
    }
    if (full) {
        return kRefusedFull;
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
    waiting_.clear();
    lastScreenSent_.reset();
    room_     = nullptr;
    holdOpen_ = false;
    shown_    = -1;
    held_.clear();
    members_.clear();
    profiles_.clear();
    relay_.reset();
    finishedOpponent_ = -1;
    matchPeers_.reset();
    lastWatchedScreen_.reset();
    lastWatchedField_.reset();
    owedReports_.clear();
    lateReports_.clear();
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
    if (room_) {
        if (held_.empty() || !link_->peer(held_.front()).connected()) {
            return;  // gone since the last drain; the next one lets it go
        }
        const int joiner = held_.front();
        expectDeclared(link_->peer(joiner).send(
            LinkMessage::WELCOME,
            WelcomeFrame{.ghost      = game.flow.twoPlayerRules.ghost,
                         .wins       = game.flow.twoPlayerRules.wins,
                         .kind       = static_cast<std::uint8_t>(room_->kind()),
                         .count      = static_cast<std::uint8_t>(room_->seats().size()),
                         .maxPlayers = static_cast<std::uint8_t>(room_->maxPlayers())}));
        members_.push_back(Member{.peer = joiner});
        held_.erase(held_.begin());
        shown_                      = -1;
        game.connect.joinerKnocking = false;
        return;
    }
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
    if (room_) {
        if (held_.empty()) {
            return;
        }
        refuse(held_.front(), kRefusedDeclined);
        profiles_.erase(held_.front());
        held_.erase(held_.begin());
        shown_ = -1;
        return;
    }
    if (knocking_ < 0) {
        return;
    }
    refuse(knocking_, kRefusedDeclined);
    knocking_ = -1;
}

void LinkTransport::stopHosting() {
    if (room_) {
        for (const Member& member : members_) {
            expectDeclared(link_->peer(member.peer).send(LinkMessage::REMOVED, RemovedFrame{.reason = kRoomClosed}));
        }
    }
    reopen();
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

    // The joiner's profile is sent behind its HELLO, so it is here by now or a drain later. The two are read one
    // after the other while the link goes on receiving, so a profile can be read a drain before the HELLO ahead of
    // it: each is kept, by peer, until its peer is the one knocking or is gone. The host's player is asked only
    // once the knocking joiner's has arrived, with the profile to show.
    for (const net::Arrived<ProfileFrame>& profile : link_->arrived<ProfileFrame>(LinkMessage::PROFILE)) {
        if (link_->peer(profile.peer).connected()) {
            profiles_[profile.peer] = linkedProfileOf(profile.value);
        }
    }
    if (knocking_ >= 0) {
        if (const auto kept = profiles_.find(knocking_); kept != profiles_.end()) {
            game.link.opponentProfile     = kept->second;
            game.link.opponentIconPending = kept->second.iconEdited;
            game.connect.joinerName       = addressPlaces(link_->peer(knocking_).address().host);
            game.connect.joinerKnocking   = true;
            profiles_.erase(kept);
        }
    }
    std::erase_if(profiles_, [this](const auto& kept) { return !link_->peer(kept.first).connected(); });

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
        if (welcomes.front().value.kind != kNoRoomKind) {
            game.room.kind         = static_cast<RoomKind>(welcomes.front().value.kind);
            game.room.maxPlayers   = welcomes.front().value.maxPlayers;
            game.room.welcomeCount = welcomes.front().value.count;
        }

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
    if (room_) {
        serveAsRoom(game);
    } else if (hosting_) {
        pairAsHost(game);
    } else if (dialed_) {
        pairAsJoiner(game);
    }

    // Nobody is on the other end: a declined or departed joiner, a link given up or one that fell takes
    // its player's profile with it. A room's host keeps the profile its screens last showed.
    if (!room_ && !accepted_ && knocking_ < 0 && pending_ < 0) {
        game.link.opponentProfile.reset();
        game.link.opponentIconPending = false;
    }

    const bool connected = accepted_ && link_->peer(peer_).connected();
    game.link.linked     = connected;
    forgetOldOpponentField(game);

    if (accepted_) {
        applyArrivals(game);
    } else if (finishedOpponent_ >= 0) {
        applyWaiting(game, finishedOpponent_);
        if (std::none_of(waiting_.begin(), waiting_.end(),
                         [this](const Waiting& w) { return w.peer == finishedOpponent_; })) {
            finishedOpponent_ = -1;
        }
    }

    // An accepted peer that was there at the last drain and is gone now has left - the other copy
    // closed, or the network between the two fell. Nothing is accepted from here, so a host takes the
    // next joiner that dials in. One that goes before both have accepted the game has left no game. A
    // room's host reads its players leaving as departures from the room (serveAsRoom).
    if (!room_ && wasConnected_ && !connected) {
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
    readArrivals(peer_);
    applyWaiting(game, peer_);
}

// Everything `peer` has sent since the last read, queued behind what still waits, in the order it was sent.
void LinkTransport::readArrivals(int peer) {
    net::Peer from = link_->peer(peer);

    // Each message is read on its own, so the reads are merged back into the order the peer sent them:
    // the interrupt has to see a clock and a reply in the order they crossed, a block, a list or the rules
    // in its place between the syncs around it, and a room's seats behind the room message that starts its
    // roster over. The spans stay valid together because each is a different message.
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
    const std::span<const net::Arrived<SeatFrame>> seats = from.arrived<SeatFrame>(LinkMessage::SEAT);
    const std::span<const net::Arrived<SeatLeftFrame>> seatsLeft =
        from.arrived<SeatLeftFrame>(LinkMessage::SEAT_LEFT);
    const std::span<const net::Arrived<RoomFrame>> rooms = from.arrived<RoomFrame>(LinkMessage::ROOM);
    const std::span<const net::Arrived<MatchStartFrame>> starts =
        from.arrived<MatchStartFrame>(LinkMessage::MATCH_START);
    const std::span<const net::Arrived<MatchEndFrame>> ends =
        from.arrived<MatchEndFrame>(LinkMessage::MATCH_END);
    const std::span<const net::Arrived<DepartedFrame>> departed =
        from.arrived<DepartedFrame>(LinkMessage::DEPARTED);
    const std::span<const net::Arrived<OpponentLeftFrame>> opponentsLeft =
        from.arrived<OpponentLeftFrame>(LinkMessage::OPPONENT_LEFT);
    const std::span<const net::Arrived<ScreenFrame>> screens = from.arrived<ScreenFrame>(LinkMessage::SCREEN);
    const std::span<const net::Arrived<RemovedFrame>> removals =
        from.arrived<RemovedFrame>(LinkMessage::REMOVED);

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
    collect(seats, LinkMessage::SEAT);
    collect(seatsLeft, LinkMessage::SEAT_LEFT);
    collect(rooms, LinkMessage::ROOM);
    collect(starts, LinkMessage::MATCH_START);
    collect(ends, LinkMessage::MATCH_END);
    collect(departed, LinkMessage::DEPARTED);
    collect(opponentsLeft, LinkMessage::OPPONENT_LEFT);
    collect(screens, LinkMessage::SCREEN);
    collect(removals, LinkMessage::REMOVED);
    std::sort(arrivals_.begin(), arrivals_.end(),
              [](const Arrival& a, const Arrival& b) { return a.sequence < b.sequence; });

    const auto queue = [this, peer](PeerMessage message) {
        waiting_.push_back(Waiting{.peer = peer, .message = std::move(message)});
    };
    for (const Arrival& arrival : arrivals_) {
        switch (arrival.message) {
            case LinkMessage::CLOCK: queue(clocks[arrival.index].value); break;
            case LinkMessage::SHIFT: queue(shifts[arrival.index].value); break;
            case LinkMessage::BOARD: queue(boards[arrival.index].value); break;
            case LinkMessage::PIECE_LIST: queue(lists[arrival.index].value); break;
            case LinkMessage::RULES: queue(rules[arrival.index].value); break;
            case LinkMessage::LEFT: queue(lefts[arrival.index].value); break;
            case LinkMessage::FIELD: queue(fields[arrival.index].value); break;
            case LinkMessage::PAUSE: queue(pauses[arrival.index].value); break;
            case LinkMessage::CONFIRM: queue(confirms[arrival.index].value); break;
            case LinkMessage::SEAT: queue(seats[arrival.index].value); break;
            case LinkMessage::SEAT_LEFT: queue(seatsLeft[arrival.index].value); break;
            case LinkMessage::ROOM: queue(rooms[arrival.index].value); break;
            case LinkMessage::MATCH_START: queue(starts[arrival.index].value); break;
            case LinkMessage::MATCH_END: queue(ends[arrival.index].value); break;
            case LinkMessage::DEPARTED: queue(departed[arrival.index].value); break;
            case LinkMessage::OPPONENT_LEFT: queue(opponentsLeft[arrival.index].value); break;
            case LinkMessage::SCREEN: queue(screens[arrival.index].value); break;
            case LinkMessage::REMOVED: queue(removals[arrival.index].value); break;
            case LinkMessage::HELLO:
            case LinkMessage::WELCOME:
            case LinkMessage::REFUSED:
            case LinkMessage::PROFILE:
            case LinkMessage::RESULT:
                break;  // the pairing's, read before anything the accepted peer sends; a RESULT is the room host's
        }
    }
}

// What waits from `peer` is applied in the order it was sent, one CLOCK or SHIFT at most: the second, and all
// behind it, wait for the next drain, so the protocol reads each transfer before another arrives. What waits from
// any other peer is dropped; applying a LEFT or an OPPONENT_LEFT can end the conversation.
void LinkTransport::applyWaiting(GameContext& game, int peer) {
    bool transferApplied = false;
    while (!waiting_.empty()) {
        if (waiting_.front().peer != peer) {
            waiting_.pop_front();
            continue;
        }
        const bool transfer = std::holds_alternative<ClockFrame>(waiting_.front().message) ||
                              std::holds_alternative<ShiftFrame>(waiting_.front().message);
        if (transfer && transferApplied) {
            break;
        }
        transferApplied = transferApplied || transfer;
        const PeerMessage message = std::move(waiting_.front().message);
        waiting_.pop_front();
        apply(game, message);
    }
}

void LinkTransport::apply(GameContext& game, const PeerMessage& message) {
    std::visit(
        [this, &game](const auto& frame) {
            using Frame = std::decay_t<decltype(frame)>;
            if constexpr (std::is_same_v<Frame, ClockFrame>) {
                onClockArrived(game, frame.byte, dialed_);
            } else if constexpr (std::is_same_v<Frame, ShiftFrame>) {
                onShiftArrived(game, frame.byte);
            } else if constexpr (std::is_same_v<Frame, BoardFrame>) {
                onBoardArrived(game, frame);
            } else if constexpr (std::is_same_v<Frame, PieceListFrame>) {
                onPieceListArrived(game, frame);
            } else if constexpr (std::is_same_v<Frame, RulesFrame>) {
                onRulesArrived(game, frame);
            } else if constexpr (std::is_same_v<Frame, LeftFrame>) {
                peerLeft(game, wiring_);
            } else if constexpr (std::is_same_v<Frame, FieldFrame>) {
                if (game.room.watching) {
                    // A watcher's field is the challenger's, from the room's host.
                    onWatchedFieldArrived(game, frame);
                } else {
                    onFieldArrived(game, frame);
                    // The host playing as master is sent the challenger's field: it is the watchers' too.
                    if (room_ && matchPeers_ && matchPeers_->first == kHostSeat) {
                        onWatchedFieldArrived(game, frame);
                    }
                }
            } else if constexpr (std::is_same_v<Frame, PauseFrame>) {
                onPauseArrived(game, frame.held != 0);
            } else if constexpr (std::is_same_v<Frame, ConfirmFrame>) {
                agreed_                      = true;
                game.connect.joinerConfirmed = true;
            } else if constexpr (std::is_same_v<Frame, RoomFrame>) {
                RoomState& room = game.room;
                room.inRoom      = true;
                room.ownSeat     = frame.ownSeat;
                room.maxPlayers  = frame.maxPlayers;
                room.kind        = static_cast<RoomKind>(frame.kind);
                room.standing    = frame.standing == kNoSeat ? std::nullopt : std::optional<int>{frame.standing};
                room.games       = frame.games;
                room.gamesPlayed = frame.gamesPlayed;
                room.phase       = static_cast<RoomPhase>(frame.phase);
                room.winner      = frame.winner == kNoSeat ? std::nullopt : std::optional<int>{frame.winner};
                room.roster.clear();
                room.standings.clear();
                room.iconsPending.clear();
                // The room's tie-breaker and its end name no next challenger, as the host's room does.
                if (room.lastMatch && room.phase != RoomPhase::PLAYING) {
                    room.lastMatch->next.reset();
                }
            } else if constexpr (std::is_same_v<Frame, SeatFrame>) {
                RoomState& room = game.room;
                if (frame.seat >= room.roster.size()) {
                    room.roster.resize(static_cast<std::size_t>(frame.seat) + 1);
                    room.standings.resize(room.roster.size());
                }
                room.roster[frame.seat]    = linkedProfileOf(frame);
                room.standings[frame.seat] = standingOf(frame);
                if (frame.iconEdited) {
                    room.iconsPending.push_back(frame.seat);
                }
            } else if constexpr (std::is_same_v<Frame, SeatLeftFrame>) {
                applySeatLeft(game, frame.seat);
            } else if constexpr (std::is_same_v<Frame, MatchStartFrame>) {
                game.room.matchStart =
                    RoomMatchStart{.opponentSeat = frame.opponentSeat == kNoSeat
                                                       ? std::nullopt
                                                       : std::optional<int>{frame.opponentSeat},
                                   .clocks       = frame.clocks};
                game.room.departures.clear();
                game.room.lastMatch.reset();
                // A copy the match does not name watches it.
                setWatching(game.room, frame.opponentSeat == kNoSeat);
                lastScreenSent_.reset();
            } else if constexpr (std::is_same_v<Frame, MatchEndFrame>) {
                setWatching(game.room, false);
                lastScreenSent_.reset();
                game.room.lastMatch =
                    MatchEnd{.winner = frame.winner,
                             .loser  = frame.loser == kNoSeat ? -1 : frame.loser,
                             .next   = frame.next == kNoSeat ? std::nullopt : std::optional<int>{frame.next}};
            } else if constexpr (std::is_same_v<Frame, DepartedFrame>) {
                std::array<std::uint8_t, kUsernameLength> name{};
                std::transform(frame.name.begin(), frame.name.end(), name.begin(),
                               [](char c) { return static_cast<std::uint8_t>(c); });
                game.room.departures.push_back(LinkedProfile{.name = usernameFromBytes(name)});
            } else if constexpr (std::is_same_v<Frame, OpponentLeftFrame>) {
                opponentLeftRoom(game, wiring_);
            } else if constexpr (std::is_same_v<Frame, ScreenFrame>) {
                onScreenArrived(game, frame);
            } else {
                static_assert(std::is_same_v<Frame, RemovedFrame>);
                // This copy hangs up as it reads why, so the host's own hang-up is never read as a drop; what
                // still waited goes with the link.
                if (frame.reason == kRoomClosed) {
                    roomClosedByHost(game, wiring_);
                } else {
                    removedByHost(game, wiring_);
                }
                reopen();
                game.link.linked = false;
            }
        },
        message);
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
        // A joiner playing a room's match as its master sends the room's host its screen when it changes. The
        // host's own screen goes to the watchers from feedWatchers. One the link could not take yet is tried
        // again on the next tick.
        if (!room_ && screenCrossesThisTick(game)) {
            const ScreenFrame screen = screenFrame(game);
            if (lastScreenSent_ != screen) {
                const net::Status sent = to.send(LinkMessage::SCREEN, screen);
                expectDeclared(sent);
                if (sent == net::Status::Ok) {
                    lastScreenSent_ = screen;
                }
            }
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

// ── A room ─────────────────────────────────────────────────────────────────────────────────────────

void LinkTransport::serveRoom(Room& room) { room_ = &room; }

void LinkTransport::holdOpen(bool open) noexcept { holdOpen_ = open; }

bool LinkTransport::roomFull() const noexcept {
    const auto welcomed = std::count_if(members_.begin(), members_.end(),
                                        [](const Member& member) { return !member.seated; });
    const std::size_t taken = room_->seats().size() + held_.size() + static_cast<std::size_t>(welcomed);
    return taken >= static_cast<std::size_t>(room_->maxPlayers());
}

// The pairing and the room, for a host serving one: hellos held or refused, profiles kept, the seated
// confirmed, the departed let go, a match ended by its first report, the match between two joiners relayed,
// the watchers fed, the front joiner shown to the host's player, and the host's copy of the room brought up to
// date.
void LinkTransport::serveAsRoom(GameContext& game) {
    dropRefused();

    const auto isMember = [this](int peer) {
        return std::any_of(members_.begin(), members_.end(),
                           [peer](const Member& member) { return member.peer == peer; });
    };
    const auto isHeld = [this](int peer) { return std::find(held_.begin(), held_.end(), peer) != held_.end(); };

    for (const net::Arrived<HelloFrame>& hello : link_->arrived<HelloFrame>(LinkMessage::HELLO)) {
        if (!link_->peer(hello.peer).connected() || isHeld(hello.peer) || isMember(hello.peer)) {
            continue;
        }
        const std::optional<std::uint8_t> refusal = pairingRefusal(
            hello.value, game.connect.hostKeyed, textFieldValue(game.connect.password), false, roomFull());
        if (!refusal) {
            held_.push_back(hello.peer);
            sendProfile(hello.peer);
            continue;
        }
        refuse(hello.peer, *refusal);
    }

    // A joiner's profile is sent behind its HELLO, but the two are read one after the other while the link goes on
    // receiving, so a profile can be read a drain before the HELLO ahead of it. It is kept from any peer still
    // connected, and goes with a peer that is gone and neither held nor a member.
    for (const net::Arrived<ProfileFrame>& profile : link_->arrived<ProfileFrame>(LinkMessage::PROFILE)) {
        if (link_->peer(profile.peer).connected() || isHeld(profile.peer) || isMember(profile.peer)) {
            profiles_[profile.peer] = linkedProfileOf(profile.value);
        }
    }

    std::erase_if(held_, [this](int peer) {
        if (link_->peer(peer).connected()) {
            return false;
        }
        profiles_.erase(peer);
        return true;
    });
    std::erase_if(profiles_, [&](const auto& kept) {
        return !link_->peer(kept.first).connected() && !isHeld(kept.first) && !isMember(kept.first);
    });

    for (const net::Arrived<ConfirmFrame>& confirm : link_->arrived<ConfirmFrame>(LinkMessage::CONFIRM)) {
        seat(game, confirm.peer);
    }

    // A player's reset sends LEFT and keeps its connection up; either way the player has left the room.
    for (const net::Arrived<LeftFrame>& left : link_->arrived<LeftFrame>(LinkMessage::LEFT)) {
        departRoom(game, left.peer);
    }
    std::vector<int> gone;
    for (const Member& member : members_) {
        if (!link_->peer(member.peer).connected()) {
            gone.push_back(member.peer);
        }
    }
    for (const int peer : gone) {
        departRoom(game, peer);
    }

    // The relay runs before the reports are read: a player sends its report a frame after its last barrier code,
    // and the other player still waits on that code when the report ends the match.
    if (relay_) {
        relayFrom(game, relay_->first, relay_->second);
        relayFrom(game, relay_->second, relay_->first);
    }

    // The first report of the match ends it; the second finds no match; a report owed for a match before this
    // one is dropped. When the host's opponent reports while the host's own copy is still in the match, what the
    // opponent sent before its report is still applied to the host's copy (finishedOpponent_).
    for (const net::Arrived<ResultFrame>& result : link_->arrived<ResultFrame>(LinkMessage::RESULT)) {
        if (!takeReport(result.peer)) {
            continue;
        }
        const std::optional<int> seated = room_->seatOf(result.peer);
        if (room_->match() && seated && *seated <= 1) {
            const bool hostStillPlaying =
                accepted_ && result.peer == peer_ &&
                std::find(owedReports_.begin(), owedReports_.end(), kHostSeat) != owedReports_.end();
            if (hostStillPlaying) {
                readArrivals(peer_);
                finishedOpponent_ = peer_;
            }
            finishMatch(game, result.value.won ? *seated : 1 - *seated);
        }
    }
    feedWatchers(game);

    showFrontJoiner(game);
    syncRoom(game);
}

// The joiner at the front of the line is shown to the host's player while holdOpen allows it, its profile
// arrived; nobody is shown otherwise. A change is written once, so the icon is uploaded once.
void LinkTransport::showFrontJoiner(GameContext& game) {
    const bool ready = holdOpen_ && !held_.empty() && profiles_.contains(held_.front());
    const int  front = ready ? held_.front() : -1;
    if (front == shown_) {
        return;
    }
    shown_ = front;
    if (front < 0) {
        game.connect.joinerKnocking = false;
        return;
    }
    const LinkedProfile& profile    = profiles_.at(front);
    game.link.opponentProfile       = profile;
    game.link.opponentIconPending   = profile.iconEdited;
    game.connect.joinerName         = addressPlaces(link_->peer(front).address().host);
    game.connect.joinerKnocking     = true;
}

// A welcomed joiner has confirmed: it is seated at the back, sent the whole room, and every member seated
// before it is sent its seat. Seated while a match is being played, it is told the match has started without
// it, and sent the newest screen and field of it, so it watches the match from where it stands. A room that
// has filled in the meantime refuses it as full.
void LinkTransport::seat(GameContext& game, int peer) {
    const auto member = std::find_if(members_.begin(), members_.end(),
                                     [peer](const Member& m) { return m.peer == peer && !m.seated; });
    if (member == members_.end()) {
        return;
    }
    const auto profile = profiles_.find(peer);
    const std::optional<int> taken =
        room_->admit(peer, profile == profiles_.end() ? LinkedProfile{} : profile->second);
    if (!taken) {
        refuse(peer, kRefusedFull);
        members_.erase(member);
        profiles_.erase(peer);
        return;
    }
    member->seated = true;

    sendRoster(peer);
    if (room_->match()) {
        net::Peer to = link_->peer(peer);
        expectDeclared(to.send(LinkMessage::MATCH_START, MatchStartFrame{}));
        expectDeclared(to.send(LinkMessage::SCREEN, game.room.watched.screen));
        expectDeclared(to.send(LinkMessage::FIELD, game.room.watched.field));
    }
    const Seat&     seated = room_->seats()[static_cast<std::size_t>(*taken)];
    const SeatFrame added  = seatFrame(static_cast<std::uint8_t>(*taken), seated.profile, seated.standing);
    for (const Member& other : members_) {
        if (other.seated && other.peer != peer) {
            expectDeclared(link_->peer(other.peer).send(LinkMessage::SEAT, added));
        }
    }
    syncRoom(game);
}

// A member has gone - its connection fell, its LEFT arrived, or the host removed it. Its connection is closed -
// a removed member's once its REMOVED has had the time to reach it (dropRefused) - and its seat erased; every
// member left is told (SEAT_LEFT); and when it was playing, the other player wins: the host's own copy by
// opponentLeftRoom, a joiner by OPPONENT_LEFT, the watchers stop watching, and every member is sent the queue as
// it now stands, the departures and the end.
void LinkTransport::departRoom(GameContext& game, int peer) {
    const auto member =
        std::find_if(members_.begin(), members_.end(), [peer](const Member& m) { return m.peer == peer; });
    if (member == members_.end()) {
        return;
    }
    members_.erase(member);
    if (!isRefused(peer)) {
        link_->peer(peer).close();
    }
    // A player who has gone owes nothing.
    std::erase(owedReports_, peer);
    std::erase(lateReports_, peer);

    const bool playingHost = accepted_ && peer == peer_;
    int        relayedOther = -1;
    if (relay_ && (relay_->first == peer || relay_->second == peer)) {
        relayedOther = relay_->first == peer ? relay_->second : relay_->first;
    }

    const RoomPhase                      phaseBefore = room_->phase();
    const std::optional<Room::Departure> departure   = room_->depart(peer);
    profiles_.erase(peer);
    if (!departure) {
        return;  // welcomed and gone before it was seated
    }

    for (const Member& other : members_) {
        if (other.seated) {
            expectDeclared(link_->peer(other.peer).send(
                LinkMessage::SEAT_LEFT, SeatLeftFrame{.seat = static_cast<std::uint8_t>(departure->seat)}));
        }
    }
    if (departure->ended) {
        // An abandoned match is reported by nobody: the player left in it goes to its end-of-match screen
        // with nothing to tell.
        owedReports_.clear();
        endWatching(game);
        if (playingHost) {
            stopPlaying();
            opponentLeftRoom(game, wiring_);
        } else if (relayedOther >= 0) {
            relay_.reset();
            expectDeclared(link_->peer(relayedOther).send(LinkMessage::OPPONENT_LEFT, OpponentLeftFrame{}));
        }
        // The remaining player's record counts the match: every member is sent the queue with it.
        sendRosterToAll();
        sendMatchEnd(game, *departure->ended);
    } else if (room_->phase() != phaseBefore) {
        // A player leaving while they waited can end a Knockout or a Series' tie: every member is sent the
        // room as it now stands.
        sendRosterToAll();
    }
    syncRoom(game);
}

void LinkTransport::restartRoom(GameContext& game) {
    if (!room_) {
        return;
    }
    room_->restart();
    endWatching(game);
    sendRosterToAll();
    syncRoom(game);
}

void LinkTransport::removeFromRoom(GameContext& game, int seat) {
    if (!room_ || seat < 0 || seat >= static_cast<int>(room_->seats().size())) {
        return;
    }
    const int peer = room_->seats()[static_cast<std::size_t>(seat)].peer;
    if (peer == kHostSeat) {
        return;
    }
    expectDeclared(link_->peer(peer).send(LinkMessage::REMOVED, RemovedFrame{}));
    refused_.push_back(Refused{.peer = peer});
    departRoom(game, peer);
}

void LinkTransport::endRoom(GameContext& game) {
    if (!room_ || !room_->end()) {
        return;
    }
    sendRosterToAll();
    syncRoom(game);
}

void LinkTransport::markLastGame(GameContext& game, bool last) {
    if (!room_ || !room_->markLast(last)) {
        return;
    }
    syncRoom(game);
}

// Whether the host is hanging up on `peer` once its drains are out: a joiner refused, or a member removed.
bool LinkTransport::isRefused(int peer) const noexcept {
    return std::any_of(refused_.begin(), refused_.end(), [peer](const Refused& r) { return r.peer == peer; });
}

bool LinkTransport::startRoomMatch(GameContext& game) {
    if (!room_) {
        return false;
    }
    const std::optional<MatchStart> start = room_->startMatch();
    if (!start) {
        return false;
    }
    const Seat& master = room_->seats()[static_cast<std::size_t>(start->masterSeat)];
    const Seat& slave  = room_->seats()[static_cast<std::size_t>(start->slaveSeat)];

    for (const Member& member : members_) {
        if (!member.seated) {
            continue;
        }
        MatchStartFrame frame{};
        if (member.peer == master.peer) {
            frame = MatchStartFrame{.opponentSeat = static_cast<std::uint8_t>(start->slaveSeat), .clocks = true};
        } else if (member.peer == slave.peer) {
            frame = MatchStartFrame{.opponentSeat = static_cast<std::uint8_t>(start->masterSeat)};
        }
        expectDeclared(link_->peer(member.peer).send(LinkMessage::MATCH_START, frame));
    }

    // Reports still owed for the last match are late from here on; the new match is owed its two players'.
    lateReports_.insert(lateReports_.end(), owedReports_.begin(), owedReports_.end());
    owedReports_ = {master.peer, slave.peer};
    finishedOpponent_ = -1;

    // Every watcher starts the match with nothing of it, as each member's copy does on its MATCH_START, so the
    // feed sends only what has changed from there.
    matchPeers_        = std::pair{master.peer, slave.peer};
    lastWatchedScreen_ = ScreenFrame{};
    lastWatchedField_  = FieldFrame{};
    setWatching(game.room, master.peer != kHostSeat && slave.peer != kHostSeat);

    game.room.departures.clear();
    if (master.peer == kHostSeat || slave.peer == kHostSeat) {
        const bool  hostClocks = master.peer == kHostSeat;
        const int   opponent   = hostClocks ? start->slaveSeat : start->masterSeat;
        const Seat& other      = room_->seats()[static_cast<std::size_t>(opponent)];
        game.room.matchStart   = RoomMatchStart{.opponentSeat = opponent, .clocks = hostClocks};
        discardProtocol(other.peer);
        peer_                         = other.peer;
        accepted_                     = true;
        agreed_                       = true;
        wasConnected_                 = true;
        game.link.opponentProfile     = other.profile;
        game.link.opponentIconPending = other.profile.iconEdited;
    } else {
        game.room.matchStart = RoomMatchStart{};
        discardProtocol(master.peer);
        discardProtocol(slave.peer);
        relay_ = std::pair{master.peer, slave.peer};
    }
    syncRoom(game);
    return true;
}

void LinkTransport::reportResult(GameContext& game, bool won) {
    if (room_) {
        const std::optional<int> hostSeat = room_->seatOf(kHostSeat);
        if (takeReport(kHostSeat) && room_->match() && hostSeat && *hostSeat <= 1) {
            finishMatch(game, won ? *hostSeat : 1 - *hostSeat);
        }
        return;
    }
    if (accepted_ && link_->peer(peer_).connected()) {
        expectDeclared(link_->peer(peer_).send(LinkMessage::RESULT, ResultFrame{.won = won}));
    }
}

// Whether the report from `peer` belongs to the match being played or just ended: one owed for an earlier
// match is late, and is used up here and answered false.
bool LinkTransport::takeReport(int peer) {
    if (const auto late = std::find(lateReports_.begin(), lateReports_.end(), peer); late != lateReports_.end()) {
        lateReports_.erase(late);
        return false;
    }
    if (const auto owed = std::find(owedReports_.begin(), owedReports_.end(), peer); owed != owedReports_.end()) {
        owedReports_.erase(owed);
        return true;
    }
    return false;
}

// The match ends with the player at `winnerSeat` the winner: the relay stops, and every member is sent the
// queue as it now stands, the departures held, and the end.
void LinkTransport::finishMatch(GameContext& game, int winnerSeat) {
    const std::optional<MatchEnd> end = room_->matchEnded(winnerSeat);
    if (!end) {
        return;
    }
    stopPlaying();
    relay_.reset();
    endWatching(game);
    sendRosterToAll();
    sendMatchEnd(game, *end);
    syncRoom(game);
}

// The match being played is over: nobody is watching it, the host's own copy included, and nothing more of it is
// sent.
void LinkTransport::endWatching(GameContext& game) {
    matchPeers_.reset();
    lastWatchedScreen_.reset();
    lastWatchedField_.reset();
    setWatching(game.room, false);
}

// The match being played, to every watcher: its screen and its challenger's field, each as the newest of it
// reached this host - its own when the host plays that part, or is the one whose screen crosses - and each only
// when it has changed since the watchers were last sent it. A watcher is every seated member but the match's two
// players.
void LinkTransport::feedWatchers(GameContext& game) {
    if (!matchPeers_ || !room_->match()) {
        return;
    }
    const auto [masterPeer, challengerPeer] = *matchPeers_;
    WatchedMatch& watched                    = game.room.watched;
    if ((masterPeer == kHostSeat || challengerPeer == kHostSeat) && screenCrossesThisTick(game)) {
        onScreenArrived(game, screenFrame(game));
    }
    if (challengerPeer == kHostSeat && fieldCrossesThisTick(game)) {
        watched.field = fieldFrame(game);
    }

    const bool screenChanged = lastWatchedScreen_ != watched.screen;
    const bool fieldChanged  = lastWatchedField_ != watched.field;
    if (!screenChanged && !fieldChanged) {
        return;
    }
    for (const Member& member : members_) {
        if (!member.seated || member.peer == masterPeer || member.peer == challengerPeer) {
            continue;
        }
        net::Peer to = link_->peer(member.peer);
        if (screenChanged) {
            expectDeclared(to.send(LinkMessage::SCREEN, watched.screen));
        }
        if (fieldChanged) {
            expectDeclared(to.send(LinkMessage::FIELD, watched.field));
        }
    }
    lastWatchedScreen_ = watched.screen;
    lastWatchedField_  = watched.field;
}

// The host stops talking to the player it played: the next match may pair that player with another.
void LinkTransport::stopPlaying() {
    accepted_     = false;
    agreed_       = false;
    wasConnected_ = false;
    peer_         = -1;
}

// The whole room as `peer` sees it: ROOM, which starts its roster over, then a SEAT for every seat.
void LinkTransport::sendRoster(int peer) {
    const std::optional<int> own = room_->seatOf(peer);
    const std::optional<int> standing = room_->standing();
    const std::optional<int> winner   = room_->winner();
    net::Peer to = link_->peer(peer);
    expectDeclared(to.send(LinkMessage::ROOM,
                           RoomFrame{.ownSeat    = static_cast<std::uint8_t>(own.value_or(0)),
                                     .maxPlayers = static_cast<std::uint8_t>(room_->maxPlayers()),
                                     .kind       = static_cast<std::uint8_t>(room_->kind()),
                                     .standing   = standing ? static_cast<std::uint8_t>(*standing) : kNoSeat,
                                     .games       = static_cast<std::uint8_t>(room_->games()),
                                     .gamesPlayed = static_cast<std::uint8_t>(room_->gamesPlayed()),
                                     .phase       = static_cast<std::uint8_t>(room_->phase()),
                                     .winner      = winner ? static_cast<std::uint8_t>(*winner) : kNoSeat}));
    for (std::size_t i = 0; i < room_->seats().size(); ++i) {
        const Seat& held = room_->seats()[i];
        expectDeclared(to.send(LinkMessage::SEAT, seatFrame(static_cast<std::uint8_t>(i), held.profile, held.standing)));
    }
}

void LinkTransport::sendRosterToAll() {
    for (const Member& member : members_) {
        if (member.seated) {
            sendRoster(member.peer);
        }
    }
}

// The players who have left since the last end (DEPARTED, one each) and then the end (MATCH_END), to every
// seated member; the host's own copy takes the departures directly.
void LinkTransport::sendMatchEnd(GameContext& game, const MatchEnd& end) {
    const std::vector<LinkedProfile> departures = room_->takeDepartures();
    const MatchEndFrame frame{
        .winner = end.winner < 0 ? kNoSeat : static_cast<std::uint8_t>(end.winner),
        .loser  = end.loser < 0 ? kNoSeat : static_cast<std::uint8_t>(end.loser),
        .next   = end.next ? static_cast<std::uint8_t>(*end.next) : kNoSeat};
    for (const Member& member : members_) {
        if (!member.seated) {
            continue;
        }
        net::Peer to = link_->peer(member.peer);
        for (const LinkedProfile& gone : departures) {
            DepartedFrame departed{};
            departed.name.fill(' ');
            if (gone.name) {
                departed.name = *gone.name;
            }
            expectDeclared(to.send(LinkMessage::DEPARTED, departed));
        }
        expectDeclared(to.send(LinkMessage::MATCH_END, frame));
    }
    game.room.departures.insert(game.room.departures.end(), departures.begin(), departures.end());
}

namespace {

// One message a player of a room's match sent, waiting to be passed to the other: where it stands in what the
// player sent, and the send that passes it on.
struct Relayed {
    std::uint64_t                   sequence = 0;
    std::function<void(net::Peer&)> pass;
};

// Every `message` `from` has sent since the last read, as sends to the other player. Each value is copied
// out, since the next read of the same message reuses the span it lies in.
template <typename Frame>
void collectRelayed(net::Peer& from, LinkMessage message, std::vector<Relayed>& out) {
    for (const net::Arrived<Frame>& arrived : from.arrived<Frame>(message)) {
        const Frame value = arrived.value;
        out.push_back(Relayed{.sequence = arrived.sequence,
                              .pass     = [message, value](net::Peer& to) { (void)to.send(message, value); }});
    }
}

}  // namespace

// The round's messages from one player to the other, sent on in the order the player sent them. CONFIRM is
// the pairing's and LEFT a departure, so neither is passed on. A player's SCREEN is the watchers', never the
// other player's: the newest is kept as the match's screen (onScreenArrived). The challenger's newest FIELD is
// kept as the match's field too, as well as passed on.
void LinkTransport::relayFrom(GameContext& game, int from, int to) {
    net::Peer source = link_->peer(from);
    net::Peer target = link_->peer(to);
    const bool fromMaster = matchPeers_ && matchPeers_->first == from;
    if (const std::span<const net::Arrived<ScreenFrame>> screens = source.arrived<ScreenFrame>(LinkMessage::SCREEN);
        !screens.empty()) {
        onScreenArrived(game, screens.back().value);
    }
    std::vector<Relayed> sends;
    collectRelayed<ClockFrame>(source, LinkMessage::CLOCK, sends);
    collectRelayed<ShiftFrame>(source, LinkMessage::SHIFT, sends);
    collectRelayed<BoardFrame>(source, LinkMessage::BOARD, sends);
    collectRelayed<PieceListFrame>(source, LinkMessage::PIECE_LIST, sends);
    collectRelayed<RulesFrame>(source, LinkMessage::RULES, sends);
    collectRelayed<PauseFrame>(source, LinkMessage::PAUSE, sends);
    if (const std::span<const net::Arrived<FieldFrame>> fields = source.arrived<FieldFrame>(LinkMessage::FIELD);
        !fields.empty()) {
        for (const net::Arrived<FieldFrame>& field : fields) {
            const FieldFrame value = field.value;
            sends.push_back(Relayed{.sequence = field.sequence, .pass = [value](net::Peer& peer) {
                                        (void)peer.send(LinkMessage::FIELD, value);
                                    }});
        }
        if (!fromMaster) {
            onWatchedFieldArrived(game, fields.back().value);
        }
    }
    std::sort(sends.begin(), sends.end(),
              [](const Relayed& a, const Relayed& b) { return a.sequence < b.sequence; });
    for (const Relayed& relayed : sends) {
        relayed.pass(target);
    }
}

// What a player sent of the round's messages before its match began - a reply to a clock that crossed after
// its last match ended - is dropped, so its next match starts clean.
void LinkTransport::discardProtocol(int peer) {
    std::erase_if(waiting_, [peer](const Waiting& w) { return w.peer == peer; });
    net::Peer from = link_->peer(peer);
    (void)from.arrived<ClockFrame>(LinkMessage::CLOCK);
    (void)from.arrived<ShiftFrame>(LinkMessage::SHIFT);
    (void)from.arrived<BoardFrame>(LinkMessage::BOARD);
    (void)from.arrived<PieceListFrame>(LinkMessage::PIECE_LIST);
    (void)from.arrived<RulesFrame>(LinkMessage::RULES);
    (void)from.arrived<PauseFrame>(LinkMessage::PAUSE);
    (void)from.arrived<FieldFrame>(LinkMessage::FIELD);
    (void)from.arrived<ScreenFrame>(LinkMessage::SCREEN);
}

// The host's own copy of the room, from the room it holds. What arrives as events is kept, and so is what it
// has of the match it watches; a seat whose holder has an icon of their own is queued to go up when the roster
// has changed.
void LinkTransport::syncRoom(GameContext& game) {
    RoomState next     = roomStateOf(*room_);
    next.matchStart    = game.room.matchStart;
    next.departures    = std::move(game.room.departures);
    next.iconsPending  = std::move(game.room.iconsPending);
    next.watching      = game.room.watching;
    next.watched       = game.room.watched;
    if (next.roster != game.room.roster) {
        for (std::size_t i = 0; i < next.roster.size(); ++i) {
            const int seat = static_cast<int>(i);
            if (next.roster[i].iconEdited &&
                std::find(next.iconsPending.begin(), next.iconsPending.end(), seat) == next.iconsPending.end()) {
                next.iconsPending.push_back(seat);
            }
        }
    }
    game.room = std::move(next);
}

// A member's copy of the room once the seat at `seat` has left, read the way the host's Room reads it; every
// seat that moved up and has an icon of its own is queued to go up again where it now stands.
void LinkTransport::applySeatLeft(GameContext& game, int seat) {
    RoomState& room = game.room;
    if (seat < 0 || seat >= static_cast<int>(room.roster.size())) {
        return;
    }
    room.roster.erase(room.roster.begin() + seat);
    if (seat < static_cast<int>(room.standings.size())) {
        room.standings.erase(room.standings.begin() + seat);
    }
    if (room.ownSeat > seat) {
        --room.ownSeat;
    }
    if (room.standing) {
        room.standing = *room.standing == seat ? std::nullopt
                        : *room.standing > seat ? std::optional<int>{*room.standing - 1}
                                                : room.standing;
    }
    if (room.winner) {
        room.winner = *room.winner == seat ? std::nullopt
                      : *room.winner > seat ? std::optional<int>{*room.winner - 1}
                                            : room.winner;
    }
    if (room.lastMatch) {
        room.lastMatch = afterSeatLeft(*room.lastMatch, seat, static_cast<int>(room.roster.size()));
        if (room.phase != RoomPhase::PLAYING) {
            room.lastMatch->next.reset();
        }
    }
    for (std::size_t i = static_cast<std::size_t>(seat); i < room.roster.size(); ++i) {
        if (room.roster[i].iconEdited) {
            room.iconsPending.push_back(static_cast<int>(i));
        }
    }
}

bool LinkTransport::dialed() const noexcept { return dialed_; }

bool LinkTransport::accepted() const noexcept { return accepted_; }

std::uint16_t LinkTransport::listeningPort() const noexcept { return port_; }

}  // namespace kirpich::systems
