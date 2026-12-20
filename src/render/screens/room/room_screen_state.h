#pragma once

// What a room's screens are showing: how far the lobby's roster is scrolled, how the match this copy has just
// played ended, whether it has been shown the room's tie-breaker or end, the host's row on the choice screen,
// what the Room menu is showing, and where the next match's handshake stands.
//
// This is the screens' own state, not the room's. Who is seated and what the host has told this copy are in
// state/room_state.h. It is a GameContext member of its own, because the screens own their whole state space
// in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below
// (GameContext::reset), and so do leaving the lobby and a player's way onto the end-of-match screen
// (enterRoomResult, render/screens/room/room_screens.h).

#include <cstdint>
#include <optional>
#include <vector>

#include <kirpich/game_state.h>

#include "state/player_profile.h"  // LinkedProfile
#include "state/room_state.h"      // MatchEnd, RoomState

namespace kirpich {

// What the Room menu shows: the seats' cards; on the host, a card's own menu, opened by A on the card; and the
// host's menu for the room, opened by Start on the cards.
enum class RoomMenuView : std::uint8_t { CARDS, CARD_MENU, HOST_MENU };

// The question the Room menu is asking, under its heading: remove the player whose card the card menu is for, end
// an Endless room's game, or close the room.
enum class RoomMenuAsk : std::uint8_t { REMOVE, END, CLOSE };

// The card menu's rows, top to bottom. REMOVE_PLAYER is not always offered (cardMenuOffersRemove).
enum class RoomCardMenuRow : std::uint8_t { VIEW_PROFILE, REMOVE_PLAYER };

// The host's menu's rows, top to bottom. Each is offered only while it can act (hostMenuOffersEnd,
// hostMenuOffersClose); the rows offered stand in this order from the top.
enum class RoomHostMenuRow : std::uint8_t { END_GAME, CLOSE_ROOM };

// The Room menu's own state.
struct RoomMenuState;

// Whether the menu is over the host's own paused round (RoomMenuState::returnTo is TWO_PLAYER_GAME). There it
// offers only what leaves the match to be played out: each card's `view profile`, and the host's `end game`.
[[nodiscard]] constexpr bool menuOverOwnRound(const RoomMenuState& menu) noexcept;

// Whether the card menu for seat `seat` offers `remove player`: on the host, for every seat but its own, and not
// over its own round.
[[nodiscard]] constexpr bool cardMenuOffersRemove(const RoomState& room, const RoomMenuState& menu, int seat) noexcept;

// Whether the host's menu offers `end game`: in an Endless room while a match is being played, which it marks the
// room's last, and between matches once one has been won, which ends the room with its standing winner.
[[nodiscard]] constexpr bool hostMenuOffersEnd(const RoomState& room) noexcept {
    return room.kind == RoomKind::ENDLESS && (room.matchPlaying || room.standing.has_value());
}

// Whether the host's menu offers `close room`: everywhere but over the host's own round.
[[nodiscard]] constexpr bool hostMenuOffersClose(const RoomMenuState& menu) noexcept;

// How many rows the host's menu has - none over the host's own round in a Series or a Knockout, where Start on
// the cards does nothing - where `row` stands among them, counted from the top, and which row stands at `index`.
[[nodiscard]] constexpr int hostMenuRowCount(const RoomState& room, const RoomMenuState& menu) noexcept;
[[nodiscard]] constexpr int hostMenuRowIndex(const RoomState& room, RoomHostMenuRow row) noexcept {
    return row == RoomHostMenuRow::CLOSE_ROOM && hostMenuOffersEnd(room) ? 1 : 0;
}
[[nodiscard]] constexpr RoomHostMenuRow hostMenuRowAt(const RoomState& room, int index) noexcept {
    return index == 0 && hostMenuOffersEnd(room) ? RoomHostMenuRow::END_GAME : RoomHostMenuRow::CLOSE_ROOM;
}

// The Room menu's own state.
struct RoomMenuState {
    RoomMenuView view = RoomMenuView::CARDS;

    // The seat whose card the cursor is on, and the seat of the first of the two cards shown.
    std::uint8_t cursor = 0;
    std::uint8_t first  = 0;

    // The card menu's row and the host's menu's row.
    RoomCardMenuRow cardRow = RoomCardMenuRow::VIEW_PROFILE;
    RoomHostMenuRow hostRow = RoomHostMenuRow::END_GAME;

    // The screen the menu was opened from, which B returns to: ROOM_LOBBY, SPECTATING, or TWO_PLAYER_GAME for the
    // host's paused round.
    GameState returnTo = GameState::ROOM_LOBBY;

    // The question being asked, while RoomScreenState::asking is set on the menu.
    RoomMenuAsk ask = RoomMenuAsk::REMOVE;

    // How many seats the room held when the menu last looked. Fewer now means a player has left, and every seat
    // behind theirs has moved up: the card menu, a question about removing a player and another player's
    // profile, each of which names a seat, give way to the cards.
    std::uint8_t seats = 0;

    friend constexpr bool operator==(const RoomMenuState&, const RoomMenuState&) = default;
};

constexpr bool menuOverOwnRound(const RoomMenuState& menu) noexcept {
    return menu.returnTo == GameState::TWO_PLAYER_GAME;
}
constexpr bool cardMenuOffersRemove(const RoomState& room, const RoomMenuState& menu, int seat) noexcept {
    return room.hosting && seat != room.ownSeat && !menuOverOwnRound(menu);
}
constexpr bool hostMenuOffersClose(const RoomMenuState& menu) noexcept { return !menuOverOwnRound(menu); }
constexpr int  hostMenuRowCount(const RoomState& room, const RoomMenuState& menu) noexcept {
    return (hostMenuOffersEnd(room) ? 1 : 0) + (hostMenuOffersClose(menu) ? 1 : 0);
}

struct RoomScreenState {
    // The first of the roster's rows the lobby shows: 0 shows the queue from its front.
    std::uint8_t scroll = 0;

    // The host's lobby shows the page above its roster - where the room can be reached - in place of the roster.
    bool connectionShown = false;

    // The mouse is over the picture, so the back arrow is drawn (mouseHereNow, systems/back_button.h).
    bool mouseHere = false;

    // The screen is asking a question, and the answer the cursor is on. It opens on "no". The lobby, the
    // tie-breaker screen and a joiner's choice screen ask whether to leave the room - for the host, to close it;
    // the Room menu asks the question RoomMenuState::ask names.
    bool asking    = false;
    bool answerYes = false;

    // This copy played the match that has just ended, and whether it won it. A seated player who watched it
    // played neither.
    bool played = false;
    bool won    = false;

    // This copy has still to tell the room's host how its match ended (RoomWiring::report). Set on the way onto
    // the end-of-match screen, and cleared on the first frame of it or of Room Updates.
    bool reportOwed = false;

    // This copy's protocol has still to return to boot for the next match's handshake. Set on the way onto a
    // room's end-of-match screen, and done on the first frame of it or of Room Updates, whichever comes up
    // first: by then the master's last barrier code, which the slave is waiting on to leave the match, has gone
    // out.
    bool protocolResetOwed = false;

    // This copy has been shown Room Updates for the match that has just ended, which comes up by itself, ahead of
    // the end-of-match screen, while anyone has left since the last match ended.
    bool updatesShown = false;

    // This copy has been shown the end of the last match (RoomState::lastMatch), so the lobby does not bring it
    // there again. Cleared once no match has ended since the last one started.
    bool resultShown = false;

    // This copy has been taken on to the tie-breaker screen or the choice screen for the room as it stands, so
    // the lobby does not bring it there again - a seated player who does not play the tie-breaker waits for it
    // on the lobby. Cleared when a match ends and when the room is playing again.
    bool endShown = false;

    // The host's row on the choice screen: `close room`, or `play again` while false.
    bool chooseClose = false;

    // This copy has taken up the match the host started (RoomState::matchStart): its opponent is named, and
    // the handshake is under way.
    bool matchTaken = false;

    // This copy clocks the next match's handshake and has clocked it, and is waiting for the answer.
    bool handshakeClocked = false;

    // The last match's end and the departures told with it, as the end-of-match screen and Room Updates show them:
    // kept from RoomState::lastMatch and RoomState::departures while those hold them, since the next match's start
    // empties both, and a copy that does not play it stays on the screen it is on until the match's round reaches
    // it. The screens read the room's own while it holds them, and these after.
    std::optional<MatchEnd>    shownMatch{};
    std::vector<LinkedProfile> shownDepartures{};

    // The Room menu: what it shows, where its cursors are, and the screen it returns to. Kept while another
    // player's profile, opened from it, is up, so the menu comes back as it was.
    RoomMenuState menu{};

    // Frames the room's screens have run since this state was last reset; the host's lobby announces the room
    // on every kAnnounceEveryTicks-th of them (systems/link_discovery.h).
    std::uint32_t tick = 0;

    void reset() { *this = RoomScreenState{}; }

    friend constexpr bool operator==(const RoomScreenState&, const RoomScreenState&) = default;
};

}  // namespace kirpich
