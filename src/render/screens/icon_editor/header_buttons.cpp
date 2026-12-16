#include "render/screens/icon_editor/header_buttons.h"

#include "render/glyph_extras.h"                     // the buttons' cells
#include "render/screens/icon_editor/icon_editor.h"  // iconMenuRowCanAct
#include "render/screens/icon_editor/layout.h"

namespace kirpich::render {

using namespace icon_editor;

namespace {

retropp::Sprite Button(const char* key, int x, std::uint16_t cell, bool ink, bool mirrored,
                       const TileAtlas& atlas, std::uint8_t ramp) {
    const RampPalettes& set = palettesFor(atlas, ramp);
    return retropp::Sprite{
        .key     = retropp::ObjectKey{key},
        .x       = x,
        .y       = kHeadingY,
        .atlas   = atlas.glyphExtras,
        .tile    = cell,
        .palette = ink ? set.fontSprite : set.fontSpriteDim,
        .flipX   = mirrored,
    };
}

}  // namespace

Sprites BackButton(const kirpich::IconEditorState& ui, const TileAtlas& atlas, std::uint8_t ramp) {
    return ui.mouseHere ? Sprites{Button("icon-button-back", kMenuButtonX, kBackArrowCell, /*ink=*/true,
                                         /*mirrored=*/false, atlas, ramp)}
                        : Sprites{};
}

Sprites HeaderButtons(const kirpich::IconEditorState& ui, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    if (ui.mouseHere) {
        out.push_back(Button("icon-button-menu", kMenuButtonX, kMenuButtonCell, /*ink=*/true,
                             /*mirrored=*/false, atlas, ramp));
    }
    out.push_back(Button("icon-button-undo", kUndoArrowX, kUndoArrowCell,
                         systems::iconMenuRowCanAct(kirpich::IconMenuRow::UNDO, ui), /*mirrored=*/false,
                         atlas, ramp));
    out.push_back(Button("icon-button-redo", kRedoArrowX, kUndoArrowCell,
                         systems::iconMenuRowCanAct(kirpich::IconMenuRow::REDO, ui), /*mirrored=*/true,
                         atlas, ramp));
    return out;
}

}  // namespace kirpich::render
