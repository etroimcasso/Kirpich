#include "systems/list_screen.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>

#include <kirpich/action.h>

#include "data/sfx.h"                       // SquareSfxId
#include "render/screens/list/layout.h"     // rowAt
#include "retropp/input.h"                  // actionId
#include "systems/back_button.h"            // mouseGoesBack, mouseHereNow, mouseHereOnOpening
#include "systems/field_row.h"              // pointAtRow
#include "systems/game_state_dispatcher.h"
#include "systems/page_arrows.h"            // pageUpArrowAt, pageDownArrowAt
#include "systems/screen_stack.h"           // pushScreen, popScreen

namespace kirpich::systems {

namespace {

// Every installed instance's wiring, by its state: the handler reads it here, and so does the screen
// function through listWiringFor.
std::map<GameState, ListWiring>& installedWirings() {
    static std::map<GameState, ListWiring> installed;
    return installed;
}

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// Bring the selection inside the list and the window inside the selection, by as little as it can.
void settleWindow(ScreenUiState& ui, std::size_t rows) {
    if (rows == 0) {
        ui.listRow = 0;
        ui.listTop = 0;
        return;
    }
    if (ui.listRow >= rows) {
        ui.listRow = static_cast<std::uint8_t>(rows - 1);
    }
    if (ui.listRow < ui.listTop) {
        ui.listTop = ui.listRow;
    } else if (ui.listRow >= ui.listTop + kListRows) {
        ui.listTop = static_cast<std::uint8_t>(ui.listRow - (kListRows - 1));
    }

    // A window that starts past what is left of the list would show blank lines under an indicator
    // that says there is more. This happens when a list shortens between frames.
    const std::size_t lastTop = rows > kListRows ? rows - kListRows : 0;
    if (ui.listTop > lastTop) {
        ui.listTop = static_cast<std::uint8_t>(lastTop);
    }
}

// Move the cursor one row, if there is one that way. An end stop moves nothing and says nothing.
void moveCursor(GameContext& game, const ListWiring& wiring, int delta) {
    const std::size_t rows = listRowCount(wiring);
    const int         next = static_cast<int>(game.screens.listRow) + delta;
    if (rows == 0 || next < 0 || next >= static_cast<int>(rows)) {
        return;
    }
    game.screens.listRow  = static_cast<std::uint8_t>(next);
    game.audioCues.square = SquareSfxId::TINK;
}

void goBack(GameContext& game, const ListWiring& wiring) {
    if (wiring.back) {
        wiring.back(game);
    } else {
        popScreen(game);
    }
    game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
}

void choose(GameContext& game, const ListWiring& wiring) {
    if (wiring.chose && listRowCount(wiring) != 0) {
        wiring.chose(game, game.screens.listRow);
    }
}

// The mouse, ahead of the buttons. Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const ListWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        goBack(game, wiring);
        return true;
    }
    ScreenUiState&    ui   = game.screens;
    const std::size_t rows = listRowCount(wiring);
    if (mouse.onScreen && mouse.clicked && pageUpArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        if (ui.listTop > 0) {
            moveCursor(game, wiring, -1);
        }
        return true;
    }
    if (mouse.onScreen && mouse.clicked && pageDownArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        if (ui.listTop + kListRows < rows) {
            moveCursor(game, wiring, +1);
        }
        return true;
    }
    std::optional<std::uint8_t> over;
    if (const std::optional<std::size_t> offset = render::list_screen::rowAt(mouse.cursor.x, mouse.cursor.y)) {
        const std::size_t row = ui.listTop + *offset;
        if (row < rows) {
            over = static_cast<std::uint8_t>(row);
        }
    }
    std::optional<std::uint8_t> pointed;  // nothing on this screen is entered
    if (!pointAtRow(game, ui.listRow, pointed, over, false)) {
        return false;
    }
    choose(game, wiring);
    return true;
}

using Effect = void (*)(GameContext&, const ListWiring&);

struct Bind {
    Action action;
    Effect effect;
};

// The first of these pressed this frame is the frame's.
constexpr std::array kBinds{
    Bind{Action::Back, [](GameContext& g, const ListWiring& w) { goBack(g, w); }},
    Bind{Action::Confirm, [](GameContext& g, const ListWiring& w) { choose(g, w); }},
    Bind{Action::Start, [](GameContext& g, const ListWiring& w) { choose(g, w); }},
    Bind{Action::MenuUp, [](GameContext& g, const ListWiring& w) { moveCursor(g, w, -1); }},
    Bind{Action::MenuDown, [](GameContext& g, const ListWiring& w) { moveCursor(g, w, +1); }},
};

}  // namespace

std::size_t listRowCount(const ListWiring& wiring) {
    if (!wiring.count) {
        return 0;
    }
    return std::min<std::size_t>(wiring.count(), 255);
}

void openListScreen(GameContext& game, GameState loop) {
    ScreenUiState& ui = game.screens;
    ui.listRow        = 0;
    ui.listTop        = 0;
    ui.cursorVisible  = true;
    ui.listMouseHere  = mouseHereOnOpening(game.joypad.pointer);
    game.flow.timer1  = kScreenBlinkFrames;
    pushScreen(game, loop);
}

void listScreen(GameContext& game, const ListWiring& wiring) {
    const GameState entered = game.flow.gameState;
    blinkScreenCursor(game);
    game.screens.listMouseHere = mouseHereNow(game.screens.listMouseHere, game.joypad.pointer);
    if (!pointerFrame(game, wiring)) {
        for (const Bind& bind : kBinds) {
            if (pressed(game, bind.action)) {
                bind.effect(game, wiring);
                break;
            }
        }
    }
    // A step out of this screen leaves the window for the next visit's opening to set.
    if (game.flow.gameState == entered) {
        settleWindow(game.screens, listRowCount(wiring));
    }
}

void installListHandlers(GameStateDispatcher& dispatcher, GameState loop, ListWiring wiring) {
    installedWirings().insert_or_assign(loop, std::move(wiring));
    dispatcher.setHandler(loop, [loop](GameContext& g) { listScreen(g, listWiringFor(loop)); });
}

const ListWiring& listWiringFor(GameState loop) {
    static const ListWiring kEmpty{};
    const auto              found = installedWirings().find(loop);
    assert(found != installedWirings().end() && "a list instance is installed before it is read");
    return found != installedWirings().end() ? found->second : kEmpty;
}

}  // namespace kirpich::systems
