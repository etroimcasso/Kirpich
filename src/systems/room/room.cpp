#include "systems/room/room.h"

#include <algorithm>
#include <limits>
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

// One more in a series count, which stops at its largest value.
void countOne(std::uint8_t& count) noexcept {
    if (count < std::numeric_limits<std::uint8_t>::max()) {
        ++count;
    }
}

}  // namespace

MatchEnd afterSeatLeft(MatchEnd end, int erased, int seatCount) noexcept {
    end.winner = indexAfter(end.winner, erased);
    end.loser  = indexAfter(end.loser, erased);
    end.next   = seatCount >= 2 ? std::optional<int>{1} : std::nullopt;
    return end;
}

Room::Room(LinkedProfile host, int maxPlayers, RoomKind kind, int games) noexcept
    : maxPlayers_(std::clamp(maxPlayers, kRoomPlayersLow, kRoomPlayersHigh)),
      kind_(kind),
      games_(std::clamp(games, kGamesLow, kGamesHigh)) {
    seats_.push_back(Seat{.peer = kHostSeat, .profile = std::move(host), .arrival = 0});
}

std::optional<int> Room::admit(int peer, const LinkedProfile& profile) {
    if (full() || seatOf(peer)) {
        return std::nullopt;
    }
    // A Knockout's field is set when its first match starts: a player who arrives after that waits out of
    // play until the host plays again.
    const bool heldOut = kind_ == RoomKind::KNOCKOUT && (match_ || gamesPlayed_ > 0);
    seats_.push_back(Seat{.peer     = peer,
                          .profile  = profile,
                          .standing = RoomSeatStanding{.eliminated = heldOut},
                          .arrival  = nextArrival_++});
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

bool Room::canStart() const noexcept { return !match_ && phase_ != RoomPhase::OVER && inPlayCount() >= 2; }

std::optional<int> Room::nextChallenger() const noexcept {
    // The match being played is always the first two seats, so the first seat waiting is after it.
    for (int seat = match_ ? 2 : 1; seat < static_cast<int>(seats_.size()); ++seat) {
        if (!seats_[static_cast<std::size_t>(seat)].standing.eliminated) {
            return seat;
        }
    }
    return std::nullopt;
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
    Seat&     won       = seats_[static_cast<std::size_t>(winnerSeat)];
    Seat&     lost      = seats_[static_cast<std::size_t>(loserSeat)];
    countMatch(won.profile.figures, MatchOutcome::WON);
    countMatch(lost.profile.figures, MatchOutcome::LOST);
    switch (kind_) {
    case RoomKind::KNOCKOUT:
        lost.standing.eliminated = true;
        ++gamesPlayed_;
        break;
    case RoomKind::SERIES:
        countOne(won.standing.seriesWins);
        countOne(lost.standing.seriesLosses);
        if (phase_ == RoomPhase::TIE_BREAK) {
            std::erase(tied_, lost.arrival);  // the tie-breaker's loser is out of the tie
        } else {
            ++gamesPlayed_;
        }
        break;
    case RoomKind::ENDLESS:
        break;
    }

    Seat loser = std::move(lost);
    seats_.erase(seats_.begin() + loserSeat);
    seats_.push_back(std::move(loser));
    match_.reset();

    // The match is the first two seats, so with the loser gone from among them the winner is first.
    standing_  = 0;
    lastMatch_ = MatchEnd{.winner = 0, .loser = static_cast<int>(seats_.size()) - 1, .next = nextChallenger()};
    settle();
    endIfLast();
    if (phase_ != RoomPhase::PLAYING) {
        lastMatch_->next.reset();
    }
    return lastMatch_;
}

std::optional<Room::Departure> Room::depart(int peer) {
    const std::optional<int> seat = seatOf(peer);
    if (!seat || peer == kHostSeat) {
        return std::nullopt;
    }
    departures_.push_back(seats_[static_cast<std::size_t>(*seat)].profile);
    std::erase(tied_, seats_[static_cast<std::size_t>(*seat)].arrival);
    seats_.erase(seats_.begin() + *seat);

    Departure departure{.seat = *seat};
    if (match_ && (*seat == match_->masterSeat || *seat == match_->slaveSeat)) {
        // The other player of the two is first now, whichever of the two left. Its copy counts the match as
        // abandoned: a match, and neither won nor lost.
        Seat& remaining = seats_.front();
        countMatch(remaining.profile.figures, MatchOutcome::ABANDONED);
        if (kind_ == RoomKind::SERIES) {
            countOne(remaining.standing.seriesWins);
        }
        if (kind_ == RoomKind::KNOCKOUT || (kind_ == RoomKind::SERIES && phase_ == RoomPhase::PLAYING)) {
            ++gamesPlayed_;
        }
        match_.reset();
        standing_  = 0;
        lastMatch_ = MatchEnd{.winner = 0, .loser = -1, .next = nextChallenger()};
        settle();
        endIfLast();
        if (phase_ != RoomPhase::PLAYING) {
            lastMatch_->next.reset();
        }
        departure.ended = lastMatch_;
        return departure;
    }

    if (standing_) {
        standing_ = *standing_ == *seat ? std::nullopt : std::optional<int>{indexAfter(*standing_, *seat)};
    }
    if (lastMatch_) {
        lastMatch_ = afterSeatLeft(*lastMatch_, *seat, static_cast<int>(seats_.size()));
    }
    settle();
    if (lastMatch_ && phase_ != RoomPhase::PLAYING) {
        lastMatch_->next.reset();
    }
    return departure;
}

bool Room::end() {
    if (match_ || phase_ == RoomPhase::OVER || !standing_) {
        return false;
    }
    endWith(seats_[static_cast<std::size_t>(*standing_)].arrival);
    return true;
}

bool Room::markLast(bool last) noexcept {
    if (kind_ != RoomKind::ENDLESS || !match_ || lastGame_ == last) {
        return false;
    }
    lastGame_ = last;
    return true;
}

void Room::restart() {
    std::sort(seats_.begin(), seats_.end(), [](const Seat& a, const Seat& b) { return a.arrival < b.arrival; });
    for (Seat& seat : seats_) {
        seat.standing = RoomSeatStanding{};
    }
    tied_.clear();
    winnerArrival_.reset();
    gamesPlayed_ = 0;
    phase_       = RoomPhase::PLAYING;
    standing_.reset();
    lastMatch_.reset();
    match_.reset();
    lastGame_ = false;
}

std::vector<LinkedProfile> Room::takeDepartures() { return std::exchange(departures_, {}); }

std::vector<int> Room::tiedSeats() const {
    std::vector<int> seats;
    if (phase_ != RoomPhase::TIE_BREAK) {
        return seats;
    }
    for (int seat = 0; seat < static_cast<int>(seats_.size()); ++seat) {
        if (std::ranges::find(tied_, seats_[static_cast<std::size_t>(seat)].arrival) != tied_.end()) {
            seats.push_back(seat);
        }
    }
    return seats;
}

std::optional<int> Room::winner() const noexcept {
    if (phase_ != RoomPhase::OVER || !winnerArrival_) {
        return std::nullopt;
    }
    return seatOfArrival(*winnerArrival_);
}

std::optional<int> Room::seatOfArrival(int arrival) const noexcept {
    const auto found = std::find_if(seats_.begin(), seats_.end(),
                                    [arrival](const Seat& seat) { return seat.arrival == arrival; });
    if (found == seats_.end()) {
        return std::nullopt;
    }
    return static_cast<int>(found - seats_.begin());
}

Room::Marks Room::marks() const {
    const auto arrivalAt = [this](int seat) -> std::optional<int> {
        if (seat < 0 || seat >= static_cast<int>(seats_.size())) {
            return std::nullopt;
        }
        return seats_[static_cast<std::size_t>(seat)].arrival;
    };
    Marks held{};
    if (standing_) {
        held.standing = arrivalAt(*standing_);
    }
    if (lastMatch_) {
        held.lastWinner = arrivalAt(lastMatch_->winner);
        held.lastLoser  = arrivalAt(lastMatch_->loser);
    }
    return held;
}

void Room::restoreMarks(const Marks& held) {
    const auto seatAt = [this](const std::optional<int>& arrival) -> std::optional<int> {
        return arrival ? seatOfArrival(*arrival) : std::nullopt;
    };
    if (standing_) {
        standing_ = seatAt(held.standing);
    }
    if (lastMatch_) {
        lastMatch_->winner = seatAt(held.lastWinner).value_or(-1);
        lastMatch_->loser  = seatAt(held.lastLoser).value_or(-1);
    }
}

// The queue becomes `order`, a reordering of the same seats; the standing winner and the last match follow
// their players.
void Room::reorder(std::vector<Seat> order) {
    const Marks held = marks();
    seats_           = std::move(order);
    restoreMarks(held);
}

int Room::inPlayCount() const noexcept {
    return static_cast<int>(
        std::count_if(seats_.begin(), seats_.end(), [](const Seat& seat) { return !seat.standing.eliminated; }));
}

// After a match ends or a player leaves: whether the room's mode has ended it or brought it to the
// tie-breaker. Nothing is read while a match is being played or once the room is over.
void Room::settle() {
    if (match_ || phase_ == RoomPhase::OVER) {
        return;
    }
    switch (kind_) {
    case RoomKind::KNOCKOUT:
        settleKnockout();
        break;
    case RoomKind::SERIES:
        settleSeries();
        break;
    case RoomKind::ENDLESS:
        break;
    }
}

// A Knockout is over once a match has been played and one player is left in play, or none: the rest
// eliminated or gone.
void Room::settleKnockout() {
    if (gamesPlayed_ == 0 || inPlayCount() > 1) {
        return;
    }
    const auto standingPlayer = std::find_if(seats_.begin(), seats_.end(),
                                             [](const Seat& seat) { return !seat.standing.eliminated; });
    endWith(standingPlayer == seats_.end() ? std::nullopt : std::optional<int>{standingPlayer->arrival});
}

// A Series is read once its games are played: the player alone at the most series wins wins it, and two or
// more tied at the most go to the tie-breaker. At the tie-breaker, the last player left in the tie wins it,
// and while two or more are left they are kept at the front of the queue.
void Room::settleSeries() {
    if (phase_ == RoomPhase::PLAYING) {
        if (gamesPlayed_ < games_) {
            return;
        }
        int most = -1;
        for (const Seat& seat : seats_) {
            most = std::max(most, static_cast<int>(seat.standing.seriesWins));
        }
        tied_.clear();
        for (const Seat& seat : seats_) {
            if (seat.standing.seriesWins == most) {
                tied_.push_back(seat.arrival);
            }
        }
        if (tied_.size() >= 2) {
            phase_ = RoomPhase::TIE_BREAK;
        }
    }

    if (tied_.size() <= 1) {
        endWith(tied_.empty() ? std::nullopt : std::optional<int>{tied_.front()});
        tied_.clear();
        return;
    }
    std::vector<Seat> order = seats_;
    std::stable_partition(order.begin(), order.end(), [this](const Seat& seat) {
        return std::ranges::find(tied_, seat.arrival) != tied_.end();
    });
    reorder(std::move(order));
}

// A match the host marked the room's last has just ended: the room is over, the match's winner - first in the
// queue - the room's winner.
void Room::endIfLast() {
    if (!lastGame_) {
        return;
    }
    lastGame_ = false;
    endWith(seats_.front().arrival);
}

void Room::endWith(std::optional<int> winnerArrival) {
    phase_         = RoomPhase::OVER;
    winnerArrival_ = winnerArrival;
}

RoomState roomStateOf(const Room& room) {
    RoomState state{.inRoom     = true,
                    .hosting    = true,
                    .ownSeat    = room.seatOf(kHostSeat).value_or(0),
                    .maxPlayers = room.maxPlayers(),
                    .kind       = room.kind(),
                    .standing   = room.standing(),
                    .canStart     = room.canStart(),
                    .matchPlaying = room.match().has_value(),
                    .games        = room.games(),
                    .gamesPlayed  = room.gamesPlayed(),
                    .phase        = room.phase(),
                    .winner       = room.winner(),
                    .lastMatch  = room.lastMatch(),
                    .lastGame   = room.lastGame()};
    state.roster.reserve(room.seats().size());
    state.standings.reserve(room.seats().size());
    for (const Seat& seat : room.seats()) {
        state.roster.push_back(seat.profile);
        state.standings.push_back(seat.standing);
    }
    return state;
}

}  // namespace kirpich::systems
