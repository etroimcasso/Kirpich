#pragma once

// The Game Boy's buttons on the screen, for a finger: the engine's controls for the Game Boy's picture - the D-pad,
// the round A and B, and the pills Select and Start - at the engine's places and in its default look. What each one
// drives is the action map's: actionMapFor binds every action of a button to that button's control
// (touchSourceFor, systems/controls.h), so these controls carry no rows of their own.

#include <retropp/virtual_controls.h>

#include "state/platform.h"

namespace kirpich::systems {

// The controls the host hands to the platform, updates every tick and draws in every frame. Where the buttons are on
// the screen (`onScreen`, kControlsOnTheScreen) they are shown while a finger is the active device and pressed by a
// finger; elsewhere they are neither drawn nor pressed, so a touchscreen on the desktop stays the pointer alone.
[[nodiscard]] retropp::VirtualControls touchControlsFor(bool onScreen = kControlsOnTheScreen);

}  // namespace kirpich::systems
