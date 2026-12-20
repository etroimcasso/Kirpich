#pragma once

// Where the Display settings screen puts things, in viewport pixels.
//
// Every number here is derived from the settings screens' shared cell grid (systems/settings_screen.h,
// through render/components/cell_grid.h), so the screen's heading, rows and cursor sit exactly where the
// settings screen puts its own. Shared by the screen function and by the tests that read it back.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "render/components/cell_grid.h"
#include "state/display_settings_state.h"
#include "systems/settings_screen.h"

namespace kirpich::render::display_settings {

inline constexpr std::string_view kHeading = "display";

inline constexpr int kHeadingX = optionHeadingX(kHeading.size());
inline constexpr int kHeadingY = kOptionHeadingY;
inline constexpr int kPitch    = kOptionCell;
inline constexpr int kCursorX  = kOptionCursorX;

// The map row each option sits on: the first four lines a settings page lays its rows on.
[[nodiscard]] constexpr std::size_t lineFor(kirpich::DisplaySettingsRow row) noexcept {
    return systems::kSettingsFirstRow +
           systems::kSettingsRowStride * static_cast<std::size_t>(row);
}

inline constexpr std::size_t kFullscreenLine = lineFor(kirpich::DisplaySettingsRow::FULLSCREEN);
inline constexpr std::size_t kSizeLine       = lineFor(kirpich::DisplaySettingsRow::WINDOW_SCALE);
inline constexpr std::size_t kScalingLine    = lineFor(kirpich::DisplaySettingsRow::SCALING);
inline constexpr std::size_t kAspectLine     = lineFor(kirpich::DisplaySettingsRow::ASPECT);

// Each row is the shared selector (render/components/selector.h): its label, and its options in the order Left
// and Right step them.
inline constexpr std::string_view                kFullscreenLabel = "fullscreen";
inline constexpr std::array<std::string_view, 2> kFullscreenOptions{"off", "on"};
inline constexpr std::string_view                kSizeLabel = "wndw size";

// The scaling and aspect rows' words. They are wide rows (wideOptionRowLayout, render/components/cell_grid.h),
// so each label fits the wide label and each value the wide value field.
inline constexpr std::string_view                kScalingLabel = "scaling";
inline constexpr std::string_view                kFitValue     = "fit";
inline constexpr std::string_view                kIntegerValue = "integer";
inline constexpr std::array<std::string_view, 2> kScalingOptions{kFitValue, kIntegerValue};
inline constexpr std::string_view                kAspectLabel = "aspect";
inline constexpr std::string_view                kSquareValue = "square";
inline constexpr std::string_view                kWideValue   = "wide";
inline constexpr std::array<std::string_view, 2> kAspectOptions{kSquareValue, kWideValue};

static_assert(kScalingLabel.size() <= systems::kWideOptionLabelWidth);
static_assert(kAspectLabel.size() <= systems::kWideOptionLabelWidth);
static_assert(kFitValue.size() <= systems::kWideOptionValueWidth);
static_assert(kIntegerValue.size() <= systems::kWideOptionValueWidth);
static_assert(kSquareValue.size() <= systems::kWideOptionValueWidth);
static_assert(kWideValue.size() <= systems::kWideOptionValueWidth);

[[nodiscard]] constexpr int cursorY(kirpich::DisplaySettingsRow row) noexcept {
    return optionPixels(lineFor(row));
}

// The content draws over the backdrop.
inline constexpr std::int32_t kContentZ = 10;

}  // namespace kirpich::render::display_settings
