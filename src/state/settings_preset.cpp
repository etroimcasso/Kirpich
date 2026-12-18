#include "state/settings_preset.h"

namespace kirpich {

void applySettingsPreset(Settings& settings, SettingsPreset preset) noexcept {
    const bool enhanced = preset == SettingsPreset::ENHANCED;
    settings.ghostPiece = enhanced;
    settings.newModes   = enhanced;
    settings.fixAudio   = enhanced;
    settings.showStats  = enhanced;
    settings.nameDigits = enhanced;
    settings.dmg.enabled =
        preset == SettingsPreset::PURIST ? DmgEnabled::ALL : DmgEnabled::OFF;
}

}  // namespace kirpich
