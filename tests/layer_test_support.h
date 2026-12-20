#pragma once

// Reading a screen's layers back, for the tests of the screens drawn as layers: what is drawn where, with which art,
// and what the mouse is doing.
//
// The atlas is marked - each sheet and palette a recognizable handle - so a sprite drawn from the wrong sheet or
// through the wrong palette is loud. A screen's content is its second layer, the first being its backdrop.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>
#include <vector>

#include <retropp/draw_state.h>

#include <kirpich/char_tile.h>

#include "render/components/arrow.h"   // kSelectorTile
#include "render/components/glyphs.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/display_state.h"  // TileSheet
#include "systems/input.h"        // PointerState

namespace layer_test {

using kirpich::render::Layers;
using kirpich::render::Sprites;
using kirpich::render::TileAtlas;

// An atlas whose handles are recognizable.
inline TileAtlas markedAtlas() {
    TileAtlas atlas;
    atlas.font           = static_cast<retropp::AtlasId>(11);
    atlas.copyrightTitle = static_cast<retropp::AtlasId>(22);
    atlas.gameplay       = static_cast<retropp::AtlasId>(33);
    atlas.glyphExtras    = static_cast<retropp::AtlasId>(55);
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        atlas.palettes[ramp].sprite0       = static_cast<retropp::PaletteId>(70 + ramp);
        atlas.palettes[ramp].fontSprite    = static_cast<retropp::PaletteId>(100 + ramp);
        atlas.palettes[ramp].fontSpriteDim = static_cast<retropp::PaletteId>(300 + ramp);
    }
    return atlas;
}

// The sprites of a screen's content layer, its second.
inline Sprites contentOf(const Layers& layers) {
    const auto sprites = std::get<retropp::SpriteContent>(layers.at(1).content).sprites;
    return Sprites(sprites.begin(), sprites.end());
}

// Whether every one of `wanted` is among `sprites`: the same place, the same art, the same palette, the same turn.
inline bool has(const Sprites& sprites, const Sprites& wanted) {
    for (const retropp::Sprite& w : wanted) {
        bool found = false;
        for (const retropp::Sprite& s : sprites) {
            found = found || (s.x == w.x && s.y == w.y && s.tile == w.tile && s.atlas == w.atlas &&
                              s.palette == w.palette && s.rotation == w.rotation);
        }
        if (!found) return false;
    }
    return !wanted.empty();
}

// Whether `text` is drawn from (x, y) in ink, through the marked atlas and ramp 0.
inline bool shows(const Sprites& sprites, std::string_view text, int x, int y) {
    return has(sprites, kirpich::render::Glyphs(text, x, y, 8, markedAtlas(), 0));
}

// Whether anything is drawn with its corner at (x, y), and how much is drawn on the line at y.
inline bool anyAt(const Sprites& sprites, int x, int y) {
    for (const retropp::Sprite& s : sprites) {
        if (s.x == x && s.y == y) return true;
    }
    return false;
}
inline std::size_t onLine(const Sprites& sprites, int y) {
    std::size_t n = 0;
    for (const retropp::Sprite& s : sprites) {
        n += s.y == y ? 1 : 0;
    }
    return n;
}

// Whether a sprite named `key` is drawn.
inline bool keyed(const Sprites& sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return true;
    }
    return false;
}

// Whether an arrow - the game's own selector, from the copyright-and-title art - is drawn with its corner at (x, y).
inline bool arrowAt(const Sprites& sprites, int x, int y) {
    const auto selector = kirpich::render::resolveSpriteTile(kirpich::kSelectorTile,
                                                             kirpich::TileSheet::COPYRIGHT_TITLE, false,
                                                             markedAtlas(), 0);
    for (const retropp::Sprite& s : sprites) {
        if (s.x == x && s.y == y && s.tile == selector.cell && s.atlas == selector.atlas) return true;
    }
    return false;
}

// The text and hearts among `sprites`, read back into the cell grid the settings screens share: each glyph or heart
// drawn on a cell (its corner on a multiple of eight inside the 160 × 144 screen) as the character byte it draws,
// every other cell a space. Arrows, shapes and the back arrow are not text and are left out. The sprites must have
// been drawn through markedAtlas() and ramp 0.
inline kirpich::BackgroundMap cellsOf(const Sprites& sprites) {
    // Every character a screen's text can draw: the font's letters, digits, period and hyphen, and the heart.
    std::vector<std::uint8_t> drawable;
    for (int c = 0; c < 26; ++c) drawable.push_back(static_cast<std::uint8_t>(static_cast<int>(kirpich::CharTile::LETTER_A) + c));
    for (int c = 0; c < 10; ++c) drawable.push_back(static_cast<std::uint8_t>(static_cast<int>(kirpich::CharTile::DIGIT_0) + c));
    drawable.push_back(static_cast<std::uint8_t>(kirpich::CharTile::PERIOD));
    drawable.push_back(static_cast<std::uint8_t>(kirpich::CharTile::HYPHEN));
    drawable.push_back(static_cast<std::uint8_t>(kirpich::CharTile::HEART));

    kirpich::BackgroundMap cells{};
    for (auto& row : cells) row.fill(static_cast<std::uint8_t>(kirpich::CharTile::SPACE));
    for (const retropp::Sprite& s : sprites) {
        const std::string_view key = s.key.value;
        if (!key.starts_with("glyph-") && !key.starts_with("heart-")) continue;
        if (key.starts_with("glyph-line-") || s.x < 0 || s.y < 0 || s.x % 8 != 0 || s.y % 8 != 0 || s.x >= 160 ||
            s.y >= 144) {
            continue;
        }
        for (const std::uint8_t byte : drawable) {
            const auto art = kirpich::render::resolveSpriteTile(byte, kirpich::TileSheet::GAMEPLAY, false,
                                                                markedAtlas(), 0);
            if (art.atlas == s.atlas && art.cell == s.tile) {
                cells[static_cast<std::size_t>(s.y / 8)][static_cast<std::size_t>(s.x / 8)] = byte;
                break;
            }
        }
    }
    return cells;
}

// The mouse over (x, y) this frame: moved there, or clicked there with the left or the right button.
inline kirpich::systems::PointerState mouseAt(int x, int y, bool clicked = false, bool rightClicked = false) {
    return kirpich::systems::PointerState{.cursor       = {x, y},
                                          .onScreen     = true,
                                          .moved        = !clicked && !rightClicked,
                                          .clicked      = clicked,
                                          .rightClicked = rightClicked};
}

}  // namespace layer_test
