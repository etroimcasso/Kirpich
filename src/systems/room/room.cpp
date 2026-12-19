#include "systems/room/room.h"

#include <algorithm>
#include <utility>

#include "systems/profile_figures.h"  // countMatch

namespace kirpich::systems {

namespace {

// An index of the queue as it reads once the seat at `erased` has gone: -1 when it was that seat.
int indexAfter(int index, int erased) noexcept {
    if (index < 0 || index == erased) {
        return -1;
    }
    return index > erased ? index - 1 : index;
}

}  // namespace

MatchEnd afterSeatLeft(MatchEnd end, int erased, int seatCount) noexcept {
    end.winner = indexAfter(end.winner, erased);
    end.loser  = indexAfter(end.loser, erased);
    end.next   = seatCount >= 2 ? std::optional<int>{1} : std::nullopt;
    return end;
}

Room::Room(LinkedProfile host, int maxPlayers, RoomKind kind) noexcept
    : maxPlayers_(std::clamp(maxPlayers, kRoomPlayersLow, kRoomPlayersHigh)), kind_(kind) {
    seats_.push_back(Seat{.peer = kHostSeat, .profile = std::move(host)});
}

std::optional<int> Room::admit(int peer, const LinkedProfile& profile) {
    if (full() || seatOf(peer)) {
        return std::nullopt;
    }
    seats_.push_back(Seat{.peer = peer, .profile = profile});
    return static_cast<int>(seats_.size()) - 1;
}

bool Room::full() const noexcept { return static_cast<int>(seats_.size()) >= maxPlayers_; }

std::optional<int> Room::seatOf(int peer) const noexcept {
    const auto found =
        std::find_if(seats_.begin(), seats_.end(), [peer](const Seat& seat) { return seat.peer == peer; });
    if (found == seats_.end()) {
        return std::nullopt;
    }
    return static_cast<int>(found - seats_.begin());
}

bool Room::canStart() const noexcept { return !match_ && seats_.size() >= 2; }

std::optional<int> Room::nextChallenger() const noexcept {
    // The match being played is always the first two seats, so the first seat waiting is the one after it.
    const int first = match_ ? 2 : 1;
    if (first >= static_cast<int>(seats_.size())) {
        return std::nullopt;
    }
    return first;
}

std::optional<MatchStart> Room::startMatch() {
    if (!canStart()) {
        return std::nullopt;
    }
    match_ = MatchStart{.masterSeat = 0, .slaveSeat = 1};
    lastMatch_.reset();
    return match_;
}

std::optional<MatchEnd> Room::matchEnded(int winnerSeat) {
    if (!match_ || (winnerSeat != match_->masterSeat && winnerSeat != match_->slaveSeat)) {
        return std::nullopt;
    }
    const int loserSeat = winnerSeat == match_->masterSeat ? match_->slaveSeat : match_->masterSeat;
    countMatch(seats_[static_cast<std::size_t>(winnerSeat)].profile.figures, MatchOutcome::WON);
    countMatch(seats_[static_cast<std::size_t>(loserSeat)].profile.figures, MatchOutcome::LOST);
    Seat      loser     = std::move(seats_[static_cast<std::size_t>(loserSeat)]);
    seats_.erase(seats_.begin() + loserSeat);
    seats_.push_back(std::move(loser));
    match_.reset();

    // The match is the first two seats, so with the loser gone from among them the winner is first.
    standing_  = 0;
    lastMatch_ = MatchEnd{.winner = 0,
                          .loser  = static_cast<int>(seats_.size()) - 1,
                          .next   = nextChallenger()};
    return lastMatch_;
}

std::optional<Room::Departure> Room::depart(int peer) {
    const std::optional<int> seat = seatOf(peer);
    if (!seat || peer == kHostSeat) {
        return std::nullopt;
    }
    departures_.push_back(seats_[static_cast<std::size_t>(*seat)].profile);
    seats_.erase(seats_.begin() + *seat);

    Departure departure{.seat = *seat};
    if (match_ && (*seat == match_->masterSeat || *seat == match_->slaveSeat)) {
        // The other player of the two is first now, whichever of the two left. Its copy counts the match as
        // abandoned: a match, and neither won nor lost.
        countMatch(seats_.front().profile.figures, MatchOutcome::ABANDONED);
        match_.reset();
        standing_  = 0;
        lastMatch_ = MatchEnd{.winner = 0, .loser = -1, .next = nextChallenger()};
        departure.ended = lastMatch_;
        return departure;
    }

    if (standing_) {
        standing_ = *standing_ == *seat ? std::nullopt : std::optional<int>{indexAfter(*standing_, *seat)};
    }
    if (lastMatch_) {
        lastMatch_ = afterSeatLeft(*lastMatch_, *seat, static_cast<int>(seats_.size()));
    }
    return departure;
}

std::vector<LinkedProfile> Room::takeDepartures() { return std::exchange(departures_, {}); }

RoomState roomStateOf(const Room& room) {
    RoomState state{.inRoom     = true,
                    .hosting    = true,
                    .ownSeat    = room.seatOf(kHostSeat).value_or(0),
                    .maxPlayers = room.maxPlayers(),
                    .kind       = room.kind(),
                    .standing   = room.standing(),
                    .canStart     = room.canStart(),
                    .matchPlaying = room.match().has_value(),
                    .lastMatch  = room.lastMatch()};
    state.roster.reserve(room.seats().size());
    for (const Seat& seat : room.seats()) {
        state.roster.push_back(seat.profile);
    }
    return state;
}

}  // namespace kirpich::systems
