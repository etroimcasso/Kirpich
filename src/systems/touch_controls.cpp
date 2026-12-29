#include "systems/touch_controls.h"

namespace kirpich::systems {

retropp::VirtualControls touchControlsFor(bool onScreen) {
    // The preset's places and look with no actions named: its own rows are empty, and the map binds the controls.
    retropp::VirtualControls controls = retropp::presets::gameBoy({}).layout;
    controls.visibility = onScreen ? retropp::ControlVisibility::WhileTouch : retropp::ControlVisibility::Never;
    return controls;
}

}  // namespace kirpich::systems
