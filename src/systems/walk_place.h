#pragma once

// Where a walk's stop stands as a selector reads it (render/components/selector.h, systems/selector.h): one place
// per stop, in the walk's order, so a selector's index and count are a position on the walk.
//
// A walk here is the palette walk (systems/palette_walk.h) or the rotation walk (systems/rotation_walk.h): built-in
// stops first, then the player's present saved slots. Each has a position that is on no stop - colors or a rotation
// saved in no slot, which a screen reads as `C` alone - from which Left goes to the last built-in stop and Right to
// the first slot. That position takes a place of its own between the two, so the selector's arrows stand exactly
// where the walk can step, and so a step of the selector's index lands where the walk's own step would.
//
// A walk is handed in as its first stop, its step to the next stop (nothing past the last), and which stops are
// slots. It draws nothing and holds nothing.

#include <optional>

namespace kirpich::systems {

// A place on a walk: `index` of `count`.
struct WalkPlace {
    int index = 0;
    int count = 1;

    friend constexpr bool operator==(const WalkPlace&, const WalkPlace&) = default;
};

// Where `current` stands on the walk from `first`, stepping by `next(stop)`; `isSlot(stop)` says which stops are the
// player's slots. Nothing for `current` is the off-walk position, given the place before the first slot - after the
// last built-in stop when there is no slot.
template <typename Choice, typename Next, typename IsSlot>
[[nodiscard]] WalkPlace walkPlace(const std::optional<Choice>& current, const Choice& first, Next next,
                                  IsSlot isSlot) {
    WalkPlace place{.index = 0, .count = 0};
    bool      offWalkPlaced = false;
    for (std::optional<Choice> at = first; at; at = next(*at)) {
        if (!current && !offWalkPlaced && isSlot(*at)) {
            place.index = place.count++;
            offWalkPlaced = true;
        }
        if (current && *at == *current) {
            place.index = place.count;
        }
        ++place.count;
    }
    if (!current && !offWalkPlaced) {
        place.index = place.count++;
    }
    return place;
}

// The stop at place `index` of the walk as walkPlace lays it out, `offWalk` being whether the position it was laid
// out from is off the walk: a stop, or nothing - for the off-walk place, or an index past the last place.
template <typename Choice, typename Next, typename IsSlot>
[[nodiscard]] std::optional<Choice> choiceAtPlace(bool offWalk, const Choice& first, Next next, IsSlot isSlot,
                                                  int index) {
    bool offWalkPlaced = false;
    int  place         = 0;
    for (std::optional<Choice> at = first; at; at = next(*at)) {
        if (offWalk && !offWalkPlaced && isSlot(*at)) {
            if (place == index) {
                return std::nullopt;
            }
            ++place;
            offWalkPlaced = true;
        }
        if (place == index) {
            return at;
        }
        ++place;
    }
    return std::nullopt;
}

}  // namespace kirpich::systems
