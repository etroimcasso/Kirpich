#pragma once

// The cable, carried by the engine's link: the twenty-three messages copies of the game exchange, and the
// adapter that moves them between a retropp::net::Link and the game's state.
//
// Five of the messages pair two copies before anything else crosses. A joiner that has dialed sends
// HELLO, carrying its password (spaces when none) and its wire version. The host answers REFUSED at once
// when the version differs (kRefusedVersion), when it has a joiner already or is not on its waiting
// screen (kRefusedBusy; a room's host is never busy), when its room has every seat taken (kRefusedFull), or
// when the password is not its own (kRefusedPassword), and hangs up on it; pairingRefusal is that verdict, in
// that order. A joiner it does not refuse is held, with no answer, until the host's player gives one:
// approve() accepts it with
// WELCOME, which carries the rules of the game (state/game_rules.h) and, from a room, the room's kind, how
// many are seated and how many it holds; and decline() refuses it (kRefusedDeclined). CONFIRM is the
// joiner's own answer to the WELCOME: its player accepts the game. From there the two have agreed to play,
// and a copy that goes has left a game; one that goes before it has not.
//
// PROFILE is the fifth, and crosses both ways before either player has answered: it says who is playing.
// A joiner sends its own right behind its HELLO, and a host sends its own to a joiner the moment it holds
// it, so each copy can show the other's player while it asks its own. Neither is sent again.
//
// Six are the two-player protocol's. Two make up a transfer (systems/serial_link.h): a CLOCK is the
// byte a master shifts out, and a SHIFT is the byte the other side's shift register held, sent back as
// the reply. Two carry the round start's bulk transfer whole: BOARD is the master's ten rows of starting
// garbage, and PIECE_LIST is the 256 pieces both sides play. RULES carries the round's heart rule and
// the game's rules - the ghost piece and the wins that take a match - from the master, which sends them
// at the end of the tick that laid the round. LEFT says this copy is leaving the link though the
// connection stays up - its reset sends it. They cross only with the accepted peer.
//
// Two are no part of the protocol, and go to the accepted peer. PAUSE says that this copy has started
// holding the round paused or has stopped (systems/two_player_round.h). FIELD is this copy's field as the
// other draws it beside its own (systems/opponent_field.h), sent once a tick while the round is on screen.
//
// The last ten are a room's (systems/room/room.h). A host serving a room (serveRoom) holds every joiner
// that passes in a line and seats each that confirms; each member is sent ROOM - its own seat, the room's
// maximum and mode, the standing winner, a Series' games and the games played, where the room stands toward
// its end and who won it - and a SEAT for every seat, carrying its player and their series score and
// whether they are out of a Knockout's play, which make up its roster; and it is sent the SEAT of each
// player seated after it and a SEAT_LEFT for each who leaves. The host sends the whole roster again
// whenever the queue moves at a match's end, when a player's leaving ends the room or its tie-breaker, and
// when the host plays again (restartRoom). MATCH_START tells every member a match is
// starting, and each of its two players whom it plays and whether it clocks. A player reports the match's
// end with RESULT, and the first report ends it: every member is sent the departures since the last end,
// one DEPARTED each, and MATCH_END. The other player's report, owed still, is used up when it arrives; one
// that arrives after the next match has started is dropped, never ending that match. OPPONENT_LEFT tells a
// player its opponent left the room mid-match, which makes it the winner (opponentLeftRoom,
// systems/link_notice.h). When the host plays a match, its opponent is its accepted peer, as a Host Game's
// joiner is; when two joiners play, every CLOCK, SHIFT, BOARD, PIECE_LIST, RULES, PAUSE and FIELD one sends
// crosses through the host to the other, unchanged and in the order it was sent, and the host's own protocol
// reads none of them. A player reports on the frame after its last barrier code, so what it sent before its
// report still reaches the other player when the report ends the match: the relay passes it on before the
// reports are read, and a playing host's copy still applies what its opponent sent before reporting.
//
// Every seated member who does not play the match watches it (systems/spectate.h). SCREEN is one player's
// whole screen, ScreenFrame: the master's while its round is up, and the winner's - whichever player won - while
// its victory screen is up at the match's end (screenCrossesThisTick). A joiner playing a room's match sends it
// to the host on each tick it crosses and has changed, and it never crosses to the other player. The host keeps
// the match's newest screen - its own when it is the one crossing - and once the winner's victory screen has
// arrived, no round screen replaces it (onScreenArrived). It sends every watcher that screen and the
// challenger's newest field - its own when it plays that part - each on a tick it has changed since the
// watchers were last sent it (feedWatchers). A player seated while a match is being
// played is sent MATCH_START with no opponent, then the newest screen and field, so it watches from where
// the match stands.
//
// REMOVED tells a member the host has removed its player from the room (removeFromRoom); the member goes to
// its notice (removedByHost, systems/link_notice.h) and hangs up. The host ends an Endless room with
// endRoom, which sends every member the room, over.
//
// On the wire each message is the engine's three-byte header and then its fields: a CLOCK, SHIFT,
// LEFT, REFUSED, CONFIRM, PAUSE, SEAT_LEFT, OPPONENT_LEFT, RESULT or REMOVED is four bytes, a RULES six, a
// MATCH_START five, a MATCH_END six, a WELCOME nine, a ROOM or a DEPARTED eleven, a HELLO 20, a BOARD 103, a
// PROFILE 151, a SEAT 155, a FIELD 199, a PIECE_LIST 259 and a SCREEN 611.
//
// LinkState::linked reads true while a peer is accepted and connected. The other copy leaving a game
// both had agreed to reaches the game as peerLeft (systems/link_notice.h), called by drain when a LEFT
// arrives or when the accepted peer's connection falls. Nothing is accepted once the connection has
// fallen, and a host on its waiting screen takes the next joiner that dials in. A room's host reads a
// member's LEFT or its fallen connection as the member leaving the room.
//
// What the accepted peer sends is applied in the order it was sent, and at most one CLOCK or SHIFT a drain:
// a second one, and everything sent after it, waits for the next drain. The game's handlers read one
// transfer a tick - a byte that arrived is read before the next can overwrite it, as the cable's single
// shift register has it - so two bytes the network delivers together still reach them a tick apart. What
// waits from a peer this copy no longer talks to is dropped, and so is everything that waits when the link
// reopens.
//
// The host owns one LinkTransport. The connect screens reach it through their wiring
// (render/screens/connect/connect.h): host() listens, dial() dials, approve() and decline() answer the
// held joiner, confirm() accepts the game a host welcomed this copy to, and reopen() hangs up; the
// reset chord hangs up through hangUp(), which also reads this copy as unlinked at once. Hosting a room
// calls host() and then serveRoom() (ConnectWiring::hostRoom); the room's screens start a match with
// startRoomMatch(), report its end with reportResult(), play again with restartRoom(), remove a player with
// removeFromRoom() and end an Endless room with endRoom() through their own wiring
// (render/screens/room/room_screens.h). The frame calls it three times a tick, around the dispatch:
//
//     transport.holdOpen(...);  // a room's host: whether its screen can ask about a joiner
//     transport.drain(game);    // the pairing, then what has arrived, one transfer at most, into the protocol
//     dispatcher.tick(game, held, typed);
//     kirpich::systems::linkBeat(game);
//     transport.send(game);     // what this tick queued, then the field and the screen, to that peer
//
// The host's reset closure calls announceLeaving before it resets, or reopen on a connect screen, where
// the other copy is waiting on this one's answer; quitting a two-player round to the title screen calls
// reopen, which closes the connection. Nothing else reads or writes the link: the state handlers see
// only MultiplayerState, LinkState, ConnectState and RoomState.

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

#include "state/game_rules.h"  // kDefaultWins
#include "render/screens/connect/connect_state.h"  // kPasswordLimit
#include "retropp/messages.h"
#include "state/player_profile.h"  // LinkedProfile, kUsernameLength, kProfileIconBytes
#include "state/room_state.h"      // RoomKind, kNoRoomKind
#include "systems/game_context.h"
#include "systems/link_notice.h"  // LinkNoticeWiring
#include "systems/room/room.h"

namespace kirpich::systems {

// How many cells the round start's garbage block holds - ten rows of ten, top row first - and how many
// entries the shared piece list holds.
inline constexpr std::size_t kBoardBlockCells  = 100;
inline constexpr std::size_t kPieceListEntries = 256;

// The game's messages, as the engine's link names them.
enum class LinkMessage : std::uint8_t {
    CLOCK, SHIFT, BOARD, PIECE_LIST, RULES, LEFT, HELLO, WELCOME, REFUSED, FIELD, PAUSE,
    CONFIRM, PROFILE, SEAT, SEAT_LEFT, ROOM, MATCH_START, MATCH_END, DEPARTED, OPPONENT_LEFT, RESULT,
    SCREEN, REMOVED,
};

// Why a copy is leaving the link, as a LEFT carries it (announceLeaving).
inline constexpr std::uint8_t kLeftByReset = 1;

// The version of the messages above. Raised whenever a message's fields or the protocol change; two
// copies whose versions differ do not pair.
inline constexpr std::uint8_t kLinkWireVersion = 13;

// The places a HELLO's password holds: the password field's.
inline constexpr std::size_t kPasswordWire = kPasswordLimit;

// Why a host refused a joiner (RefusedFrame::reason).
inline constexpr std::uint8_t kRefusedPassword = 1;
inline constexpr std::uint8_t kRefusedVersion  = 2;
inline constexpr std::uint8_t kRefusedBusy     = 3;
inline constexpr std::uint8_t kRefusedDeclined = 4;
inline constexpr std::uint8_t kRefusedFull     = 5;

// A seat a room's message names none of: no standing winner, no loser, no next challenger, no opponent.
inline constexpr std::uint8_t kNoSeat = 0xFF;

// Why the player this copy was playing in a room is gone, as an OPPONENT_LEFT carries it.
inline constexpr std::uint8_t kLeftTheRoom = 1;

// Why a room's host is hanging up on a member, as a REMOVED carries it: the member's player removed, or the room
// closed (stopHosting), which hangs up on everyone.
inline constexpr std::uint8_t kRemovedByHost = 1;
inline constexpr std::uint8_t kRoomClosed    = 2;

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
    std::uint8_t kind       = kNoRoomKind;  // a room's RoomKind, or kNoRoomKind for a Host Game
    std::uint8_t count      = 0;            // a room's players seated, the host included
    std::uint8_t maxPlayers = 0;            // and the most it seats
};
struct RefusedFrame {
    std::uint8_t reason = 0;  // kRefusedPassword, kRefusedVersion, kRefusedBusy, kRefusedDeclined or kRefusedFull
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

// A seat of a room and who holds it: the seat, and the player's profile field by field as a PROFILE carries it.
struct SeatFrame {
    std::uint8_t                                seat = 0;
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
    std::uint8_t                                seriesWins        = 0;      // the seat's RoomSeatStanding
    std::uint8_t                                seriesLosses      = 0;
    bool                                        eliminated        = false;
};
struct SeatLeftFrame {
    std::uint8_t seat = 0;  // the seat whose player has left; every seat behind it moves up one
};
// The room as one member sees it: the member's own seat, the room's maximum and mode, the standing winner's
// seat (kNoSeat before the first match ends), a Series' games, the matches played toward the room's end, the
// room's RoomPhase, and the seat of the player who won it (kNoSeat while it is not over, or they have gone).
// A member's roster starts over at each ROOM, and the SEATs behind it fill it.
struct RoomFrame {
    std::uint8_t ownSeat     = 0;
    std::uint8_t maxPlayers  = 0;
    std::uint8_t kind        = static_cast<std::uint8_t>(RoomKind::ENDLESS);
    std::uint8_t standing    = kNoSeat;
    std::uint8_t games       = 0;
    std::uint8_t gamesPlayed = 0;
    std::uint8_t phase       = static_cast<std::uint8_t>(RoomPhase::PLAYING);
    std::uint8_t winner      = kNoSeat;
};
// A match is starting: the seat this member plays against, kNoSeat for a member not playing it, and whether
// this member clocks the handshake as the master.
struct MatchStartFrame {
    std::uint8_t opponentSeat = kNoSeat;
    bool         clocks       = false;
};
// A match has ended, in seats of the queue as the host last sent it: the winner, the loser (kNoSeat when the
// loser left the room), and the next challenger (kNoSeat when there is none).
struct MatchEndFrame {
    std::uint8_t winner = 0;
    std::uint8_t loser  = kNoSeat;
    std::uint8_t next   = kNoSeat;
};
// A player who has left the room: the name they played under, eight spaces when they had none.
struct DepartedFrame {
    std::array<char, kUsernameLength> name{};
};
struct OpponentLeftFrame {
    std::uint8_t reason = kLeftTheRoom;
};
// A player's report to the room's host that the match they played has ended, and whether they won it.
struct ResultFrame {
    bool won = false;
};
// The room's host has removed this member's player from the room, and why.
struct RemovedFrame {
    std::uint8_t reason = kRemovedByHost;
};

// A profile as its frame, and a frame that arrived as a profile. A count of achievements past what the
// field holds is sent as the most it holds. A name is read through usernameFromBytes, so whatever arrives
// is a username this copy can draw, or none.
[[nodiscard]] ProfileFrame  profileFrame(const LinkedProfile& profile) noexcept;
[[nodiscard]] LinkedProfile linkedProfileOf(const ProfileFrame& frame) noexcept;

// A seat, its player and where they stand as a SEAT carries them; a SEAT that arrived as its player, read the
// way linkedProfileOf reads a profile; and the standing it carries.
[[nodiscard]] SeatFrame        seatFrame(std::uint8_t seat, const LinkedProfile& profile,
                                         const RoomSeatStanding& standing = {}) noexcept;
[[nodiscard]] LinkedProfile    linkedProfileOf(const SeatFrame& frame) noexcept;
[[nodiscard]] RoomSeatStanding standingOf(const SeatFrame& frame) noexcept;

// This copy's own profile as it is sent to the other: called when a HELLO goes out and when a joiner is
// held, so the figures are the ones that stand at the pairing. Unset, a default LinkedProfile is sent - no
// username, no icon, every figure zero.
using OwnProfile = std::function<LinkedProfile()>;

// The twenty-three messages and their wire formats, one row each. A FIELD's struct is FieldFrame and a
// SCREEN's is ScreenFrame (state/link_state.h).
[[nodiscard]] retropp::net::MessageMap linkMessages();

// The host's verdict on a joiner's HELLO: nothing to let it through to the host's player, or the reason to
// refuse it. The version is checked first, then whether the host is busy, then whether its room is full,
// then - only for a host that wants one - the password. Passwords compare in lowercase with trailing spaces
// ignored, so the HELLO's padding and the field's own spaces never decide it.
[[nodiscard]] std::optional<std::uint8_t> pairingRefusal(const HelloFrame& hello, bool hostKeyed,
                                                         std::string_view hostPassword,
                                                         bool busy, bool full = false) noexcept;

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

    // Stop hosting: while this copy serves a room, every member - seated, or welcomed and deciding - is sent
    // REMOVED with kRoomClosed first, so their copies read the room closed rather than a dropped link; then
    // reopen(). The link writes what was sent on its way out. A Host Game, a dial and a room's host's quit, reset
    // or closing of the game hang up with no word, and the other copies read a dropped link.
    void stopHosting();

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
    // A host serving a room runs the room's pairing in place of all that (serveRoom), and keeps
    // LinkState::opponentProfile as its screens last set it.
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
    // A joiner in a room applies the room's messages in the same order: ROOM starts its roster over, SEAT
    // fills a seat, SEAT_LEFT erases one, MATCH_START and MATCH_END and each DEPARTED are kept in RoomState,
    // and OPPONENT_LEFT goes to opponentLeftRoom. A MATCH_START that names no opponent sets
    // RoomState::watching, and one that names one and every MATCH_END clear it (setWatching); while it is set,
    // a FIELD goes to onWatchedFieldArrived in place of onFieldArrived. A SCREEN goes to onScreenArrived. A
    // REMOVED goes to removedByHost, and the link is reopened at once, with whatever still waits dropped. The
    // host, playing a match as its master, also keeps the challenger's FIELD as the watched match's field.
    //
    // Last, an accepted peer that has gone is accepted no more, so a host takes the next joiner; and when
    // the two had agreed to play, peerLeft runs. They have agreed from the CONFIRM: on the joiner when it
    // is sent, on the host when it arrives.
    void drain(GameContext& game);

    // Send what the protocol queued this tick to the accepted peer - LinkState::outgoing in order, then
    // the garbage block if sendBoard is set, the piece list if sendList is and the round's rules
    // if sendRules is - and clear all four. Then whether this copy holds the round paused, if sendPause is
    // set, and this copy's field, on a tick it crosses (fieldCrossesThisTick). Last, a joiner playing a room's
    // match as its master sends its screen (screenFrame) on a tick it crosses (screenCrossesThisTick) and
    // differs from the last screen sent. With nothing accepted, or a peer whose outgoing bytes are full,
    // nothing is sent. A pause or a screen kept back that way is sent on the next tick, since the other copy
    // would wait on a pause for good and a watcher would keep a screen that has gone; a field is replaced by
    // the next tick's.
    void send(GameContext& game);

    // Tell the accepted peer that this copy is leaving, at once, outside the tick's queue, while the
    // connection stays up: the peer reads the LEFT as the other copy gone (peerLeft). Does nothing with
    // no peer accepted and connected. The game's own ways out of play hang up instead (hangUp, and the
    // quit to the title screen's reopen).
    void announceLeaving();

    // ── A room ─────────────────────────────────────────────────────────────────────────────────────

    // Seat this host's joiners in `room`, which the caller holds for as long as this transport serves it,
    // and run the room through drain: joiners are held in the order they pass pairingRefusal - a room with
    // as many seated, held or welcomed as it holds refuses with kRefusedFull - and the front one is shown to
    // the host's player (ConnectState::joinerKnocking, LinkState::opponentProfile) only while holdOpen
    // says the host's screen can ask. A welcomed joiner is seated when its CONFIRM arrives. Every member's
    // copy of the room is kept as the host's is (RoomState). Call after host() or openInProcess; reopen
    // ends it.
    void serveRoom(Room& room);

    // Whether the room's host is on a screen that can ask its player about a joiner: the room's five screens
    // and the approval raised over one of them. The frame sets it before every drain.
    void holdOpen(bool open) noexcept;

    // Start the room's next match: every member is told it is starting (MATCH_START) and the two players
    // which seat they play and which of them clocks. When the host plays, its opponent becomes the
    // accepted peer, as a Host Game's joiner is; otherwise every message one player sends the other crosses
    // through this host unchanged and in order until the match ends, and the host's own copy watches it.
    // Every other member watches it, fed by drain until it ends. Answers whether a match started.
    bool startRoomMatch(GameContext& game);

    // Play again in a room that is over - a Series or a Knockout that has ended, or an Endless room the host
    // ended (endRoom): the room puts every seat back in the order they arrived with the scores cleared
    // (Room::restart), every member is sent the room as it now stands - its phase playing again - and the
    // host's own copy is kept as the host's room is. Does nothing while this copy serves no room.
    void restartRoom(GameContext& game);

    // This copy's match in a room has ended, and whether it won: a joiner reports it to the host (RESULT);
    // the host, playing, ends the room's match. The first report of a match ends it, the winner standing and
    // the loser going to the back, and every member is sent the queue as it now stands, the players who
    // have left since the last match ended (DEPARTED), and the end (MATCH_END). A report from a match the
    // next has followed is dropped.
    void reportResult(GameContext& game, bool won);

    // Remove the player at `seat` from the room this copy serves: their copy is sent REMOVED, and the host
    // hangs up on it after kRefusedDrains, as on a refused joiner, so the message reaches it first. The player
    // leaves the room at once, by every path a leaving player takes (Room::depart): every member is told, a
    // match they were playing ends with the other player the winner, and their name is told with the next
    // match's end. Their connection falling afterward is not read as a second departure. Does nothing for the
    // host's own seat, a seat the room does not hold, or while this copy serves no room.
    void removeFromRoom(GameContext& game, int seat);

    // End the room this copy serves where it stands, the way the host ends an Endless room (Room::end): with
    // a standing winner seated and no match being played, the room is over with the standing winner its
    // winner, every member is sent the room as it now stands, and the host's own copy is kept as the host's
    // room is. Does nothing otherwise, or while this copy serves no room.
    void endRoom(GameContext& game);

    // Mark the match being played in the room this copy serves the room's last, or take the mark back
    // (Room::markLast): in an Endless room while a match is being played. Nothing is sent - nobody is told - and
    // the host's own copy reads the mark (RoomState::lastGame). The room ends when that match ends, as a Series
    // ends at its last game: every member is sent the room, over, with the match's end. Does nothing otherwise,
    // or while this copy serves no room.
    void markLastGame(GameContext& game, bool last);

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

    // A message the accepted peer sent, waiting to be applied, and the peer it came from.
    using PeerMessage = std::variant<ClockFrame, ShiftFrame, BoardFrame, PieceListFrame, RulesFrame, LeftFrame,
                                     FieldFrame, PauseFrame, ConfirmFrame, SeatFrame, SeatLeftFrame, RoomFrame,
                                     MatchStartFrame, MatchEndFrame, DepartedFrame, OpponentLeftFrame, ScreenFrame,
                                     RemovedFrame>;
    struct Waiting {
        int         peer = -1;
        PeerMessage message;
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
    void readArrivals(int peer);
    void applyWaiting(GameContext& game, int peer);
    void apply(GameContext& game, const PeerMessage& message);

    // A member of the room this host serves: a joiner welcomed, and seated once its CONFIRM arrives.
    struct Member {
        int  peer   = -1;
        bool seated = false;
    };

    [[nodiscard]] bool roomFull() const noexcept;
    void serveAsRoom(GameContext& game);
    void showFrontJoiner(GameContext& game);
    void seat(GameContext& game, int peer);
    void departRoom(GameContext& game, int peer);
    void finishMatch(GameContext& game, int winnerSeat);
    void stopPlaying();
    void sendRoster(int peer);
    void sendRosterToAll();
    void sendMatchEnd(GameContext& game, const MatchEnd& end);
    void relayFrom(GameContext& game, int from, int to);
    void discardProtocol(int peer);
    void syncRoom(GameContext& game);
    void applySeatLeft(GameContext& game, int seat);
    void feedWatchers(GameContext& game);
    void endWatching(GameContext& game);
    [[nodiscard]] bool isRefused(int peer) const noexcept;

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
    std::deque<Waiting>               waiting_;   // what a peer this copy talks to sent, in order, not applied yet
    std::optional<ScreenFrame>        lastScreenSent_;  // the screen this copy last sent as a room match's master

    // The room this host serves, while it serves one.
    Room*                        room_     = nullptr;
    bool                         holdOpen_ = false;
    std::vector<int>             held_;      // joiners a room holds, in the order they passed
    int                          shown_ = -1;  // the held joiner shown to the host's player
    std::vector<Member>          members_;   // joiners a room has welcomed
    std::map<int, LinkedProfile> profiles_;  // every profile arrived from a peer still here, by peer: a room's held
                                             // joiners' and members', and one read before its peer's HELLO
    std::optional<std::pair<int, int>> relay_;  // the two peers of a match crossing through this host

    // The host's opponent in a match its opponent's report ended while the host's own copy was still in it: what
    // the opponent sent before that report - the master's last barrier code among it - is still applied to the
    // host's copy, though nothing more is sent to it or read from it. -1 when there is none.
    int finishedOpponent_ = -1;

    // The match being played: its master's peer and its challenger's, kHostSeat for the host's own. The
    // watchers are every other seated member. And what the watchers were last sent of it.
    std::optional<std::pair<int, int>> matchPeers_;
    std::optional<ScreenFrame>         lastWatchedScreen_;
    std::optional<FieldFrame>          lastWatchedField_;

    // The reports a room's match is owed: the peer of each of its two players, kHostSeat for the host's own.
    // A report owed for a match that has since been followed by another is late, and is dropped when it
    // arrives, so it never ends the match after it.
    std::vector<int> owedReports_;
    std::vector<int> lateReports_;
    [[nodiscard]] bool takeReport(int peer);  // whether the report from `peer` is the current match's
};

}  // namespace kirpich::systems
