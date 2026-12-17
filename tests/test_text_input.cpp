// Whether the host declares text input (src/systems/text_input.h): true exactly while one of the
// game's text fields has the cursor, whichever screen it is on.

#include <gtest/gtest.h>

#include <cstddef>

#include <kirpich/game_state.h>

#include "render/screens/connect/connect.h"
#include "render/screens/rotation_editor/rotation_editor.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"  // kGameStateCount
#include "systems/text_input.h"

using kirpich::ConnectDirectRow;
using kirpich::GameState;
using kirpich::systems::GameContext;
using kirpich::systems::textFieldFocused;

// No state types on its own: from boot, every state but the direct screen - which opens on its address -
// has no field with the cursor.
TEST(TextInput, NothingTypesUntilAFieldHasTheCursor) {
    for (std::size_t i = 0; i < kirpich::systems::kGameStateCount; ++i) {
        GameContext game;
        game.flow.gameState = static_cast<GameState>(i);
        EXPECT_EQ(textFieldFocused(game), game.flow.gameState == GameState::CONNECT_DIRECT)
            << "state " << i;
    }
}

TEST(TextInput, AConnectFieldTypes) {
    GameContext game;
    game.flow.gameState = GameState::CONNECT_DIRECT;
    for (const ConnectDirectRow row : {ConnectDirectRow::ADDRESS, ConnectDirectRow::PASSWORD}) {
        game.connect.directRow = row;
        EXPECT_TRUE(textFieldFocused(game));
    }
    game.connect.directRow = ConnectDirectRow::CONNECT;
    EXPECT_FALSE(textFieldFocused(game));
}

// The rotation editor types while its name screen is up, under the held preview too, and in no other
// state whatever the editor's state was left holding.
TEST(TextInput, TheRotationEditorsNameTypes) {
    GameContext game;
    game.flow.gameState = GameState::ROTATION_EDITOR;
    EXPECT_FALSE(textFieldFocused(game));
    game.rotationEditor.naming = true;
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
    EXPECT_TRUE(textFieldFocused(game));
    game.flow.gameState = GameState::USERNAME_REQUIRED;
    EXPECT_TRUE(textFieldFocused(game));
    for (const GameState state : {GameState::PROFILE, GameState::ICON_EDITOR, GameState::ICON_LIBRARY,
                                  GameState::CONNECT_MENU}) {
        game.flow.gameState = state;
        EXPECT_FALSE(textFieldFocused(game)) << static_cast<int>(state);
    }
}
