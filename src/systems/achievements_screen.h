#pragma once

// The achievements screen's logic: which section is on the page, where the cursor sits, which badge
// is open, and what a press does to those. It draws nothing and names no drawing type - the picture
// is a function of this state, built by the components under src/render/screens/achievements/.
//
// One section is on the page at a time. The cursor walks that section's badges; walking off the
// bottom turns to the next section and off the top to the previous, keeping its column and landing in
// the row it stepped into, so the whole set is one continuous grid whose only end stops are the first
// section's top and the last section's bottom. A opens the badge under the cursor, B closes an open
// badge or leaves the screen.
//
// The mouse does the same from the picture: moving onto a badge puts the cursor on it and a click opens it; a
// click on the page arrow above the heading turns to the section above, and on the one below the grid to the
// section below, as Up on the top row and Down on the bottom row do; the back arrow at the top left, drawn while
// the mouse is over the picture, and the right button leave. With a badge open, a click anywhere and the right
// button close it.
//
// Input is the mouse, then a dispatch table - one table per mode, mapping an action to what it does to the state -
// so what a button does is data a reader sees in one place.

#include <cstddef>
#include <cstdint>
#include <string_view>

#include <kirpich/game_state.h>

#include "systems/achievements.h"  // AchievementDef, AchievementSection, achievementSet
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// How many themed sections there are - one page each. Tied to the last section so the page count and
// the section enum cannot drift.
inline constexpr std::size_t kAchievementSectionCount =
    static_cast<std::size_t>(AchievementSection::THE_LONG_GAME) + 1;

// The grid is this many badges across; the row count follows from how many a section holds. Three
// columns keeps the widest section (six badges) to two rows. The cursor law owns it, because how many
// columns there are is what turns a position into a row and a column.
inline constexpr std::size_t kAchievementGridCols = 3;

// The section at a stored index, clamped so a stale value names a real section.
[[nodiscard]] AchievementSection achievementSectionAt(std::uint8_t index) noexcept;

// A section's heading. The set groups by section but does not name the groups, so the names live with
// the screen that shows them.
[[nodiscard]] std::string_view achievementSectionTitle(AchievementSection section) noexcept;

// How many badges a section holds, and the one at a position in it. The set is grouped by section in
// id order, so a section is a run of it; a position past the run clamps to the last.
[[nodiscard]] std::size_t           achievementSectionBadgeCount(AchievementSection section) noexcept;
[[nodiscard]] const AchievementDef& achievementSectionBadge(AchievementSection section,
                                                            std::size_t        position) noexcept;

// Whether the player has earned a given achievement.
[[nodiscard]] bool achievementUnlocked(const AchievementState& earned, AchievementId id) noexcept;

// ── State handlers ────────────────────────────────────────────────────────────────────────────────

// Open the screen at the first section, first badge, nothing open, with the shared cursor blink armed and
// whether the mouse is already over the picture (mouseHereOnOpening, systems/back_button.h), and enter it
// through the screen stack (pushScreen, systems/screen_stack.h), so leaving returns to the screen that opened
// it. It is drawn from the frame it opens on; it writes no background map and no object buffer and saves no
// caller.
void openAchievementsScreen(GameContext& game);

// One frame: blink the cursor, bring the mouse's presence up to date, read the mouse, and, when no mouse
// button was the frame's, run the active input table. Mutates only state.
void achievementsScreen(GameContext& game);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

void installAchievementsScreen(GameStateDispatcher& dispatcher);

}  // namespace kirpich::systems
