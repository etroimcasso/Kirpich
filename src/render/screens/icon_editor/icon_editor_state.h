#pragma once

// What the icon editor is currently showing: the canvas being drawn, where the cursor is and the shade it
// carries, which tool is picked, whether the canvas or the sidebar has the focus, the palette the canvas is
// shown under, whether its pixel grid is drawn, the steps that can be undone and redone, and whether the Start
// menu, one of its questions, a file row's dialog or notice, or the controls page is up, with the page and the
// row the menu is on.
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
#include <vector>

#include <retropp/geometry.h>  // Vec2i

#include "state/player_profile.h"  // ProfileIcon, blankProfileIcon
#include "systems/palette_walk.h"  // PaletteChoice

namespace kirpich {

// What a press on the canvas does at the cursor.
enum class IconTool : std::uint8_t {
    PENCIL,   // the pixel takes the cursor's shade
    DROPPER,  // the cursor takes the pixel's shade, and the canvas is left alone
    FILL,     // the pixel and every pixel joined to it by its own shade take the cursor's
};

// Which side the buttons act on.
enum class IconEditorFocus : std::uint8_t { CANVAS, SIDEBAR };

// The sidebar's items, top to bottom: the three tools in IconTool's order, then the palette the canvas is
// shown under and the pixel grid over it.
enum class SidebarItem : std::uint8_t { PENCIL, DROPPER, FILL, PALETTE, GRID };

inline constexpr std::size_t kSidebarItemCount = static_cast<std::size_t>(SidebarItem::GRID) + 1;

// The tool an item picks, or nothing for the palette and the grid.
[[nodiscard]] constexpr std::optional<IconTool> toolOf(SidebarItem item) noexcept {
    if (item >= SidebarItem::PALETTE) {
        return std::nullopt;
    }
    return static_cast<IconTool>(item);
}

// The Start menu's rows, page by page and top to bottom. The first page: UNDO, REDO and CLEAR under the heading
// `edit`, SAVE, REVERT and EXIT under `file`, and CONTROLS under `help`. The second: SAVE_TO_LIBRARY, IMPORT and
// EXPORT under `library`.
enum class IconMenuRow : std::uint8_t {
    UNDO,
    REDO,
    CLEAR,
    SAVE,
    REVERT,
    EXIT,
    CONTROLS,
    SAVE_TO_LIBRARY,
    IMPORT,
    EXPORT,
};

inline constexpr std::size_t kIconMenuRowCount = static_cast<std::size_t>(IconMenuRow::EXPORT) + 1;

// The Start menu's two pages: the first holds `edit`, `file` and `help`; the second `library`. Right turns from
// the first to the second and Left back.
enum class IconMenuPage : std::uint8_t { FIRST, SECOND };

// The page a row is on.
[[nodiscard]] constexpr IconMenuPage pageOf(IconMenuRow row) noexcept {
    return row >= IconMenuRow::SAVE_TO_LIBRARY ? IconMenuPage::SECOND : IconMenuPage::FIRST;
}

// What the menu's two file rows have going: a dialog up for a file to read or a file to write, during which the
// editor takes no press; the question where an icon read in goes; or the notice that a chosen file could not be
// read.
enum class IconFileState : std::uint8_t { NONE, IMPORTING, EXPORTING, IMPORT_WHERE, IMPORT_FAILED };

// Whether the controls page is up, and how it got there, which is what closes it and where that leads.
enum class IconHelp : std::uint8_t {
    NONE,
    FIRST_TIME,  // the editor opened on it: A alone closes it, onto the canvas
    FROM_MENU,   // the menu's CONTROLS: A, B, Start and Escape close it, back to the menu
};

// How many steps back the drawing can be taken: eight bits' worth.
inline constexpr std::size_t kIconHistoryDepth = 256;

// What the heading's line offers the mouse: the menu at the left, and a step either way over the sidebar.
enum class HeaderButton : std::uint8_t { MENU, UNDO, REDO };

// Which question the menu is asking, if any. REVERT and EXIT guard what is on the canvas and not saved, and so does
// IMPORT, before an import takes the canvas's place or leaves the editor; CLEAR guards what is on the canvas.
enum class IconEditorQuestion : std::uint8_t { NONE, CLEAR, REVERT, EXIT, IMPORT };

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

    // The canvas as it was before each step that changed it, oldest first and kIconHistoryDepth at most, and as it
    // was before each step taken back since. A step is a whole stroke, from the press to the letting go, a clear,
    // a revert or an import; one that changes nothing is not a step. A new one empties `undone`.
    std::vector<ProfileIcon> history{};
    std::vector<ProfileIcon> undone{};

    // The cursor the pad and the mouse both move, the shade it carries - 0 the darkest, or kTransparentPixel -
    // and the tool a press applies there. The shade is the cursor's: moving it and changing tools leave it
    // alone, and the eyedropper picks it up off the canvas.
    CanvasCell   cursor{};
    std::uint8_t shade = 0;
    IconTool     tool  = IconTool::PENCIL;

    // The tool that was in use when the eyedropper was picked up, which takes over again once it has been used.
    IconTool toolAfterDropper = IconTool::PENCIL;

    // A stroke is down: a press landed on the canvas and has been held since, so every pixel the cursor
    // reaches takes the tool. `strokeRecorded` is whether it has changed the canvas yet, and so is in `history`.
    bool stroking       = false;
    bool strokeRecorded = false;

    // Which side the buttons act on, and the sidebar item its cursor is on, which is kept while the canvas
    // has the focus.
    IconEditorFocus focus = IconEditorFocus::CANVAS;
    SidebarItem     item  = SidebarItem::PENCIL;

    // The stop on the palette walk the canvas is shown under, or nothing for the player's custom palette
    // while it is saved in no slot (paletteChoiceOf). Not a setting: nothing outside the canvas is drawn in
    // it.
    std::optional<systems::PaletteChoice> preview{};

    // The DMG look's tint is drawn, so the canvas is shown in the handheld's green and its palette cannot be
    // stepped (paletteLocked, state/settings.h). Read when the editor opens: nothing reached from it changes a
    // setting.
    bool paletteHeld = false;

    // The pixel grid is drawn over the canvas.
    bool grid = false;

    // Where the mouse was on the last tick of drawing, or nothing while it was off the screen: what a drag is
    // joined up from.
    std::optional<retropp::Vec2i> pointer{};

    // The mouse is over the picture, so the buttons only it can use are drawn (mouseHereNow,
    // systems/back_button.h).
    bool mouseHere = false;

    // The Start menu is up in the canvas's place. It opens on the page and the row it was left on: `menuPage` is
    // the page it shows, `menuRow` the row its cursor is on on the first page and `libraryRow` on the second, each
    // kept while the other page or the canvas is shown.
    bool         menuOpen   = false;
    IconMenuPage menuPage   = IconMenuPage::FIRST;
    IconMenuRow  menuRow    = IconMenuRow::UNDO;
    IconMenuRow  libraryRow = IconMenuRow::SAVE_TO_LIBRARY;

    // The question the menu is asking, and the answer that question's cursor is on. A question opens on "no".
    IconEditorQuestion question  = IconEditorQuestion::NONE;
    bool               answerYes = false;

    // The controls page is up in place of everything else.
    IconHelp help = IconHelp::NONE;

    // A file row's dialog is up, the question where an icon read in goes, or the notice that the file chosen could
    // not be read. The menu stays open under all three.
    IconFileState file = IconFileState::NONE;

    // While the question is up: the icon read in, and whether its cursor is on `icon library`, the lower answer,
    // rather than `icon editor`.
    ProfileIcon imported        = blankProfileIcon();
    bool        importToLibrary = false;

    void reset() { *this = IconEditorState{}; }

    friend bool operator==(const IconEditorState&, const IconEditorState&) = default;
};

}  // namespace kirpich
