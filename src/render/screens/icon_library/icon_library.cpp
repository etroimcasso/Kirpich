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

// The icons of either set.
std::span<const ProfileIcon> iconsOf(const IconLibraryWiring& wiring, IconLibraryChoice choice) {
    if (choice == IconLibraryChoice::CUSTOM) {
        return wiring.custom != nullptr ? std::span<const ProfileIcon>(wiring.custom->icons)
                                        : std::span<const ProfileIcon>{};
    }
    return wiring.builtIn;
}

// The icons of the set the grid shows.
std::span<const ProfileIcon> shownIcons(const GameContext& game, const IconLibraryWiring& wiring) {
    return iconsOf(wiring, game.iconLibrary.library);
}

// Where `icon` is in `choice`'s set, or nothing.
std::optional<std::size_t> placeOf(const IconLibraryWiring& wiring, IconLibraryChoice choice, const ProfileIcon& icon) {
    const std::span<const ProfileIcon> icons = iconsOf(wiring, choice);
    const auto held = std::find(icons.begin(), icons.end(), icon);
    return held == icons.end() ? std::nullopt : std::optional{static_cast<std::size_t>(held - icons.begin())};
}

// Where the profile's icon is in `choice`'s set, when it is an icon of the player's own that the set holds.
std::optional<std::size_t> profileIconIn(const IconLibraryWiring& wiring, IconLibraryChoice choice) {
    if (wiring.profile == nullptr || !wiring.profile->iconEdited) {
        return std::nullopt;
    }
    return placeOf(wiring, choice, wiring.profile->icon);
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

// The grid of `choice`'s set, its cursor on `cursor`.
void showGrid(GameContext& game, IconLibraryChoice choice, std::size_t cursor) {
    IconLibraryState& ui = game.iconLibrary;
    ui.view              = IconLibraryView::GRID;
    ui.library           = choice;
    ui.cursor            = cursor;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

// ── The sets screen ───────────────────────────────────────────────────────────────────────────────

// Up or Down: to the other row, or nowhere past either end.
void walkSets(GameContext& game, int delta) {
    IconLibraryState& ui   = game.iconLibrary;
    const int         next = static_cast<int>(ui.library) + delta;
    if (next < 0 || next >= kIconLibraryChoiceCount) {
        return;
    }
    ui.library = static_cast<IconLibraryChoice>(next);
    cue(game, SquareSfxId::TINK);
}

void setsUp(GameContext& game, const IconLibraryWiring&) { walkSets(game, -1); }
void setsDown(GameContext& game, const IconLibraryWiring&) { walkSets(game, +1); }

// A or Start: the grid of the set the cursor is on, on the profile's icon when the set holds it, else on its first.
void enterSet(GameContext& game, const IconLibraryWiring& wiring) {
    const IconLibraryChoice choice = game.iconLibrary.library;
    showGrid(game, choice, profileIconIn(wiring, choice).value_or(0));
}

// ── The grid's cursor ─────────────────────────────────────────────────────────────────────────────

// The cursor onto `icon`, which is one of the set's.
void moveTo(GameContext& game, std::size_t icon) {
    game.iconLibrary.cursor = icon;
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

// Up: to the row above, which from a page's top row is the bottom row of the page before; nothing from the first
// page's top row.
void stepUp(GameContext& game, const IconLibraryWiring&) {
    const std::size_t at = game.iconLibrary.cursor;
    if (at >= layout::kLibraryColumns) moveTo(game, at - layout::kLibraryColumns);
}

// Down: to the row below when an icon is there, which from a page's bottom row is the top row of the next page;
// to the last icon when the next page has none under the cursor.
void stepDown(GameContext& game, const IconLibraryWiring& wiring) {
    const std::size_t at    = game.iconLibrary.cursor;
    const std::size_t count = shownIcons(game, wiring).size();
    const std::size_t below = at + layout::kLibraryColumns;
    if (below < count) {
        moveTo(game, below);
    } else if (layout::pageOf(count - 1) > layout::pageOf(at)) {
        moveTo(game, count - 1);
    }
}

// A click on a page arrow: the page that way, the cursor on the same place there, or on the last icon when that
// page holds none in that place. Nothing at either end.
void turnPage(GameContext& game, const IconLibraryWiring& wiring, int direction) {
    const std::size_t count = shownIcons(game, wiring).size();
    const std::size_t at    = game.iconLibrary.cursor;
    const std::size_t page  = layout::pageOf(at);
    if (count == 0 || (direction < 0 && page == 0) || (direction > 0 && page + 1 >= layout::pageCount(count))) {
        return;
    }
    const std::size_t there = direction < 0 ? at - layout::kPageIcons : at + layout::kPageIcons;
    moveTo(game, std::min(there, count - 1));
    showCursor(game);
}

// B: back to the sets screen, its cursor on the set the grid showed.
void leaveGrid(GameContext& game, const IconLibraryWiring&) {
    game.iconLibrary.view = IconLibraryView::SETS;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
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

// A, and Start on the built-in set. Only a drawing neither set holds is asked about: nothing else is lost by
// replacing it.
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

// The kept icon under the cursor goes, saved. The cursor stays on its place while an icon closes up into it, and
// goes back to the last otherwise; with none left the grid is empty.
void deleteIcon(GameContext& game, const IconLibraryWiring& wiring) {
    IconLibraryState& ui = game.iconLibrary;
    if (wiring.custom == nullptr || !removeCustomIcon(*wiring.custom, ui.cursor)) {
        return;
    }
    if (wiring.saveCustomIcons) wiring.saveCustomIcons(*wiring.custom);
    const std::size_t left = wiring.custom->icons.size();
    if (ui.cursor >= left) {
        ui.cursor = left == 0 ? 0 : left - 1;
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

// On the sets screen: moving it onto a row puts the cursor there, shown at once; the left button on a row enters
// that set; the back arrow, and the right button anywhere, return to the menu. Returns whether a button was the
// frame's.
bool setsPointerFrame(GameContext& game, const IconLibraryWiring& wiring) {
    IconLibraryState&   ui    = game.iconLibrary;
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    const std::optional<IconLibraryChoice> row = layout::setRowAt(mouse.cursor.x, mouse.cursor.y);
    if (row && (mouse.moved || mouse.clicked) && *row != ui.library) {
        ui.library = *row;
        showCursor(game);
    }
    if (mouse.clicked && row) {
        enterSet(game, wiring);
        return true;
    }
    if (mouseGoesBack(mouse)) {
        leave(game, wiring);
        return true;
    }
    return false;
}

// On the grid: moving it onto an icon puts the cursor there, shown at once; the left button on an icon takes it,
// and on a page arrow turns the page; the back arrow, and the right button anywhere, return to the sets screen.
// Returns whether a button was the frame's.
bool gridPointerFrame(GameContext& game, const IconLibraryWiring& wiring) {
    IconLibraryState&   ui    = game.iconLibrary;
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    const std::size_t                count = shownIcons(game, wiring).size();
    const std::size_t                first = layout::pageOf(ui.cursor) * layout::kPageIcons;
    const std::optional<std::size_t> slot  = layout::slotAt(mouse.cursor.x, mouse.cursor.y);
    const bool                       onIcon = slot && first + *slot < count;
    if (onIcon && (mouse.moved || mouse.clicked) && first + *slot != ui.cursor) {
        ui.cursor = first + *slot;
        showCursor(game);
    }
    if (mouse.clicked && onIcon) {
        pick(game, wiring);
        return true;
    }
    if (mouseGoesBack(mouse)) {
        leaveGrid(game, wiring);
        return true;
    }
    if (const int arrow = layout::pageArrowAt(mouse.cursor.x, mouse.cursor.y); mouse.clicked && arrow != 0) {
        turnPage(game, wiring, arrow);
        return true;
    }
    return false;
}

// ── The tables ────────────────────────────────────────────────────────────────────────────────────

struct Bind {
    Action action;
    void (*effect)(GameContext&, const IconLibraryWiring&);
};

constexpr std::array kSetsBinds{
    Bind{Action::MenuUp, setsUp},   Bind{Action::MenuDown, setsDown}, Bind{Action::Confirm, enterSet},
    Bind{Action::Start, enterSet},  Bind{Action::Back, leave},
};

constexpr std::array kGridBinds{
    Bind{Action::MenuLeft, stepLeft}, Bind{Action::MenuRight, stepRight},
    Bind{Action::MenuUp, stepUp},     Bind{Action::MenuDown, stepDown},
    Bind{Action::Confirm, pick},      Bind{Action::Start, pickOrDelete},
    Bind{Action::Back, leaveGrid},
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
    ui.library          = profileIconIn(wiring, IconLibraryChoice::BUILT_IN) ? IconLibraryChoice::BUILT_IN
                          : profileIconIn(wiring, IconLibraryChoice::CUSTOM) ? IconLibraryChoice::CUSTOM
                                                                             : IconLibraryChoice::BUILT_IN;
    ui.mouseHere        = mouseHereOnOpening(game.joypad.pointer);
    game.flow.gameState = GameState::ICON_LIBRARY;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

void openCustomIconsAt(GameContext& game, const IconLibraryWiring& wiring, const ProfileIcon& icon) {
    IconLibraryState& ui = game.iconLibrary;
    ui.reset();
    ui.mouseHere        = mouseHereOnOpening(game.joypad.pointer);
    game.flow.gameState = GameState::ICON_LIBRARY;
    showGrid(game, IconLibraryChoice::CUSTOM, placeOf(wiring, IconLibraryChoice::CUSTOM, icon).value_or(0));
}

bool libraryHolds(std::span<const ProfileIcon> builtIn, const CustomIcons* custom,
                  const ProfileIcon& icon) noexcept {
    return std::find(builtIn.begin(), builtIn.end(), icon) != builtIn.end() ||
           (custom != nullptr && customIconsHold(*custom, icon));
}

void iconLibrary(GameContext& game, const IconLibraryWiring& wiring) {
    blinkScreenCursor(game);
    IconLibraryState& ui = game.iconLibrary;
    ui.mouseHere         = mouseHereNow(ui.mouseHere, game.joypad.pointer);
    if (ui.question != IconLibraryQuestion::NONE) {
        questionFrame(game, wiring);
    } else if (ui.view == IconLibraryView::SETS) {
        if (!setsPointerFrame(game, wiring)) dispatch(game, wiring, kSetsBinds);
    } else if (!gridPointerFrame(game, wiring)) {
        dispatch(game, wiring, kGridBinds);
    }
}

void installIconLibrary(GameStateDispatcher& dispatcher, IconLibraryWiring wiring) {
    dispatcher.setHandler(GameState::ICON_LIBRARY, [wiring = std::move(wiring)](GameContext& g) {
        iconLibrary(g, wiring);
    });
}

}  // namespace kirpich::systems
