#include "assets/first_start.h"

#include <array>

#include "assets/extract.h"
#include "assets/file_dialog.h"
#include "assets/presence.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>

#include <spdlog/spdlog.h>

namespace kirpich::assets {

std::optional<std::filesystem::path> promptForRom() {
    // Kirpich has no window of its own yet at this point in startup, so the dialog has none over it, which every
    // supported platform allows.
    const std::array<FileFilter, 2> filters{
        FileFilter{.name = "Game Boy ROM", .pattern = "gb"},
        FileFilter{.name = "All files", .pattern = "*"},
    };
    FileDialog dialog;
    dialog.openToRead("Locate your Game Boy Tetris ROM", filters, nullptr);

    // Wait for the answer. Pumping events is required, not merely polite: the portal-based dialogs on Linux run
    // over DBus and never complete without it. Nothing else is running yet, so the wait is the whole program.
    std::optional<FileDialogAnswer> answer = dialog.poll();
    while (!answer) {
        SDL_PumpEvents();
        SDL_Delay(10);
        answer = dialog.poll();
    }

    switch (answer->end) {
        case FileDialogEnd::CHOSEN:
            return answer->path;
        case FileDialogEnd::CANCELLED:
            return std::nullopt;
        case FileDialogEnd::FAILED:
            spdlog::error("The file dialog could not be opened: {}",
                          answer->error.empty() ? "no reason given" : answer->error);
            return std::nullopt;
    }
    return std::nullopt;
}

bool ensureAssetsPresent(const std::function<void(const std::string&)>& report) {
    PresenceResult presence = checkRequired();
    if (presence.complete()) {
        return true;
    }

    report(missingAssetsMessage(presence));

    const std::optional<std::filesystem::path> rom = promptForRom();
    if (!rom) {
        report("No ROM was chosen, so there is nothing to extract from. Kirpich cannot start.");
        return false;
    }

    const ExtractionResult extraction = extractFromRom(*rom);
    report(extraction.message);
    if (!extraction.succeeded) {
        return false;
    }

    // Re-check rather than trusting the extractor's word: the load path that follows only
    // works if the files are actually on disk.
    presence = checkRequired();
    if (!presence.complete()) {
        report(missingAssetsMessage(presence));
        return false;
    }
    return true;
}

}  // namespace kirpich::assets
