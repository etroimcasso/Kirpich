#include "render/picture.h"

#include <vector>

namespace kirpich::render {

namespace {

void moveRegions(std::vector<retropp::Region>& regions, int offsetX) {
    for (retropp::Region& region : regions) {
        for (retropp::Point& point : region.shape.points) {
            point.x += static_cast<float>(offsetX);
        }
    }
}

}  // namespace

void placeInPicture(retropp::FrameDrawState& frame, retropp::ViewportResolution picture,
                    int offsetX) {
    for (retropp::DrawLayer& layer : frame.layers) {
        layer.size = picture.size();
        if (offsetX == 0) {
            continue;
        }
        layer.scroll.x -= offsetX;
        layer.key.value += ":centered";
        moveRegions(layer.regions, offsetX);
    }
    if (offsetX != 0) {
        moveRegions(frame.regions, offsetX);
    }
}

}  // namespace kirpich::render
