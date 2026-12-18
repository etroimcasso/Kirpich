#pragma once

// The three ways a first launch can set the game up, and what each one sets.
//
// The first-launch screen (render/screens/first_launch/) asks a new player how they prefer their game and
// applies the answer to their settings once. A preset is no mode: nothing remembers which one was taken, and
// every setting it touches stays the player's to change on the settings screen afterwards.
//
// A preset sets the five enhancements - the ghost piece, the new game types, the audio fix, the statistics
// and the name digits - and whether the DMG look is drawn. Every other setting keeps the value it has.
//
//   PURIST    every enhancement off, the DMG look drawn whole (DmgEnabled::ALL)
//   ORIGINAL  every enhancement off, the DMG look off - the settings a player has before choosing anything
//   ENHANCED  every enhancement on, the DMG look off

#include <cstdint>

#include "state/settings.h"

namespace kirpich {

// The presets, in the order the first-launch screen lists them.
enum class SettingsPreset : std::uint8_t { PURIST = 0, ORIGINAL = 1, ENHANCED = 2 };

// How many presets there are. Tied to the last enumerator so the two cannot drift.
inline constexpr int kSettingsPresetCount = static_cast<int>(SettingsPreset::ENHANCED) + 1;

// Set `preset`'s values in `settings`: the five enhancement flags and DmgMode::enabled. The DMG look's own
// parts and contrast are left as they are, as is everything else.
void applySettingsPreset(Settings& settings, SettingsPreset preset) noexcept;

}  // namespace kirpich
