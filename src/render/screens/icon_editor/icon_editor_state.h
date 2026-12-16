#pragma once

// What the icon editor is currently showing: the canvas being drawn, where the cursor is and the shade it
// carries, which tool is picked, whether the canvas or the sidebar has the focus, the palette the canvas is
// shown under, whether its pixel grid is drawn, and whether the Start menu or one of its questions is up.
//
// This is the screen's own state, not the player's. The icon they keep is in state/player_profile.h and
// changes only when the menu's `save` writes it; what is on the canvas until then is here, and a reset loses
// it. It is a GameContext member of its own, because the screen owns its whole state space in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below
// (GameContext::reset), and opening the editor does the same before it fills the canvas.

#include <cstddef>
#include <cstdint>
#include <optional>

#include "state/player_profile.h"  // ProfileIcon, blankProfileIcon
#include "systems/palette_walk.h"  // PaletteChoice

namespace kirpich {

// What a press on the canvas does at the cursor.
enum class IconTool : std::uint8_t {
    PENCIL,  // the pixel takes the cursor's shade
    ERASE,   // the pixel takes the lightest shade
    FILL,    // the pixel and every pixel joined to it by its own shade take the cursor's
};

// Which side the buttons act on.
enum class IconEditorFocus : std::uint8_t { CANVAS, SIDEBAR };

// The sidebar's items, top to bottom: the three tools in IconTool's order, then the palette the canvas is
// shown under and the pixel grid over it.
enum class SidebarItem : std::uint8_t { PENCIL, ERASE, FILL, PALETTE, GRID };

inline constexpr std::size_t kSidebarItemCount = static_cast<std::size_t>(SidebarItem::GRID) + 1;

// The tool an item picks, or nothing for the palette and the grid.
[[nodiscard]] constexpr std::optional<IconTool> toolOf(SidebarItem item) noexcept {
    if (item >= SidebarItem::PALETTE) {
        return std::nullopt;
    }
    return static_cast<IconTool>(item);
}

// The Start menu's rows, top to bottom. EXIT is last: the last row of a menu is its way out.
enum class IconMenuRow : std::uint8_t { SAVE, REVERT, EXIT };

inline constexpr std::size_t kIconMenuRowCount = static_cast<std::size_t>(IconMenuRow::EXIT) + 1;

// Which question the menu is asking, if any. Each guards what is on the canvas and not saved.
enum class IconEditorQuestion : std::uint8_t { NONE, REVERT, EXIT };

// One pixel of the canvas, 0-15 each way from the top left.
struct CanvasCell {
    std::uint8_t x = 0;
    std::uint8_t y = 0;

    friend constexpr bool operator==(const CanvasCell&, const CanvasCell&) = default;
};

struct IconEditorState {
    // What is being drawn, and what it was when it was last saved - or, until then, when the editor opened.
    // The two differing is what "not saved" means, and `saved` is what `revert` puts back.
    ProfileIcon canvas = blankProfileIcon();
    ProfileIcon saved  = blankProfileIcon();

    // The cursor the pad and the mouse both move, the shade it carries - 0 the darkest - and the tool a press
    // applies there. The shade is the cursor's: moving it and changing tools leave it alone.
    CanvasCell   cursor{};
    std::uint8_t shade = 0;
    IconTool     tool  = IconTool::PENCIL;

    // A stroke is down: a press landed on the canvas and has been held since, so every pixel the cursor
    // reaches takes the tool.
    bool stroking = false;

    // Which side the buttons act on, and the sidebar item its cursor is on, which is kept while the canvas
    // has the focus.
    IconEditorFocus focus = IconEditorFocus::CANVAS;
    SidebarItem     item  = SidebarItem::PENCIL;

    // The stop on the palette walk the canvas is shown under, or nothing for the player's custom palette
    // while it is saved in no slot (paletteChoiceOf). Not a setting: nothing outside the canvas is drawn in
    // it.
    std::optional<systems::PaletteChoice> preview{};

    // The pixel grid is drawn over the canvas.
    bool grid = false;

    // The canvas pixel the mouse was over on the last tick, if any. The cursor follows the mouse only when
    // this changes, so a mouse lying still does not hold the cursor against the pad.
    std::optional<CanvasCell> pointerCell{};

    // The Start menu is up in the canvas's place, the row its cursor is on, the question it is asking and
    // the answer that question's cursor is on. A question opens on "no".
    bool               menuOpen  = false;
    IconMenuRow        menuRow   = IconMenuRow::SAVE;
    IconEditorQuestion question  = IconEditorQuestion::NONE;
    bool               answerYes = false;

    void reset() { *this = IconEditorState{}; }

    friend bool operator==(const IconEditorState&, const IconEditorState&) = default;
};

}  // namespace kirpich
