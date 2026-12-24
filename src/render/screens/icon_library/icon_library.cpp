#include "render/screens/icon_library/icon_library.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"  // SquareSfxId
#include "render/screens/icon_library/layout.h"
#include "retropp/input.h"  // actionId
#include "systems/back_button.h"
#include "systems/game_state_dispatcher.h"
#include "systems/selector.h"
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

// The icons of either library.
std::span<const ProfileIcon> iconsOf(const IconLibraryWiring& wiring, IconLibraryChoice choice) {
    if (choice == IconLibraryChoice::CUSTOM) {
        return wiring.custom != nullptr ? std::span<const ProfileIcon>(wiring.custom->icons)
                                        : std::span<const ProfileIcon>{};
    }
    return wiring.builtIn;
}

// The icons of the library the grid shows.
std::span<const ProfileIcon> shownIcons(const GameContext& game, const IconLibraryWiring& wiring) {
    return iconsOf(wiring, game.iconLibrary.library);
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

// ── The selector ──────────────────────────────────────────────────────────────────────────────────

// Change the library as the selector's input says: the grid's cursor goes to its first icon, shown.
void changeLibrary(GameContext& game, SelectorInput input) {
    IconLibraryState& ui    = game.iconLibrary;
    int               index = static_cast<int>(ui.library);
    if (!changeSelector(game, index, kIconLibraryChoiceCount, input)) {
        return;
    }
    ui.library = static_cast<IconLibraryChoice>(index);
    ui.cursor  = 0;
    showCursor(game);
}

void selectorLeft(GameContext& game, const IconLibraryWiring&) { changeLibrary(game, selectorPress(-1)); }
void selectorRight(GameContext& game, const IconLibraryWiring&) { changeLibrary(game, selectorPress(+1)); }
void selectorCycle(GameContext& game, const IconLibraryWiring&) { changeLibrary(game, SelectorInput{}); }

// Down: onto the grid, at the icon the cursor was last on, while the library shows any.
void selectorDown(GameContext& game, const IconLibraryWiring& wiring) {
    if (shownIcons(game, wiring).empty()) {
        return;
    }
    game.iconLibrary.onSelector = false;
    cue(game, SquareSfxId::TINK);
    showCursor(game);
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
    if (next % layout::kLibraryColumns != 0 && next < shownIcons(game, wiring).size()) moveTo(game, next);
}

// Up: to the row above, or from the top row to the selector.
void stepUp(GameContext& game, const IconLibraryWiring&) {
    const std::size_t at = game.iconLibrary.cursor;
    if (at >= layout::kLibraryColumns) {
        moveTo(game, at - layout::kLibraryColumns);
        return;
    }
    game.iconLibrary.onSelector = true;
    cue(game, SquareSfxId::TINK);
    showCursor(game);
}

void stepDown(GameContext& game, const IconLibraryWiring& wiring) {
    const std::size_t below = game.iconLibrary.cursor + layout::kLibraryColumns;
    if (below < shownIcons(game, wiring).size()) moveTo(game, below);
}

// ── The pick ──────────────────────────────────────────────────────────────────────────────────────

// The icon under the cursor becomes the player's, saved, and the menu is back.
void replaceIcon(GameContext& game, const IconLibraryWiring& wiring) {
    wiring.profile->icon       = shownIcons(game, wiring)[game.iconLibrary.cursor];
    wiring.profile->iconEdited = true;
    if (wiring.save) wiring.save(*wiring.profile);
    returnToMenu(game, SquareSfxId::TINK);
}

void ask(GameContext& game, IconLibraryQuestion question) {
    game.iconLibrary.question = question;
    openYesNoQuestion(game, game.iconLibrary.answerYes);
}

// A, and Start on the built-in library. Only a drawing neither library holds is asked about: nothing else is lost
// by replacing it.
void pick(GameContext& game, const IconLibraryWiring& wiring) {
    if (wiring.profile == nullptr || game.iconLibrary.cursor >= shownIcons(game, wiring).size()) {
        return;
    }
    if (wiring.profile->iconEdited && !libraryHolds(wiring.builtIn, wiring.custom, wiring.profile->icon)) {
        ask(game, IconLibraryQuestion::REPLACE);
        return;
    }
    replaceIcon(game, wiring);
}

// Start: on a kept icon, the question before it goes; otherwise the pick.
void pickOrDelete(GameContext& game, const IconLibraryWiring& wiring) {
    if (game.iconLibrary.library != IconLibraryChoice::CUSTOM) {
        pick(game, wiring);
        return;
    }
    if (game.iconLibrary.cursor < shownIcons(game, wiring).size()) {
        ask(game, IconLibraryQuestion::DELETE_ICON);
    }
}

// The kept icon under the cursor goes, saved. The cursor stays on its place while an icon closes up into it, goes
// back to the last otherwise, and to the selector when none is left.
void deleteIcon(GameContext& game, const IconLibraryWiring& wiring) {
    IconLibraryState& ui = game.iconLibrary;
    if (wiring.custom == nullptr || !removeCustomIcon(*wiring.custom, ui.cursor)) {
        return;
    }
    if (wiring.saveCustomIcons) wiring.saveCustomIcons(*wiring.custom);
    const std::size_t left = wiring.custom->icons.size();
    if (left == 0) {
        ui.cursor     = 0;
        ui.onSelector = true;
    } else if (ui.cursor >= left) {
        ui.cursor = left - 1;
    }
}

// The question's frame. On "yes" the replace question replaces the icon and returns to the menu, and the delete
// question deletes the icon and returns to the grid; "no" and B return to the grid, its cursor where it was.
void questionFrame(GameContext& game, const IconLibraryWiring& wiring) {
    IconLibraryState&    ui     = game.iconLibrary;
    const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES) {
        switch (ui.question) {
            case IconLibraryQuestion::REPLACE:     replaceIcon(game, wiring); break;
            case IconLibraryQuestion::DELETE_ICON: deleteIcon(game, wiring); break;
            case IconLibraryQuestion::NONE:        break;
        }
    }
    ui.question = IconLibraryQuestion::NONE;
    closeYesNoQuestion(game, ui.answerYes);
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// Moving it onto the selector's row or an icon puts the cursor there, shown at once. Returns whether one of its
// buttons was the frame's: the left one on the selector's row, on an icon or on the back arrow, or the right one
// anywhere.
bool pointerFrame(GameContext& game, const IconLibraryWiring& wiring) {
    IconLibraryState&   ui    = game.iconLibrary;
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    const bool touched    = mouse.moved || mouse.clicked;
    const bool onSelector = layout::selectorRowAt(mouse.cursor.x, mouse.cursor.y);
    const std::optional<std::size_t> slot   = layout::slotAt(mouse.cursor.x, mouse.cursor.y);
    const bool                       onIcon = slot && *slot < shownIcons(game, wiring).size();
    if (touched && onSelector && !ui.onSelector) {
        ui.onSelector = true;
        showCursor(game);
    } else if (touched && onIcon && (ui.onSelector || *slot != ui.cursor)) {
        ui.onSelector = false;
        ui.cursor     = *slot;
        showCursor(game);
    }
    if (mouse.clicked && onSelector) {
        changeLibrary(game, selectorClick(layout::selectorLayout(ui.library), mouse.cursor.x));
        return true;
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

// ── The tables ────────────────────────────────────────────────────────────────────────────────────

struct Bind {
    Action action;
    void (*effect)(GameContext&, const IconLibraryWiring&);
};

constexpr std::array kSelectorBinds{
    Bind{Action::MenuLeft, selectorLeft}, Bind{Action::MenuRight, selectorRight},
    Bind{Action::MenuDown, selectorDown}, Bind{Action::Confirm, selectorCycle},
    Bind{Action::Start, selectorCycle},   Bind{Action::Back, leave},
};

constexpr std::array kSlotBinds{
    Bind{Action::MenuLeft, stepLeft}, Bind{Action::MenuRight, stepRight},
    Bind{Action::MenuUp, stepUp},     Bind{Action::MenuDown, stepDown},
    Bind{Action::Confirm, pick},      Bind{Action::Start, pickOrDelete},
    Bind{Action::Back, leave},
};

// The first press the table answers is the frame's.
void dispatch(GameContext& game, const IconLibraryWiring& wiring, std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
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
        for (const IconLibraryChoice choice : {IconLibraryChoice::BUILT_IN, IconLibraryChoice::CUSTOM}) {
            const std::span<const ProfileIcon> icons = iconsOf(wiring, choice);
            const auto held = std::find(icons.begin(), icons.end(), wiring.profile->icon);
            if (held != icons.end()) {
                ui.library = choice;
                ui.cursor  = static_cast<std::size_t>(held - icons.begin());
                break;
            }
        }
    }
    ui.onSelector       = iconsOf(wiring, ui.library).empty();
    ui.mouseHere        = mouseHereOnOpening(game.joypad.pointer);
    game.flow.gameState = GameState::ICON_LIBRARY;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

bool libraryHolds(std::span<const ProfileIcon> builtIn, const CustomIcons* custom,
                  const ProfileIcon& icon) noexcept {
    return std::find(builtIn.begin(), builtIn.end(), icon) != builtIn.end() ||
           (custom != nullptr && customIconsHold(*custom, icon));
}

void iconLibrary(GameContext& game, const IconLibraryWiring& wiring) {
    blinkScreenCursor(game);
    game.iconLibrary.mouseHere = mouseHereNow(game.iconLibrary.mouseHere, game.joypad.pointer);
    if (game.iconLibrary.question != IconLibraryQuestion::NONE) {
        questionFrame(game, wiring);
    } else if (!pointerFrame(game, wiring)) {
        dispatch(game, wiring,
                 game.iconLibrary.onSelector ? std::span<const Bind>(kSelectorBinds) : std::span<const Bind>(kSlotBinds));
    }
}

void installIconLibrary(GameStateDispatcher& dispatcher, IconLibraryWiring wiring) {
    dispatcher.setHandler(GameState::ICON_LIBRARY, [wiring = std::move(wiring)](GameContext& g) {
        iconLibrary(g, wiring);
    });
}

}  // namespace kirpich::systems
