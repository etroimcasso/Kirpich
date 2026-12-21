#include "systems/carousel_screen.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>

#include <kirpich/action.h>

#include "data/sfx.h"                        // SquareSfxId
#include "render/components/enable_row.h"    // enableRowAt, enableIndex, kEnableOptionCount, kEnableRowLayout
#include "retropp/input.h"                   // actionId
#include "systems/back_button.h"             // mouseGoesBack, mouseHereNow, mouseHereOnOpening
#include "systems/field_row.h"               // pointAtRow
#include "systems/game_state_dispatcher.h"
#include "systems/page_arrows.h"             // pageUpArrowAt, pageDownArrowAt
#include "systems/selector.h"                // changeSelector, selectorPress, selectorClick

namespace kirpich::systems {

namespace {

// Every installed instance's wiring, by its state: the handler reads it here, and so does the screen
// function through carouselWiringFor.
std::map<GameState, CarouselWiring>& installedWirings() {
    static std::map<GameState, CarouselWiring> installed;
    return installed;
}

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

const CarouselOption* shownOption(const GameContext& game, const CarouselWiring& wiring) {
    return shownCarouselOption(game.screens.carouselOption, wiring);
}

// Change the shown option's enable row, the selector of `off` and `on`, by what happened to it
// (systems/selector.h); a change writes the flag back and fires `changed`.
void changeEnabled(GameContext& game, const CarouselWiring& wiring, SelectorInput input) {
    const CarouselOption* option = shownOption(game, wiring);
    if (option == nullptr || option->enabled == nullptr) {
        return;
    }
    int index = render::enableIndex(*option->enabled);
    if (!changeSelector(game, index, render::kEnableOptionCount, input)) {
        return;
    }
    *option->enabled = index == render::enableIndex(true);
    if (wiring.changed) {
        wiring.changed();
    }
}

// Move to the option above or below, if there is one. An end stop moves nothing and says nothing.
void moveOption(GameContext& game, const CarouselWiring& wiring, int delta) {
    const int next = static_cast<int>(game.screens.carouselOption) + delta;
    if (next < 0 || next >= static_cast<int>(wiring.options.size())) {
        return;
    }
    game.screens.carouselOption = static_cast<std::uint8_t>(next);
    game.audioCues.square       = SquareSfxId::TINK;
}

// The mouse, ahead of the buttons. Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const CarouselWiring& wiring, const SettingsWiring& settings) {
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        returnToSettings(game, settings);
        return true;
    }
    if (mouse.onScreen && mouse.clicked && pageUpArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        moveOption(game, wiring, -1);
        return true;
    }
    if (mouse.onScreen && mouse.clicked && pageDownArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        moveOption(game, wiring, +1);
        return true;
    }
    // The enable row is the screen's one row, so the cursor is always on it; the mouse moving onto it
    // shows the cursor at once, and a click on it is the selector's click.
    std::uint8_t                row = 0;
    std::optional<std::uint8_t> pointed;  // nothing on this screen is entered
    const std::optional<std::uint8_t> over =
        render::enableRowAt(mouse.cursor.x, mouse.cursor.y) ? std::optional<std::uint8_t>{0} : std::nullopt;
    if (!pointAtRow(game, row, pointed, over, false)) {
        return false;
    }
    changeEnabled(game, wiring, selectorClick(render::kEnableRowLayout, mouse.cursor.x));
    return true;
}

using Effect = void (*)(GameContext&, const CarouselWiring&, const SettingsWiring&);

struct Bind {
    Action action;
    Effect effect;
};

// The first of these pressed this frame is the frame's.
constexpr std::array kBinds{
    Bind{Action::Back, [](GameContext& g, const CarouselWiring&, const SettingsWiring& s) { returnToSettings(g, s); }},
    Bind{Action::MenuUp, [](GameContext& g, const CarouselWiring& w, const SettingsWiring&) { moveOption(g, w, -1); }},
    Bind{Action::MenuDown, [](GameContext& g, const CarouselWiring& w, const SettingsWiring&) { moveOption(g, w, +1); }},
    Bind{Action::MenuRight, [](GameContext& g, const CarouselWiring& w, const SettingsWiring&) { changeEnabled(g, w, selectorPress(+1)); }},
    Bind{Action::MenuLeft, [](GameContext& g, const CarouselWiring& w, const SettingsWiring&) { changeEnabled(g, w, selectorPress(-1)); }},
};

}  // namespace

const CarouselOption* shownCarouselOption(std::uint8_t index, const CarouselWiring& wiring) noexcept {
    if (wiring.options.empty()) {
        return nullptr;
    }
    return &wiring.options[std::min<std::size_t>(index, wiring.options.size() - 1)];
}

bool carouselOptionEnabled(const CarouselOption* option) noexcept {
    return option != nullptr && option->enabled != nullptr && *option->enabled;
}

void openCarouselScreen(GameContext& game, GameState loop) {
    game.screens.carouselOption    = 0;
    game.screens.cursorVisible     = true;
    game.screens.carouselMouseHere = mouseHereOnOpening(game.joypad.pointer);
    game.flow.timer1               = kScreenBlinkFrames;
    game.flow.gameState            = loop;
}

void carouselScreen(GameContext& game, const CarouselWiring& wiring, const SettingsWiring& settings) {
    blinkScreenCursor(game);
    game.screens.carouselMouseHere = mouseHereNow(game.screens.carouselMouseHere, game.joypad.pointer);
    if (pointerFrame(game, wiring, settings)) {
        return;
    }
    for (const Bind& bind : kBinds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring, settings);
            return;
        }
    }
}

void installCarouselHandlers(GameStateDispatcher& dispatcher, GameState loop, CarouselWiring wiring,
                             SettingsWiring settings) {
    installedWirings().insert_or_assign(loop, std::move(wiring));
    dispatcher.setHandler(loop, [loop, settings = std::move(settings)](GameContext& g) {
        carouselScreen(g, carouselWiringFor(loop), settings);
    });
}

const CarouselWiring& carouselWiringFor(GameState loop) {
    static const CarouselWiring kNoOptions{};
    const auto                  found = installedWirings().find(loop);
    assert(found != installedWirings().end() && "a carousel instance is installed before it is read");
    return found != installedWirings().end() ? found->second : kNoOptions;
}

}  // namespace kirpich::systems
