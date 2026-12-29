// The Game Boy's buttons on the screen: the engine's controls for the Game Boy's picture, keyed as the action map
// names them (touchSourceFor), shown at a finger's touch where the buttons are on the screen and nowhere else.

#include <gtest/gtest.h>

#include <cstddef>
#include <variant>

#include <retropp/virtual_controls.h>

#include "state/controls.h"
#include "systems/controls.h"
#include "systems/touch_controls.h"

namespace {

using kirpich::GbButton;
using kirpich::kGbButtonCount;
using kirpich::systems::touchControlsFor;
using kirpich::systems::touchSourceFor;
using retropp::ControlPart;

// Every button's control is in the layout: a D-pad for the four directions, a button for A, B, Start and Select,
// and nothing else, so no row of the map names a control the player cannot see.
TEST(TouchControls, TheLayoutIsTheControlsTheMapNames) {
    const retropp::VirtualControls controls = touchControlsFor(true);
    EXPECT_EQ(controls.controls.size(), 5u);
    for (std::size_t i = 0; i < kGbButtonCount; ++i) {
        const auto                         button  = static_cast<GbButton>(i);
        const retropp::VirtualControl      source  = touchSourceFor(button);
        const retropp::AnyVirtualControl*  control = controls.find(source.control);
        ASSERT_NE(control, nullptr) << "button " << i;
        if (source.part == ControlPart::Press) {
            EXPECT_TRUE(std::holds_alternative<retropp::VirtualButton>(*control)) << "button " << i;
        } else {
            EXPECT_TRUE(std::holds_alternative<retropp::VirtualDpad>(*control)) << "button " << i;
        }
    }
}

// Where the buttons are on the screen they show while a finger is the active device; elsewhere they are neither
// drawn nor pressed.
TEST(TouchControls, TheyShowAtAFingersTouchOnlyWhereTheButtonsAreOnTheScreen) {
    EXPECT_EQ(touchControlsFor(true).visibility, retropp::ControlVisibility::WhileTouch);
    EXPECT_EQ(touchControlsFor(false).visibility, retropp::ControlVisibility::Never);
}

}  // namespace
