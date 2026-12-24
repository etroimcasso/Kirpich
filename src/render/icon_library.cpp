#include "render/icon_library.h"

#include <cstddef>
#include <optional>

#include "data/misc.h"  // kMarioFaceObjects, kLuigiFaceObjects
#include "render/face_pixels.h"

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
    library.sheets.resize(library.icons.size());
    for (std::size_t i = 0; i < library.icons.size(); ++i) {
        uploadIcon(renderer, library.sheets[i], library.icons[i]);
    }
    // Every icon here is one of the game's faces.
    library.wearsShoulders.assign(library.icons.size(), false);
    return library;
}

void syncCustomIconSheets(retropp::Renderer& renderer, std::vector<IconSheet>& sheets,
                          const kirpich::CustomIcons& icons) {
    if (icons.icons.size() < sheets.size()) {
        for (const IconSheet& sheet : sheets) {
            if (sheet.uploaded) renderer.releaseAtlas(sheet.id);
        }
        sheets.clear();
    }
    for (std::size_t i = sheets.size(); i < icons.icons.size(); ++i) {
        IconSheet sheet;
        uploadIcon(renderer, sheet, icons.icons[i]);
        sheets.push_back(sheet);
    }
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
