#include "render/screens/icon_library/icon_library.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"  // SquareSfxId
#include "render/screens/icon_library/layout.h"
#include "retropp/input.h"  // actionId
#include "systems/back_button.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"  // blinkScreenCursor, kScreenBlinkFrames
#include "systems/yes_no_question.h"

namespace kirpich::systems {

namespace {

namespace layout = render::icon_library;

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

void showCursor(GameContext& game) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
}

void returnToMenu(GameContext& game, SquareSfxId sound) {
    game.profileScreen.editRow = EditProfileRow::ICON_LIBRARY;
    game.flow.gameState        = GameState::EDIT_PROFILE;
    cue(game, sound);
    showCursor(game);
}

void leave(GameContext& game, const IconLibraryWiring&) {
    returnToMenu(game, SquareSfxId::CHANGE_SCREEN);
}

// ── The cursor ────────────────────────────────────────────────────────────────────────────────────

// The cursor onto `slot`, which holds an icon.
void moveTo(GameContext& game, std::size_t slot) {
    game.iconLibrary.cursor = slot;
    cue(game, SquareSfxId::TINK);
}

void stepLeft(GameContext& game, const IconLibraryWiring&) {
    const std::size_t at = game.iconLibrary.cursor;
    if (at % layout::kLibraryColumns != 0) moveTo(game, at - 1);
}

void stepRight(GameContext& game, const IconLibraryWiring& wiring) {
    const std::size_t next = game.iconLibrary.cursor + 1;
    if (next % layout::kLibraryColumns != 0 && next < wiring.icons.size()) moveTo(game, next);
}

void stepUp(GameContext& game, const IconLibraryWiring&) {
    const std::size_t at = game.iconLibrary.cursor;
    if (at >= layout::kLibraryColumns) moveTo(game, at - layout::kLibraryColumns);
}

void stepDown(GameContext& game, const IconLibraryWiring& wiring) {
    const std::size_t below = game.iconLibrary.cursor + layout::kLibraryColumns;
    if (below < wiring.icons.size()) moveTo(game, below);
}

// ── The pick ──────────────────────────────────────────────────────────────────────────────────────

// The icon under the cursor becomes the player's, saved, and the menu is back.
void replaceIcon(GameContext& game, const IconLibraryWiring& wiring) {
    wiring.profile->icon       = wiring.icons[game.iconLibrary.cursor];
    wiring.profile->iconEdited = true;
    if (wiring.save) wiring.save(*wiring.profile);
    returnToMenu(game, SquareSfxId::TINK);
}

// A or Start. Only an icon the player drew is asked about: nothing else is lost by replacing it.
void pick(GameContext& game, const IconLibraryWiring& wiring) {
    if (wiring.profile == nullptr || game.iconLibrary.cursor >= wiring.icons.size()) {
        return;
    }
    if (wiring.profile->iconEdited && !libraryHolds(wiring.icons, wiring.profile->icon)) {
        game.iconLibrary.asking = true;
        openYesNoQuestion(game, game.iconLibrary.answerYes);
        return;
    }
    replaceIcon(game, wiring);
}

// The question's frame: "yes" replaces the icon and returns to the menu; "no" and B return to the grid, its
// cursor where it was.
void questionFrame(GameContext& game, const IconLibraryWiring& wiring) {
    IconLibraryState&    ui     = game.iconLibrary;
    const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES) {
        replaceIcon(game, wiring);
    }
    ui.asking = false;
    closeYesNoQuestion(game, ui.answerYes);
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// Moving it onto an icon puts the cursor there, shown at once. Returns whether one of its buttons was the
// frame's: the left one on an icon or on the back arrow, or the right one anywhere.
bool pointerFrame(GameContext& game, const IconLibraryWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    const std::optional<std::size_t> slot   = layout::slotAt(mouse.cursor.x, mouse.cursor.y);
    const bool                       onIcon = slot && *slot < wiring.icons.size();
    if (onIcon && (mouse.moved || mouse.clicked) && *slot != game.iconLibrary.cursor) {
        game.iconLibrary.cursor = *slot;
        showCursor(game);
    }
    if (mouse.clicked && onIcon) {
        pick(game, wiring);
        return true;
    }
    if (mouseGoesBack(mouse)) {
        leave(game, wiring);
        return true;
    }
    return false;
}

// ── The table ─────────────────────────────────────────────────────────────────────────────────────

struct Bind {
    Action action;
    void (*effect)(GameContext&, const IconLibraryWiring&);
};

constexpr std::array kBinds{
    Bind{Action::MenuLeft, stepLeft}, Bind{Action::MenuRight, stepRight},
    Bind{Action::MenuUp, stepUp},     Bind{Action::MenuDown, stepDown},
    Bind{Action::Confirm, pick},      Bind{Action::Start, pick},
    Bind{Action::Back, leave},
};

// The first press the table answers is the frame's.
void dispatch(GameContext& game, const IconLibraryWiring& wiring) {
    for (const Bind& bind : kBinds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring);
            return;
        }
    }
}

}  // namespace

void openIconLibrary(GameContext& game, const IconLibraryWiring& wiring) {
    IconLibraryState& ui = game.iconLibrary;
    ui.reset();
    if (wiring.profile != nullptr && wiring.profile->iconEdited) {
        const auto held = std::find(wiring.icons.begin(), wiring.icons.end(), wiring.profile->icon);
        if (held != wiring.icons.end()) {
            ui.cursor = static_cast<std::size_t>(held - wiring.icons.begin());
        }
    }
    ui.mouseHere        = mouseHereOnOpening(game.joypad.pointer);
    game.flow.gameState = GameState::ICON_LIBRARY;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

bool libraryHolds(std::span<const ProfileIcon> icons, const ProfileIcon& icon) noexcept {
    return std::find(icons.begin(), icons.end(), icon) != icons.end();
}

void iconLibrary(GameContext& game, const IconLibraryWiring& wiring) {
    blinkScreenCursor(game);
    game.iconLibrary.mouseHere = mouseHereNow(game.iconLibrary.mouseHere, game.joypad.pointer);
    if (game.iconLibrary.asking) {
        questionFrame(game, wiring);
    } else if (!pointerFrame(game, wiring)) {
        dispatch(game, wiring);
    }
}

void installIconLibrary(GameStateDispatcher& dispatcher, IconLibraryWiring wiring) {
    dispatcher.setHandler(GameState::ICON_LIBRARY, [wiring = std::move(wiring)](GameContext& g) {
        iconLibrary(g, wiring);
    });
}

}  // namespace kirpich::systems
