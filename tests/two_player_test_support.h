#pragma once

// What the two-player tests share: a master and a slave GameContext standing for the two Game Boys,
// presses, stand-in byte sources, and a cable that hands each side's queued bytes and whole messages to
// the other in the order the link transport sends them, this tick's field last. Device-free - no link is opened.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>

#include <kirpich/action.h>
#include <kirpich/serial_role.h>

#include "data/charmap.h"
#include "data/garbage.h"
#include "retropp/input.h"
#include "state/link_state.h"
#include "state/player_profile.h"
#include "systems/game_context.h"
#include "systems/link_transport.h"
#include "systems/opponent_field.h"
#include "systems/serial_link.h"
#include "systems/two_player_round.h"
#include "systems/two_player_setup.h"

namespace two_player_test {

using kirpich::systems::GameContext;

// This frame's presses, held as well.
inline void press(GameContext& game, std::initializer_list<kirpich::Action> actions) {
    retropp::ActionSet set;
    for (const kirpich::Action a : actions) set.set(retropp::actionId(a), true);
    game.joypad.pressed = set;
    game.joypad.held    = set;
}

inline void release(GameContext& game) { press(game, {}); }

// A byte source that walks the seven piece kinds, so the list it produces is easy to predict.
inline std::function<std::uint8_t()> standInDraw() {
    return [n = std::uint8_t{0}]() mutable {
        const std::uint8_t piece = static_cast<std::uint8_t>((n % 7) * 4);
        ++n;
        return piece;
    };
}

// A garbage pick that always answers the first block tile, so every row of the fill is nine blocks and
// the forced gap at its right-hand end.
inline std::function<std::uint8_t()> standInFold() {
    return [] { return kirpich::kGarbageBlockTileBase; };
}

// Another player's profile: `name`, an icon they have drawn whose pixels run 0, 1, 2, 3 and round again,
// and `score`.
inline kirpich::LinkedProfile standInProfile(std::string_view name, std::uint32_t score) {
    kirpich::Username username;
    username.fill(' ');
    std::copy(name.begin(), name.end(), username.begin());
    kirpich::LinkedProfile profile{.name = username, .iconEdited = true, .figures = {.score = score}};
    for (std::size_t i = 0; i < profile.icon.size(); ++i) {
        profile.icon[i] = static_cast<std::uint8_t>(i % 4);
    }
    return profile;
}

// This copy's own profile: `name`, or no username when it is empty, and an icon of their own or none.
inline kirpich::PlayerProfile ownProfile(std::string_view name, bool ownIcon) {
    kirpich::PlayerProfile profile;
    if (!name.empty()) {
        kirpich::Username username;
        username.fill(' ');
        std::copy(name.begin(), name.end(), username.begin());
        profile.name = username;
    }
    profile.iconEdited = ownIcon;
    return profile;
}

inline kirpich::systems::TwoPlayerWiring wiring() {
    return kirpich::systems::TwoPlayerWiring{.draw = standInDraw(), .garbageFold = standInFold()};
}

inline void deliverBytes(GameContext& from, GameContext& to) {
    const auto frames  = from.link.outgoing;
    from.link.outgoing = {};
    for (const kirpich::LinkByte& frame : frames) {
        if (frame.kind == kirpich::LinkByteKind::CLOCK) {
            kirpich::systems::onClockArrived(to, frame.byte);
        } else {
            kirpich::systems::onShiftArrived(to, frame.byte);
        }
    }
}

// The transport's order: the queued bytes, then the block, the list, the rules, the pause and the field. As the
// transport does, the field of a round the receiver has left is forgotten before anything is applied.
inline void deliver(GameContext& from, GameContext& to) {
    kirpich::systems::forgetOldOpponentField(to);
    deliverBytes(from, to);
    if (from.link.sendBoard) {
        kirpich::systems::onBoardArrived(to, kirpich::systems::roundStartBlock(from));
        from.link.sendBoard = false;
    }
    if (from.link.sendList) {
        kirpich::systems::onPieceListArrived(to, kirpich::systems::pieceListFrame(from));
        from.link.sendList = false;
    }
    if (from.link.sendRules) {
        kirpich::systems::onRulesArrived(
            to, kirpich::systems::RulesFrame{.heart = from.flow.twoPlayerHeart,
                                             .ghost = from.flow.twoPlayerRules.ghost,
                                             .wins  = from.flow.twoPlayerRules.wins});
        from.link.sendRules = false;
    }
    if (from.link.sendPause) {
        kirpich::systems::onPauseArrived(to, from.link.pausedHere);
        from.link.sendPause = false;
    }
    if (kirpich::systems::fieldCrossesThisTick(from)) {
        kirpich::systems::onFieldArrived(to, kirpich::systems::fieldFrame(from));
    }
}

// What `cols` cells of the displayed map spell from (row, col): a lowercase letter, a digit, a period, a
// hyphen or a space each, and `?` for any other tile.
inline std::string mapText(const GameContext& game, std::size_t row, std::size_t col, std::size_t cols) {
    std::string out;
    for (std::size_t i = 0; i < cols; ++i) {
        const std::uint8_t tile = game.display.map[row][col + i];
        char               c    = '?';
        for (const char candidate : std::string_view{"abcdefghijklmnopqrstuvwxyz0123456789.- "}) {
            if (static_cast<std::uint8_t>(*kirpich::getCharmapTile({&candidate, 1})) == tile) c = candidate;
        }
        out += c;
    }
    return out;
}

struct Pair {
    GameContext master;
    GameContext slave;
};

inline Pair linkedPair() {
    Pair p;
    for (GameContext* g : {&p.master, &p.slave}) {
        g->multiplayer.isMultiplayer = true;
        g->link.linked               = true;
        g->flow.timer1               = 5;  // no blink
    }
    p.master.multiplayer.role = kirpich::SerialRole::MASTER;
    p.slave.multiplayer.role  = kirpich::SerialRole::SLAVE;
    return p;
}

// One tick: the pause kept in step, each handler, each beat, then the cable both ways.
inline void step(Pair& p, const std::function<void(GameContext&)>& masterHandler,
                 const std::function<void(GameContext&)>& slaveHandler) {
    kirpich::systems::twoPlayerPauseBeat(p.master);
    kirpich::systems::twoPlayerPauseBeat(p.slave);
    if (masterHandler) masterHandler(p.master);
    if (slaveHandler) slaveHandler(p.slave);
    kirpich::systems::linkBeat(p.master);
    kirpich::systems::linkBeat(p.slave);
    deliver(p.master, p.slave);
    deliver(p.slave, p.master);
}

}  // namespace two_player_test
