#include "render/icon_library.h"

#include <optional>

#include <spdlog/spdlog.h>

#include "data/misc.h"  // kMarioFaceObjects, kLuigiFaceObjects
#include "render/face_pixels.h"
#include "render/screens/icon_library/layout.h"  // kLibraryCapacity

namespace kirpich::render {

std::vector<kirpich::ProfileIcon> libraryIcons(const retropp::LoadedImage& sheet) {
    std::vector<kirpich::ProfileIcon> icons;
    for (const auto* objects : {&kMarioFaceObjects, &kLuigiFaceObjects}) {
        const std::optional<kirpich::ProfileIcon> face = faceFromSheet(sheet, *objects);
        if (!face) {
            return {};
        }
        icons.push_back(*face);
    }
    return icons;
}

IconLibrary loadIconLibrary(retropp::Renderer& renderer) {
    IconLibrary                               library;
    const std::optional<retropp::LoadedImage> sheet = gameplaySheet();
    if (!sheet) {
        return library;
    }
    library.icons = libraryIcons(*sheet);
    if (library.icons.size() > icon_library::kLibraryCapacity) {
        spdlog::warn("The icon library holds {} icons and was given {}; the rest are left out",
                     icon_library::kLibraryCapacity, library.icons.size());
        library.icons.resize(icon_library::kLibraryCapacity);
    }
    library.sheets.resize(library.icons.size());
    for (std::size_t i = 0; i < library.icons.size(); ++i) {
        uploadIcon(renderer, library.sheets[i], library.icons[i]);
    }
    // Every icon here is one of the game's faces.
    library.wearsShoulders.assign(library.icons.size(), false);
    return library;
}

bool iconWearsShoulders(const IconLibrary& library, const kirpich::ProfileIcon& icon) {
    for (std::size_t i = 0; i < library.icons.size() && i < library.wearsShoulders.size(); ++i) {
        if (library.icons[i] == icon && !library.wearsShoulders[i]) {
            return false;
        }
    }
    return true;
}

}  // namespace kirpich::render
