#include "systems/page_screen.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <map>
#include <utility>

#include <kirpich/action.h>

#include "data/sfx.h"             // SquareSfxId
#include "retropp/input.h"        // actionId
#include "systems/back_button.h"  // mouseGoesBack, mouseHereNow, mouseHereOnOpening
#include "systems/game_state_dispatcher.h"
#include "systems/page_arrows.h"   // pageUpArrowAt, pageDownArrowAt
#include "systems/screen_stack.h"  // pushScreen, popScreen

namespace kirpich::systems {

namespace {

// Every installed instance's wiring, by its state: the handler reads it here, and so can the host
// through pageWiringFor.
std::map<GameState, PageWiring>& installedWirings() {
    static std::map<GameState, PageWiring> installed;
    return installed;
}

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// A branch can offer fewer pages than the one visited before it.
void clampPage(GameContext& game, const PageWiring& wiring) {
    const std::size_t pages = pageCountOf(game, wiring);
    if (pages == 0) {
        game.screens.statsPage = 0;
    } else if (game.screens.statsPage >= pages) {
        game.screens.statsPage = static_cast<std::uint8_t>(pages - 1);
    }
}

// Turn one page, if there is one that way. An end stop moves nothing and says nothing.
void turnPage(GameContext& game, const PageWiring& wiring, int delta) {
    const std::size_t pages = pageCountOf(game, wiring);
    const int         next  = static_cast<int>(game.screens.statsPage) + delta;
    if (pages == 0 || next < 0 || next >= static_cast<int>(pages)) {
        return;
    }
    game.screens.statsPage = static_cast<std::uint8_t>(next);
    game.audioCues.square  = SquareSfxId::TINK;
}

// One vertical step: the page takes it if it has rows of its own, and it turns the page otherwise.
void stepVertically(GameContext& game, const PageWiring& wiring, int delta) {
    if (wiring.walk && wiring.walk(game, game.screens.statsPage, delta)) {
        return;
    }
    turnPage(game, wiring, delta);
}

void adjust(GameContext& game, const PageWiring& wiring, int delta) {
    if (wiring.adjust) {
        wiring.adjust(game, game.screens.statsPage, delta);
    }
}

void goBack(GameContext& game, const PageWiring& wiring) {
    if (wiring.back) {
        wiring.back(game);
    } else {
        popScreen(game);
    }
    game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
}

// The mouse, ahead of the buttons. Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const PageWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        goBack(game, wiring);
        return true;
    }
    if (mouse.onScreen && mouse.clicked && pageUpArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        turnPage(game, wiring, -1);
        return true;
    }
    if (mouse.onScreen && mouse.clicked && pageDownArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        turnPage(game, wiring, +1);
        return true;
    }
    return wiring.point && wiring.point(game);
}

using Effect = void (*)(GameContext&, const PageWiring&);

struct Bind {
    Action action;
    Effect effect;
};

// The first of these pressed this frame is the frame's.
constexpr std::array kBinds{
    Bind{Action::Back, [](GameContext& g, const PageWiring& w) { goBack(g, w); }},
    Bind{Action::MenuUp, [](GameContext& g, const PageWiring& w) { stepVertically(g, w, -1); }},
    Bind{Action::MenuDown, [](GameContext& g, const PageWiring& w) { stepVertically(g, w, +1); }},
    Bind{Action::MenuLeft, [](GameContext& g, const PageWiring& w) { adjust(g, w, -1); }},
    Bind{Action::MenuRight, [](GameContext& g, const PageWiring& w) { adjust(g, w, +1); }},
};

}  // namespace

std::size_t pageCountOf(const GameContext& game, const PageWiring& wiring) {
    if (!wiring.count) {
        return 0;
    }
    return std::min<std::size_t>(wiring.count(game), 255);
}

void openPageScreen(GameContext& game, GameState loop) {
    ScreenUiState& ui = game.screens;
    ui.statsPage      = 0;
    ui.cursorVisible  = true;
    ui.pageMouseHere  = mouseHereOnOpening(game.joypad.pointer);
    game.flow.timer1  = kScreenBlinkFrames;
    pushScreen(game, loop);
}

void pageScreen(GameContext& game, const PageWiring& wiring) {
    clampPage(game, wiring);
    blinkScreenCursor(game);
    game.screens.pageMouseHere = mouseHereNow(game.screens.pageMouseHere, game.joypad.pointer);
    if (pointerFrame(game, wiring)) {
        return;
    }
    for (const Bind& bind : kBinds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring);
            return;
        }
    }
}

void installPageHandlers(GameStateDispatcher& dispatcher, GameState loop, PageWiring wiring) {
    installedWirings().insert_or_assign(loop, std::move(wiring));
    dispatcher.setHandler(loop, [loop](GameContext& g) { pageScreen(g, pageWiringFor(loop)); });
}

const PageWiring& pageWiringFor(GameState loop) {
    static const PageWiring kNoPages{};
    const auto              found = installedWirings().find(loop);
    assert(found != installedWirings().end() && "a page instance is installed before it is read");
    return found != installedWirings().end() ? found->second : kNoPages;
}

}  // namespace kirpich::systems
