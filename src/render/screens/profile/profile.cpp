#include "render/screens/profile/profile.h"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"                           // SquareSfxId
#include "render/screens/connect/connect.h"     // returnToConnectMenu
#include "retropp/input.h"                      // actionId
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

// What every change of picture does: the cursor shown and the blink armed, so the new one opens with
// its cursor on.
void showCursor(GameContext& game) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
}

void moveTo(GameContext& game, GameState state) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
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

// The name screen, holding the player's username, the pick on its first place.
void openNaming(GameContext& game, const ProfileWiring& wiring) {
    ProfileScreenState& ui = game.profileScreen;
    ui.naming              = true;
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
        case EditProfileRow::USER_ICON:
            if (wiring.openIconEditor) wiring.openIconEditor(game);
            return;
        case EditProfileRow::EXIT:
            leaveEditMenu(game, wiring);
            return;
        case EditProfileRow::RESET_ICON:
            if (wiring.profile != nullptr && iconCanReset(*wiring.profile)) {
                game.profileScreen.askingReset = true;
                openYesNoQuestion(game, game.profileScreen.answerYes);
            }
            return;
    }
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

// Back to the menu, its cursor still on `username`.
void closeNaming(GameContext& game, SquareSfxId sound) {
    game.profileScreen.naming = false;
    cue(game, sound);
    showCursor(game);
}

// What is written becomes the username - or none, where nothing is - and the profile is saved.
void finishName(GameContext& game, const ProfileWiring& wiring) {
    if (wiring.profile != nullptr) {
        const TextField& field = game.profileScreen.name;
        Username         written{};
        std::copy_n(field.text.begin(), kUsernameLength, written.begin());
        wiring.profile->name = usernameFrom(written);
        if (wiring.save) wiring.save(*wiring.profile);
    }
    closeNaming(game, SquareSfxId::TINK);
}

// The name screen's frame is its field's. The username is its one field, so there is no next one.
void namingFrame(GameContext& game, const ProfileWiring& wiring) {
    switch (textFieldFrame(game, game.profileScreen.name)) {
        case TextFieldResult::FINISHED:
            finishName(game, wiring);
            return;
        case TextFieldResult::BACKED_OUT:
            closeNaming(game, SquareSfxId::CHANGE_SCREEN);
            return;
        case TextFieldResult::EDITING:
        case TextFieldResult::NEXT_FIELD:
            return;
    }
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
    game.flow.gameState = GameState::PROFILE;
}

bool profileNaming(const GameContext& game) noexcept {
    return game.flow.gameState == GameState::EDIT_PROFILE && game.profileScreen.naming;
}

void profileScreen(GameContext& game, const ProfileWiring& wiring) {
    blinkScreenCursor(game);
    dispatch(game, wiring, kProfileBinds);
}

void editProfile(GameContext& game, const ProfileWiring& wiring) {
    blinkScreenCursor(game);
    if (game.profileScreen.naming) {
        namingFrame(game, wiring);
    } else if (game.profileScreen.askingReset) {
        resetFrame(game, wiring);
    } else {
        dispatch(game, wiring, kEditBinds);
    }
}

void installProfileScreens(GameStateDispatcher& dispatcher, ProfileWiring wiring) {
    dispatcher.setHandler(GameState::PROFILE, [wiring](GameContext& g) { profileScreen(g, wiring); });
    dispatcher.setHandler(GameState::EDIT_PROFILE, [wiring = std::move(wiring)](GameContext& g) {
        editProfile(g, wiring);
    });
}

}  // namespace kirpich::systems
