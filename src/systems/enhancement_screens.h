#pragma once

// The enhancement screens' own content: what the ghost, name-digits, fixes and new-modes screens say,
// which flag each option binds, and the install that puts all four onto the dispatcher.
//
// The carousel (systems/carousel_screen.h) and the mode screen (systems/mode_screen.h) are the
// machines and own no words; the host (src/main.cpp) is the wiring and owns no content. This unit is
// where the content lives - the option tables and the prose under each enable row - so a new fix, a
// new screen or a reworded description is an edit here, never in the host. The host contributes the
// two things that are genuinely its own: the settings the flags reach into, and the seam a change
// fires.
//
// The option counts are published so the number of options each carousel holds can be read without its
// table. Each count is static-asserted against its table in the .cpp, so the two cannot drift.

#include <cstddef>
#include <functional>

#include "state/settings.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::systems {

class GameStateDispatcher;

// How many options each carousel offers. The fixes screen grows as quirks worth offering back are
// found; the ghost and name-digits screens are one option by nature.
inline constexpr std::size_t kFixesOptionCount      = 1;
inline constexpr std::size_t kGhostOptionCount      = 1;
inline constexpr std::size_t kNameDigitsOptionCount = 1;

// Install all four enhancement screens - the fixes carousel on FIXES_SCREEN, the ghost carousel on
// GHOST_SCREEN, the name-digits carousel on NAME_DIGITS_SCREEN, and the new-modes screen on
// MODE_SCREEN - with their options bound to `settings`' flags. `changed` fires on every toggle, which
// is where the host applies and saves; leaving any of them returns to the settings screen through the
// settings wiring.
//
// `settings` is held by reference in the installed handlers, so it must outlive the dispatcher -
// the same lifetime the settings wiring's own pointer already demands.
void installEnhancementScreens(GameStateDispatcher& dispatcher, Settings& settings,
                               std::function<void()> changed, SettingsWiring settingsWiring);

}  // namespace kirpich::systems
