#include "render/screens/profile/profile.h"

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"                           // SquareSfxId
#include "render/screens/connect/connect.h"     // openConnectMenu, returnToConnectMenu
#include "render/screens/profile/layout.h"       // editProfileAt, editRowAt
#include "retropp/input.h"                      // actionId
#include "systems/back_button.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"            // blinkScreenCursor, kScreenBlinkFrames
#include "systems/text_field.h"
#include "systems/yes_no_question.h"

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

// Whether the mouse is here as one of these screens opens.
void findMouse(GameContext& game) {
    game.profileScreen.mouseHere = mouseHereOnOpening(game.joypad.pointer);
}

// And what each does every frame: it keeps that up to date, and blinks the cursor.
void beginFrame(GameContext& game) {
    blinkScreenCursor(game);
    game.profileScreen.mouseHere = mouseHereNow(game.profileScreen.mouseHere, game.joypad.pointer);
}

// What every change of picture does: the cursor shown and the blink armed, so the new one opens with
// its cursor on.
void showCursor(GameContext& game) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
}

void moveTo(GameContext& game, GameState state) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
    findMouse(game);
    game.flow.gameState = state;
}

// ── The profile ───────────────────────────────────────────────────────────────────────────────────

void openEditMenu(GameContext& game, const ProfileWiring&) {
    game.profileScreen.editRow = EditProfileRow::USERNAME;
    moveTo(game, GameState::EDIT_PROFILE);
}

void leaveProfile(GameContext& game, const ProfileWiring&) {
    returnToConnectMenu(game, ConnectMenuRow::PROFILE);
}

// The mouse on the profile. Returns whether one of its buttons was the frame's: the left one on `edit profile` or
// on the back arrow, or the right one anywhere.
bool profilePointerFrame(GameContext& game, const ProfileWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    if (mouse.clicked && render::profile::editProfileAt(mouse.cursor.x, mouse.cursor.y)) {
        openEditMenu(game, wiring);
        return true;
    }
    if (mouseGoesBack(mouse)) {
        leaveProfile(game, wiring);
        return true;
    }
    return false;
}

// ── The edit profile menu ─────────────────────────────────────────────────────────────────────────

// Up and Down, stopping at either end. A move cues the menu move; an end stop says nothing.
void walkRows(GameContext& game, int delta) {
    EditProfileRow& row  = game.profileScreen.editRow;
    const int       next = static_cast<int>(row) + delta;
    if (next < 0 || next >= kEditProfileRowCount) {
        return;
    }
    row = static_cast<EditProfileRow>(next);
    cue(game, SquareSfxId::TINK);
}

void leaveEditMenu(GameContext& game, const ProfileWiring&) { moveTo(game, GameState::PROFILE); }

// Raise the name screen, holding the player's username, the pick on its first place.
void openNaming(GameContext& game, const ProfileWiring& wiring) {
    ProfileScreenState& ui = game.profileScreen;
    ui.naming              = true;
    findMouse(game);
    openTextField(ui.name, kUsernameLength, kNameWheel, TextFieldEntry::IN_ORDER);
    if (wiring.profile != nullptr && wiring.profile->name) {
        std::copy(wiring.profile->name->begin(), wiring.profile->name->end(), ui.name.text.begin());
    }
    game.flow.keyRepeatTimer = 0;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

// A or Start: the row's screen, or the way out.
void chooseRow(GameContext& game, const ProfileWiring& wiring) {
    switch (game.profileScreen.editRow) {
        case EditProfileRow::USERNAME:
            openNaming(game, wiring);
            return;
        case EditProfileRow::ICON_EDITOR:
            if (wiring.openIconEditor) wiring.openIconEditor(game);
            return;
        case EditProfileRow::ICON_LIBRARY:
            if (wiring.openIconLibrary) wiring.openIconLibrary(game);
            return;
        case EditProfileRow::RESET_ICON:
            if (wiring.profile != nullptr && iconCanReset(*wiring.profile)) {
                game.profileScreen.askingReset = true;
                openYesNoQuestion(game, game.profileScreen.answerYes);
            }
            return;
        case EditProfileRow::EXIT:
            leaveEditMenu(game, wiring);
            return;
    }
}

// The mouse on the menu. Moving it onto a row puts the cursor there, shown at once. Returns whether one of its
// buttons was the frame's: the left one on the back arrow or a row, or the right one anywhere.
bool editPointerFrame(GameContext& game, const ProfileWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    if (mouseGoesBack(mouse)) {
        leaveEditMenu(game, wiring);
        return true;
    }
    const std::optional<EditProfileRow> row = render::profile::editRowAt(mouse.cursor.x, mouse.cursor.y);
    if (row && (mouse.moved || mouse.clicked)) {
        game.profileScreen.editRow = *row;
        showCursor(game);
    }
    if (mouse.clicked && row) {
        chooseRow(game, wiring);
        return true;
    }
    return false;
}

// The question's frame: "yes" takes the icon back to undrawn and saves the profile, and "no" and B leave it. An
// answer returns to the menu, its cursor still on `reset icon`.
void resetFrame(GameContext& game, const ProfileWiring& wiring) {
    ProfileScreenState&  ui     = game.profileScreen;
    const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES && wiring.profile != nullptr) {
        wiring.profile->iconEdited = false;
        wiring.profile->icon       = blankProfileIcon();
        if (wiring.save) wiring.save(*wiring.profile);
    }
    ui.askingReset = false;
    closeYesNoQuestion(game, ui.answerYes);
}

// ── The name screen ───────────────────────────────────────────────────────────────────────────────

// The username the field spells, or nothing when its eight places are spaces.
std::optional<Username> writtenName(const GameContext& game) {
    Username written{};
    std::copy_n(game.profileScreen.name.text.begin(), kUsernameLength, written.begin());
    return usernameFrom(written);
}

// What is written becomes the username - or none, where nothing is - and the profile is saved.
void saveName(const GameContext& game, const ProfileWiring& wiring) {
    if (wiring.profile != nullptr) {
        wiring.profile->name = writtenName(game);
        if (wiring.save) wiring.save(*wiring.profile);
    }
}

// Where the name screen goes when it closes. Over the menu it uncovers it, the cursor still on `username`,
// and finishing the name is a tick rather than a change of screen. Over the notice a finished username goes
// on to the connection menu two-player Start was asking for, and anything else uncovers the notice.
void leaveNaming(GameContext& game, bool finished) {
    const bool overNotice     = game.flow.gameState == GameState::USERNAME_REQUIRED;
    game.profileScreen.naming = false;
    cue(game, finished && !overNotice ? SquareSfxId::TINK : SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
    if (overNotice && finished && writtenName(game)) {
        openConnectMenu(game);
    }
}

// The name screen's frame: the mouse's way back, and then its field's. The username is its one field, so there is no
// next one.
void namingFrame(GameContext& game, const ProfileWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        leaveNaming(game, false);
        return;
    }
    // The left button on one of the picked place's arrows turns it, and on a place picks it, as on the connect
    // screens' fields.
    if (mouse.onScreen && mouse.clicked) {
        clickTextField(game, game.profileScreen.name, render::profile::kNameField, true);
        return;
    }
    switch (textFieldFrame(game, game.profileScreen.name)) {
        case TextFieldResult::FINISHED:
            saveName(game, wiring);
            leaveNaming(game, true);
            return;
        case TextFieldResult::BACKED_OUT:
            leaveNaming(game, false);
            return;
        case TextFieldResult::EDITING:
        case TextFieldResult::NEXT_FIELD:
            return;
    }
}

// ── The notice ────────────────────────────────────────────────────────────────────────────────────

void returnToTitle(GameContext& game, const ProfileWiring&) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    game.flow.gameState = GameState::INIT_TITLE_SCREEN;
}

// ── The tables ────────────────────────────────────────────────────────────────────────────────────

struct Bind {
    Action action;
    void (*effect)(GameContext&, const ProfileWiring&);
};

constexpr std::array kProfileBinds{
    Bind{Action::Confirm, openEditMenu},
    Bind{Action::Start, openEditMenu},
    Bind{Action::Back, leaveProfile},
};

constexpr std::array kEditBinds{
    Bind{Action::MenuUp, [](GameContext& g, const ProfileWiring&) { walkRows(g, -1); }},
    Bind{Action::MenuDown, [](GameContext& g, const ProfileWiring&) { walkRows(g, +1); }},
    Bind{Action::Confirm, chooseRow},
    Bind{Action::Start, chooseRow},
    Bind{Action::Back, leaveEditMenu},
};

constexpr std::array kRequiredBinds{
    Bind{Action::Confirm, openNaming},
    Bind{Action::Start, openNaming},
    Bind{Action::Back, returnToTitle},
};

// The first press the table answers is the frame's.
void dispatch(GameContext& game, const ProfileWiring& wiring, std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring);
            return;
        }
    }
}

}  // namespace

bool iconCanReset(const PlayerProfile& profile) noexcept { return profile.iconEdited; }

void openProfile(GameContext& game) {
    game.profileScreen.reset();
    showCursor(game);
    findMouse(game);
    game.flow.gameState = GameState::PROFILE;
}

void openUsernameRequired(GameContext& game) {
    game.profileScreen.reset();
    moveTo(game, GameState::USERNAME_REQUIRED);
}

bool profileNaming(const GameContext& game) noexcept {
    const GameState state = game.flow.gameState;
    return (state == GameState::EDIT_PROFILE || state == GameState::USERNAME_REQUIRED) &&
           game.profileScreen.naming;
}

void profileScreen(GameContext& game, const ProfileWiring& wiring) {
    beginFrame(game);
    if (!profilePointerFrame(game, wiring)) {
        dispatch(game, wiring, kProfileBinds);
    }
}

void editProfile(GameContext& game, const ProfileWiring& wiring) {
    beginFrame(game);
    if (game.profileScreen.naming) {
        namingFrame(game, wiring);
    } else if (game.profileScreen.askingReset) {
        resetFrame(game, wiring);
    } else if (!editPointerFrame(game, wiring)) {
        dispatch(game, wiring, kEditBinds);
    }
}

void usernameRequired(GameContext& game, const ProfileWiring& wiring) {
    beginFrame(game);
    const PointerState& mouse = game.joypad.pointer;
    if (game.profileScreen.naming) {
        namingFrame(game, wiring);
    } else if (mouse.onScreen && mouse.rightClicked) {
        returnToTitle(game, wiring);
    } else if (mouse.onScreen && mouse.clicked) {
        // The left button on `b back` returns to the title screen, as B does; anywhere else it raises the name
        // screen, as A does.
        if (render::profile::requiredBackAt(mouse.cursor.x, mouse.cursor.y)) {
            returnToTitle(game, wiring);
        } else {
            openNaming(game, wiring);
        }
    } else {
        dispatch(game, wiring, kRequiredBinds);
    }
}

void installProfileScreens(GameStateDispatcher& dispatcher, ProfileWiring wiring) {
    dispatcher.setHandler(GameState::PROFILE, [wiring](GameContext& g) { profileScreen(g, wiring); });
    dispatcher.setHandler(GameState::EDIT_PROFILE, [wiring](GameContext& g) { editProfile(g, wiring); });
    dispatcher.setHandler(GameState::USERNAME_REQUIRED, [wiring = std::move(wiring)](GameContext& g) {
        usernameRequired(g, wiring);
    });
}

}  // namespace kirpich::systems
