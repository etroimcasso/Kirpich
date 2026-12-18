#pragma once

// The cable, carried by the engine's link: the thirteen messages two copies of the game exchange, and the
// adapter that moves them between a retropp::net::Link and the game's state.
//
// Five of the messages pair two copies before anything else crosses. A joiner that has dialed sends
// HELLO, carrying its password (spaces when none) and its wire version. The host answers REFUSED at once
// when the version differs (kRefusedVersion), when it has a joiner already or is not on its waiting
// screen (kRefusedBusy), or when the password is not its own (kRefusedPassword), and hangs up on it;
// pairingRefusal is that verdict, in that order. A joiner it does not refuse is held, with no answer,
// until the host's player gives one: approve() accepts it with WELCOME, which carries the rules of the
// game (state/game_rules.h), and decline() refuses it (kRefusedDeclined). CONFIRM is the joiner's own
// answer to the WELCOME: its player accepts the game. From there the two have agreed to play, and a copy
// that goes has left a game; one that goes before it has not.
//
// PROFILE is the fifth, and crosses both ways before either player has answered: it says who is playing.
// A joiner sends its own right behind its HELLO, and a host sends its own to a joiner the moment it holds
// it, so each copy can show the other's player while it asks its own. Neither is sent again.
//
// Six are the two-player protocol's. Two make up a transfer (systems/serial_link.h): a CLOCK is the
// byte a master shifts out, and a SHIFT is the byte the other side's shift register held, sent back as
// the reply. Two carry the round start's bulk transfer whole: BOARD is the master's ten rows of starting
// garbage, and PIECE_LIST is the 256 pieces both sides play. RULES carries the round's heart rule and
// the game's rules - the ghost piece and the wins that take a match - from the master, which sends them at the end of the tick that laid the round. LEFT
// says this copy is leaving the link though the connection stays up - its reset sends it. They cross
// only with the accepted peer.
//
// The last two are no part of the protocol, and go to the accepted peer. PAUSE says that this copy has
// started holding the round paused or has stopped (systems/two_player_round.h). FIELD is this copy's
// field as the other draws it beside its own (systems/opponent_field.h), sent once a tick while the
// round is on screen.
//
// On the wire each message is the engine's three-byte header and then its fields: a CLOCK, SHIFT,
// LEFT, REFUSED, CONFIRM or PAUSE is four bytes, a RULES or WELCOME six, a HELLO 20, a PROFILE 151, a
// BOARD 103, a FIELD 199 and a PIECE_LIST 259.
//
// LinkState::linked reads true while a peer is accepted and connected. The other copy leaving a game
// both had agreed to reaches the game as peerLeft (systems/link_notice.h), called by drain when a LEFT
// arrives or when the accepted peer's connection falls. Nothing is accepted once the connection has
// fallen, and a host on its waiting screen takes the next joiner that dials in.
//
// The host owns one LinkTransport. The connect screens reach it through their wiring
// (render/screens/connect/connect.h): host() listens, dial() dials, approve() and decline() answer the
// held joiner, confirm() accepts the game a host welcomed this copy to, and reopen() hangs up; the
// reset chord hangs up through hangUp(), which also reads this copy as unlinked at once. The
// frame calls it twice a tick, around the dispatch:
//
//     transport.drain(game);    // the pairing, then every arrival since the last tick, into the protocol
//     dispatcher.tick(game, held, typed);
//     kirpich::systems::linkBeat(game);
//     transport.send(game);     // what this tick queued, then the field, to that peer
//
// The host's reset closure calls announceLeaving before it resets, or reopen on a connect screen, where
// the other copy is waiting on this one's answer; quitting a two-player round to the title screen calls
// reopen, which closes the connection. Nothing else reads or writes the link: the state handlers see
// only MultiplayerState, LinkState and ConnectState.

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "state/game_rules.h"  // kDefaultWins
#include "render/screens/connect/connect_state.h"  // kPasswordLimit
#include "retropp/messages.h"
#include "state/player_profile.h"  // LinkedProfile, kUsernameLength, kProfileIconBytes
#include "systems/game_context.h"
#include "systems/link_notice.h"  // LinkNoticeWiring

namespace kirpich::systems {

// How many cells the round start's garbage block holds - ten rows of ten, top row first - and how many
// entries the shared piece list holds.
inline constexpr std::size_t kBoardBlockCells  = 100;
inline constexpr std::size_t kPieceListEntries = 256;

// The game's messages, as the engine's link names them.
enum class LinkMessage : std::uint8_t {
    CLOCK, SHIFT, BOARD, PIECE_LIST, RULES, LEFT, HELLO, WELCOME, REFUSED, FIELD, PAUSE,
    CONFIRM, PROFILE,
};

// Why a copy is leaving the link, as a LEFT carries it (announceLeaving).
inline constexpr std::uint8_t kLeftByReset = 1;

// The version of the messages above. Raised whenever a message's fields or the protocol change; two
// copies whose versions differ do not pair.
inline constexpr std::uint8_t kLinkWireVersion = 8;

// The places a HELLO's password holds: the password field's.
inline constexpr std::size_t kPasswordWire = kPasswordLimit;

// Why a host refused a joiner (RefusedFrame::reason).
inline constexpr std::uint8_t kRefusedPassword = 1;
inline constexpr std::uint8_t kRefusedVersion  = 2;
inline constexpr std::uint8_t kRefusedBusy     = 3;
inline constexpr std::uint8_t kRefusedDeclined = 4;

// The drains a refused joiner has to read its REFUSED and go before the host hangs up on it, a second of
// ticks. Hanging up drops what has not been sent yet, so it never follows the REFUSED at once.
inline constexpr int kRefusedDrains = 60;

// The longest a dial waits for the host to answer, inside the tick that makes it.
inline constexpr std::chrono::milliseconds kDialTimeout{1000};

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
    std::uint8_t heart = 0;             // the round's heart rule, GameFlowState::twoPlayerHeart
    bool         ghost = false;         // the game's rules, GameFlowState::twoPlayerRules: the ghost piece
    std::uint8_t wins  = kDefaultWins;  // and the round wins that take a match
};
struct LeftFrame {
    std::uint8_t reason = 0;  // kLeftByReset
};
struct HelloFrame {
    std::array<char, kPasswordWire> password{};  // the joiner's password, spaces past its end
    std::uint8_t version = kLinkWireVersion;
};
struct WelcomeFrame {
    std::uint8_t version = kLinkWireVersion;
    bool         ghost   = false;         // the game's rules, the host's GameFlowState::twoPlayerRules: the
    std::uint8_t wins    = kDefaultWins;  // ghost piece and the round wins that take a match
};
struct RefusedFrame {
    std::uint8_t reason = 0;  // kRefusedPassword, kRefusedVersion, kRefusedBusy or kRefusedDeclined
};
struct ConfirmFrame {
    std::uint8_t accepted = 1;  // always 1: a joiner that denies hangs up instead
};
struct PauseFrame {
    std::uint8_t held = 0;  // 1 while this copy holds the round paused, LinkState::pausedHere
};

// A player's profile as it crosses (LinkedProfile): the username, eight spaces when none is set; whether
// the icon has been drawn; the icon as packIcon packs it; the three All-Time figures; the four one-player
// figures, zeros while they are hidden; the four two-player figures; and whether the one-player figures are
// shown.
struct ProfileFrame {
    std::array<char, kUsernameLength>           name{};
    bool                                        iconEdited = false;
    std::array<std::uint8_t, kProfileIconBytes> icon{};
    std::uint32_t                               score        = 0;
    std::uint16_t                               achievements = 0;
    std::uint32_t                               playSeconds  = 0;
    std::uint32_t                               onePlayerRounds   = 0;
    std::uint32_t                               onePlayerScore    = 0;
    std::uint32_t                               onePlayerLines    = 0;
    std::uint32_t                               onePlayerTetrises = 0;
    std::uint32_t                               matches           = 0;
    std::uint32_t                               matchesWon        = 0;
    std::uint32_t                               matchesLost       = 0;
    std::uint32_t                               twoPlayerRounds   = 0;
    bool                                        singlePlayerShown = true;
};

// A profile as its frame, and a frame that arrived as a profile. A count of achievements past what the
// field holds is sent as the most it holds. A name is read through usernameFromBytes, so whatever arrives
// is a username this copy can draw, or none.
[[nodiscard]] ProfileFrame  profileFrame(const LinkedProfile& profile) noexcept;
[[nodiscard]] LinkedProfile linkedProfileOf(const ProfileFrame& frame) noexcept;

// This copy's own profile as it is sent to the other: called when a HELLO goes out and when a joiner is
// held, so the figures are the ones that stand at the pairing. Unset, a default LinkedProfile is sent - no
// username, no icon, every figure zero.
using OwnProfile = std::function<LinkedProfile()>;

// The thirteen messages and their wire formats, one row each. A FIELD's struct is FieldFrame
// (state/link_state.h).
[[nodiscard]] retropp::net::MessageMap linkMessages();

// The host's verdict on a joiner's HELLO: nothing to let it through to the host's player, or the reason to
// refuse it. The version is checked first, then whether the host is busy, then - only for a host that
// wants one - the password. Passwords compare in lowercase with trailing spaces ignored, so the HELLO's padding
// and the field's own spaces never decide it.
[[nodiscard]] std::optional<std::uint8_t> pairingRefusal(const HelloFrame& hello, bool hostKeyed,
                                                         std::string_view hostPassword,
                                                         bool busy) noexcept;

// One end of the link, and the copy's half of the conversation: what arrived goes into the protocol and
// what the protocol queued goes out. Holds the engine's Link, which is neither copied nor moved, so a
// LinkTransport is neither either.
class LinkTransport {
public:
    // A link that speaks linkMessages(), with nothing open. `wiring` is handed to peerLeft when the
    // other copy leaves, and `ownProfile` answers the profile this copy sends as it pairs.
    explicit LinkTransport(LinkNoticeWiring wiring = {}, OwnProfile ownProfile = {});

    LinkTransport(const LinkTransport&)            = delete;
    LinkTransport& operator=(const LinkTransport&) = delete;

    // Open one end of the engine's named in-process pair. `asDialer` says which copy this is for the
    // tie-break serial_link.h describes, and which side of the pairing it takes: give exactly one of
    // the two ends true. `paired` true treats the far end as accepted and the game as agreed to, as a
    // cable plugged in is, and no profile crosses; false runs the pairing through drain as a dialed TCP
    // peer does, the dialer sending a HELLO with `password`, and its profile, at once. Answers what the
    // engine's open answered.
    [[nodiscard]] retropp::net::Status openInProcess(std::string_view pair, bool asDialer,
                                                     bool paired = true,
                                                     std::string_view password = {});

    // Listen on TCP port `port`, or on one the operating system picks when `port` is 0, on every
    // interface's IPv4 address, and act as the host: drain reads whoever dials in. Answers the port
    // taken - `port` itself, or the operating system's pick - or nothing when it could not be taken.
    [[nodiscard]] std::optional<std::uint16_t> host(std::uint16_t port);

    // Dial `hostName` at `port`, waiting at most kDialTimeout, and act as the joiner: on Ok the host is
    // sent a HELLO carrying `password` and this copy's profile, and drain reads its answer. Answers what
    // the engine's open answered.
    [[nodiscard]] retropp::net::Status dial(std::string_view hostName, std::uint16_t port,
                                            std::string_view password);

    // Accept the held joiner: it is welcomed with the rules of the game and becomes the accepted peer.
    // Does nothing with no joiner held, or with one that has just gone.
    void approve(GameContext& game);

    // Refuse the held joiner as declined. Does nothing with none held.
    void decline();

    // Tell the host that accepted this copy that its player accepts the game. Does nothing with no host
    // accepted and connected.
    void confirm();

    // Give up everything: a fresh link with nothing open, no joiner held, nothing accepted, and the
    // drop detection disarmed. The way a listener or a dial is given up, and the way a copy hangs up on
    // a peer it has: the other copy's next drain sees the connection gone, and this copy reads nothing.
    void reopen();

    // Hang up on everything, as reopen does, and read this copy as unlinked at once
    // (LinkState::linked false) rather than at the next drain. The reset chord calls it before it
    // resets, so a reset always parts two copies: the other copy sees the connection fall and goes
    // to peerLeft, and both reach the connection menu again from two-player Start.
    void hangUp(GameContext& game);

    // The pairing first. A host answers the HELLOs that arrived: one pairingRefusal refuses - against
    // ConnectState::hostKeyed, ConnectState::password and whether the host is busy - is sent REFUSED, and
    // hung up on if it has not gone by kRefusedDrains; and the first it lets through is held until approve
    // or decline, and sent this copy's PROFILE at once. Once the held joiner's own PROFILE has arrived the
    // joiner is shown: LinkState::opponentProfile takes it, ConnectState::joinerKnocking is set and
    // joinerName is filled from where it connected. The host is busy while it holds a joiner or has
    // accepted one, and on every screen but its waiting screen. A held joiner that goes clears
    // joinerKnocking. A joiner reads the host's PROFILE into LinkState::opponentProfile, and then the
    // host's WELCOME, and GameFlowState::twoPlayerRules takes its rules; or its REFUSED -
    // ConnectState::status takes REFUSED_PASSWORD, REFUSED_VERSION, REFUSED_BUSY or DECLINED and the link
    // is reopened; or finds the host gone without a word - NO_ANSWER, and the link is reopened.
    //
    // With nobody held, dialed or accepted after that, LinkState::opponentProfile is cleared.
    //
    // Then LinkState::linked is set from whether the accepted peer is connected, the opponent's field
    // of a round that is over is forgotten (forgetOldOpponentField), and every message the accepted
    // peer sent since the last call is applied in the order it sent them: a CLOCK to onClockArrived, a
    // SHIFT to onShiftArrived, a BOARD to onBoardArrived, a PIECE_LIST to onPieceListArrived, a RULES
    // to onRulesArrived, a FIELD to onFieldArrived, a PAUSE to onPauseArrived, a CONFIRM sets
    // ConnectState::joinerConfirmed, and a LEFT goes to peerLeft.
    //
    // Last, an accepted peer that has gone is accepted no more, so a host takes the next joiner; and when
    // the two had agreed to play, peerLeft runs. They have agreed from the CONFIRM: on the joiner when it
    // is sent, on the host when it arrives.
    void drain(GameContext& game);

    // Send what the protocol queued this tick to the accepted peer - LinkState::outgoing in order, then
    // the garbage block if sendBoard is set, the piece list if sendList is and the round's rules
    // if sendRules is - and clear all four. Then whether this copy holds the round paused, if sendPause is
    // set, and this copy's field, on a tick it crosses (fieldCrossesThisTick). With nothing accepted, or
    // a peer whose outgoing bytes are full, nothing is sent. A pause kept back that way is sent on the
    // next tick, since the other copy would wait on it for good; a field is replaced by the next tick's.
    void send(GameContext& game);

    // Tell the accepted peer that this copy is leaving, at once, outside the tick's queue, while the
    // connection stays up: the peer reads the LEFT as the other copy gone (peerLeft). Does nothing with
    // no peer accepted and connected. The game's own ways out of play hang up instead (hangUp, and the
    // quit to the title screen's reopen).
    void announceLeaving();

    // Whether this copy dialed the other: the joiner, or the in-process end opened as the dialer.
    [[nodiscard]] bool dialed() const noexcept;

    // Whether a peer is accepted. Accepted stays true through a drop until drain reads it.
    [[nodiscard]] bool accepted() const noexcept;

    // The port host() listens on; 0 when this copy is not hosting.
    [[nodiscard]] std::uint16_t listeningPort() const noexcept;

private:
    // A joiner the host has refused, and the drains it still has to go on its own.
    struct Refused {
        int peer       = -1;
        int drainsLeft = kRefusedDrains;
    };

    // One message read this tick, by where it sits in what the peer sent.
    struct Arrival {
        std::uint64_t sequence = 0;
        LinkMessage   message  = LinkMessage::CLOCK;
        std::size_t   index    = 0;  // into that message's arrived span
    };

    [[nodiscard]] bool hostBusy(const GameContext& game) const noexcept;
    void refuse(int peer, std::uint8_t reason);
    void dropRefused();
    void sendHello(std::string_view password);
    void sendProfile(int peer);
    void takeProfile(GameContext& game, const ProfileFrame& frame);
    void pairAsHost(GameContext& game);
    void pairAsJoiner(GameContext& game);
    void applyArrivals(GameContext& game);

    std::optional<retropp::net::Link> link_;
    LinkNoticeWiring                  wiring_;
    OwnProfile                        ownProfile_;
    bool                              hosting_      = false;
    bool                              dialed_       = false;
    bool                              accepted_     = false;
    bool                              agreed_       = false;  // the joiner's CONFIRM has crossed
    bool                              wasConnected_ = false;  // the accepted peer was connected at the last drain
    int                               peer_         = -1;     // the accepted peer's index
    int                               pending_      = -1;     // the joiner's dialed peer, until it is accepted
    int                               knocking_     = -1;     // the joiner the host holds, until it is answered
    std::uint16_t                     port_         = 0;
    std::vector<Refused>              refused_;   // joiners refused and not gone yet
    std::vector<Arrival>              arrivals_;  // reused tick to tick
};

}  // namespace kirpich::systems
