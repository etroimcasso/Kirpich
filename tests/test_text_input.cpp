// Whether the host declares text input (src/systems/text_input.h): true exactly while one of the
// game's text fields is being written, whichever screen it is on.

#include <gtest/gtest.h>

#include <cstddef>

#include <kirpich/game_state.h>

#include "render/screens/connect/connect.h"
#include "render/screens/rotation_editor/rotation_editor.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"  // kGameStateCount
#include "systems/high_scores.h"            // topScoreNaming
#include "systems/text_input.h"

using kirpich::ConnectDirectRow;
using kirpich::GameState;
using kirpich::systems::GameContext;
using kirpich::systems::textFieldFocused;

// No state types on its own but the top-score name entry, whose whole screen is its name: from boot, no
// other state has a field entered - the direct screen opens with the cursor on its address, and the
// address is not entered until A or a click.
TEST(TextInput, NothingTypesUntilAFieldIsEntered) {
    for (std::size_t i = 0; i < kirpich::systems::kGameStateCount; ++i) {
        GameContext game;
        game.flow.gameState = static_cast<GameState>(i);
        EXPECT_EQ(textFieldFocused(game), game.flow.gameState == GameState::ENTER_TOP_SCORE) << "state " << i;
    }
}

// A top-score name types for as long as it is being entered, and stops when the entry submits.
TEST(TextInput, ATopScoreNameTypes) {
    GameContext game;
    game.flow.gameState = GameState::ENTER_TOP_SCORE;
    EXPECT_TRUE(textFieldFocused(game));
    EXPECT_TRUE(kirpich::systems::topScoreNaming(game));
    game.flow.gameState = GameState::TYPE_A_LEVEL_SELECTION;
    EXPECT_FALSE(textFieldFocused(game));
}

// A connect field types once it is entered, and not while the cursor only stands on its row.
TEST(TextInput, AConnectFieldTypesOnceEntered) {
    GameContext game;
    game.flow.gameState = GameState::CONNECT_DIRECT;
    for (const ConnectDirectRow row : {ConnectDirectRow::ADDRESS, ConnectDirectRow::PASSWORD}) {
        game.connect.directRow    = row;
        game.connect.fieldEntered = false;
        EXPECT_FALSE(textFieldFocused(game));
        game.connect.fieldEntered = true;
        EXPECT_TRUE(textFieldFocused(game));
    }
    game.connect.directRow = ConnectDirectRow::CONNECT;
    EXPECT_FALSE(textFieldFocused(game)) << "no field on the row";
}

// The rotation editor types while its name screen is up, under the held preview too, and in no other
// state whatever the editor's state was left holding.
TEST(TextInput, TheRotationEditorsNameTypes) {
    GameContext game;
    game.flow.gameState = GameState::ROTATION_EDITOR;
    EXPECT_FALSE(textFieldFocused(game));
    game.rotationEditor.naming = true;
    EXPECT_FALSE(textFieldFocused(game)) << "the name screen is up, its field not entered";
    game.rotationEditor.name.entered = true;
    EXPECT_TRUE(textFieldFocused(game));
    game.rotationEditor.previewing = true;
    EXPECT_TRUE(textFieldFocused(game));
    game.flow.gameState = GameState::STATS_SCREEN;
    EXPECT_FALSE(textFieldFocused(game));
    EXPECT_FALSE(kirpich::systems::rotationEditorNaming(game));
}

// The profile's username types while its name screen is up, over the menu or over the notice, and in no
// other state whatever the profile screens' state was left holding.
TEST(TextInput, TheProfilesUsernameTypes) {
    GameContext game;
    game.flow.gameState = GameState::EDIT_PROFILE;
    EXPECT_FALSE(textFieldFocused(game));
    game.profileScreen.naming = true;
    EXPECT_FALSE(textFieldFocused(game)) << "the name screen is up, its field not entered";
    game.profileScreen.name.entered = true;
    EXPECT_TRUE(textFieldFocused(game));
    game.flow.gameState = GameState::USERNAME_REQUIRED;
    EXPECT_TRUE(textFieldFocused(game));
    for (const GameState state : {GameState::PROFILE, GameState::ICON_EDITOR, GameState::ICON_LIBRARY,
                                  GameState::CONNECT_MENU}) {
        game.flow.gameState = state;
        EXPECT_FALSE(textFieldFocused(game)) << static_cast<int>(state);
    }
}
