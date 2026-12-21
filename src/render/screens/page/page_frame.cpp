#include "render/screens/page/page_frame.h"

#include "render/components/back_button.h"
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/screens/page/layout.h"

namespace kirpich::render {

using namespace page_screen;

Sprites PageFrame(std::string_view keyStem, std::string_view title, std::size_t page, std::size_t count,
                  bool mouseHere, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites    out = PageArrows(keyStem, page > 0, page + 1 < count, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };
    add(Glyphs(title, titleX(title.size()), kTitleY, kPitch, atlas, ramp));
    add(BackButton(mouseHere, atlas, ramp));
    return out;
}

}  // namespace kirpich::render
