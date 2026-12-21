#pragma once

// Whether the player is typing: the one answer the host asks before it declares text input.

#include "systems/game_context.h"

namespace kirpich::systems {

// Whether a text field or a number entry is being written in the state `game` is in: a connect screen's
// field once it is entered (connectFieldFocused, render/screens/connect/connect.h), the rotation editor's
// name (rotationEditorNaming, render/screens/rotation_editor/rotation_editor.h), the player's username, on
// the name screen the edit profile menu and the notice that a username is required both raise
// (profileNaming, render/screens/profile/profile.h), the palette editor's entered value
// (paletteEditorEntering, render/screens/palette_editor/palette_editor.h), or a top-score name
// (topScoreNaming, systems/high_scores.h). The host declares text input for
// every tick this holds (retropp::Platform::textInput), so what the keyboard types reaches the field or the
// entry and the keys that type drive no action. A screen that gains a field or an entry adds its answer
// here.
[[nodiscard]] bool textFieldFocused(const GameContext& game) noexcept;

}  // namespace kirpich::systems
