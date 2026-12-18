#include "render/shoulders_pixels.h"

#include "data/misc.h"  // kMarioFaceObjects, kLuigiFaceObjects
#include "render/face_pixels.h"

namespace kirpich::render {

std::optional<ShouldersPixels> shouldersFromSheet(const retropp::LoadedImage& sheet, Shoulders who,
                                                  ShouldersPose pose) {
    const std::optional<kirpich::ProfileIcon> face =
        faceFromSheet(sheet, who == Shoulders::MARIO ? kMarioFaceObjects : kLuigiFaceObjects);
    if (!face) {
        return std::nullopt;
    }
    return shouldersFromFace(*face, who, pose);
}

}  // namespace kirpich::render
