#include "render/screens/icon_editor/screen.h"

#include <string_view>
#include <utility>

#include "render/components/arrow.h"
#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/sprite_layer.h"
#include "render/components/warning_notice.h"
#include "render/components/yes_no_question.h"
#include "render/screens/icon_editor/canvas.h"
#include "render/screens/icon_editor/header_buttons.h"
#include "render/screens/icon_editor/help_page.h"
#include "render/screens/icon_editor/icon_editor.h"  // iconUnsaved, iconMenuRowCanAct
#include "render/screens/icon_editor/layout.h"
#include "render/screens/icon_editor/sidebar.h"

namespace kirpich::render {

using namespace icon_editor;

namespace {

using kirpich::IconEditorQuestion;
using kirpich::IconEditorState;
using kirpich::IconMenuRow;

Sprites Heading(int y, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(kHeading, kHeadingX, y, kGlyph, atlas, ramp);
}

Sprites Asterisk(const IconEditorState& ui, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    return systems::iconUnsaved(ui) ? Glyphs("*", kAsteriskX, y, kGlyph, atlas, ramp) : Sprites{};
}

Sprites MenuRow(std::string_view word, IconMenuRow row, const IconEditorState& ui,
                const kirpich::CustomIcons* custom, const TileAtlas& atlas, std::uint8_t ramp) {
    return systems::iconMenuRowCanAct(row, ui, custom)
               ? Glyphs(word, kMenuRowX, menuRowY(row), kGlyph, atlas, ramp)
               : DimGlyphs(word, kMenuRowX, menuRowY(row), kGlyph, atlas, ramp);
}

// The colored parts of the sidebar's icons, and the one cursor: the canvas's rings or the sidebar's brackets, each
// drawn only while its side has the focus.
Regions Colored(const IconEditorState& ui, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    Regions       out    = PaletteDots(atlas);
    const Regions paint  = ToolPaint(ui, atlas);
    const Regions cursor = ui.focus == kirpich::IconEditorFocus::CANVAS
                               ? CanvasCursor(ui, blinkOn, atlas)
                               : SidebarMarker(ui, blinkOn, atlas, ramp);
    out.insert(out.end(), paint.begin(), paint.end());
    out.insert(out.end(), cursor.begin(), cursor.end());
    return out;
}

retropp::DrawLayer Content(const IconEditorState& ui, bool blinkOn, const TileAtlas& atlas,
                           std::uint8_t ramp) {
    return SpriteLayer("icon-editor", kContentZ,
                       {
                           Heading(kHeadingY, atlas, ramp),
                           Asterisk(ui, kHeadingY, atlas, ramp),
                           HeaderButtons(ui, atlas, ramp),
                           Sidebar(ui, atlas, ramp),
                       },
                       LayerOptions{.regions = Colored(ui, blinkOn, atlas, ramp)});
}

// The menu's first page: `edit`, `file` and `help`, and the arrow to the second.
retropp::DrawLayer FirstPage(const IconEditorState& ui, const kirpich::CustomIcons* custom, bool blinkOn,
                             const TileAtlas& atlas, std::uint8_t ramp) {
    return SpriteLayer(
        "icon-editor-menu", kContentZ,
        {
            Heading(kMenuHeadingY, atlas, ramp),
            Asterisk(ui, kMenuHeadingY, atlas, ramp),
            BackButton(ui.mouseHere, atlas, ramp),
            Arrow("icon-menu-right", kMenuRightArrowX, kMenuHeadingY, ArrowDirection::RIGHT, kContentZ, atlas, ramp),
            Glyphs(kEditWord, kMenuGroupX, kEditGroupY, kGlyph, atlas, ramp),
            MenuRow(kUndoWord, IconMenuRow::UNDO, ui, custom, atlas, ramp),
            MenuRow(kRedoWord, IconMenuRow::REDO, ui, custom, atlas, ramp),
            MenuRow(kClearWord, IconMenuRow::CLEAR, ui, custom, atlas, ramp),
            Glyphs(kFileWord, kMenuGroupX, kFileGroupY, kGlyph, atlas, ramp),
            MenuRow(kSaveWord, IconMenuRow::SAVE, ui, custom, atlas, ramp),
            MenuRow(kRevertWord, IconMenuRow::REVERT, ui, custom, atlas, ramp),
            MenuRow(kExitWord, IconMenuRow::EXIT, ui, custom, atlas, ramp),
            Glyphs(kHelpWord, kMenuGroupX, kHelpGroupY, kGlyph, atlas, ramp),
            MenuRow(kControlsWord, IconMenuRow::CONTROLS, ui, custom, atlas, ramp),
            blinkOn ? Glyphs(kMenuCursor, kMenuCursorX, menuRowY(ui.menuRow), kGlyph, atlas, ramp)
                    : Sprites{},
        });
}

// The menu's second page: `library`, and the arrow back to the first.
retropp::DrawLayer SecondPage(const IconEditorState& ui, const kirpich::CustomIcons* custom, bool blinkOn,
                              const TileAtlas& atlas, std::uint8_t ramp) {
    return SpriteLayer(
        "icon-editor-menu", kContentZ,
        {
            Heading(kMenuHeadingY, atlas, ramp),
            Asterisk(ui, kMenuHeadingY, atlas, ramp),
            BackButton(ui.mouseHere, atlas, ramp),
            Arrow("icon-menu-left", kMenuLeftArrowX, kMenuHeadingY, ArrowDirection::LEFT, kContentZ, atlas, ramp),
            Glyphs(kLibraryWord, kMenuGroupX, kLibraryGroupY, kGlyph, atlas, ramp),
            MenuRow(kSaveToLibraryWord, IconMenuRow::SAVE_TO_LIBRARY, ui, custom, atlas, ramp),
            MenuRow(kImportWord, IconMenuRow::IMPORT, ui, custom, atlas, ramp),
            MenuRow(kExportWord, IconMenuRow::EXPORT, ui, custom, atlas, ramp),
            blinkOn ? Glyphs(kMenuCursor, kMenuCursorX, menuRowY(ui.libraryRow), kGlyph, atlas, ramp)
                    : Sprites{},
        });
}

}  // namespace

bool iconEditorShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::ICON_EDITOR;
}

Layers IconEditorScreen(const IconEditorState& ui, bool blinkOn, const TileAtlas& atlas,
                        std::uint8_t ramp, const kirpich::CustomIcons* custom,
                        retropp::ControllerType padFamily) {
    retropp::DrawLayer backdrop = BackgroundLayer("icon-editor-backdrop", 0, Backdrop(atlas, ramp));
    if (ui.help != kirpich::IconHelp::NONE) {
        return {
            std::move(backdrop),
            SpriteLayer("icon-editor-help", kContentZ, {HelpPage(ui.help, padFamily, blinkOn, atlas, ramp)}),
        };
    }
    if (ui.question != IconEditorQuestion::NONE) {
        return {
            std::move(backdrop),
            ui.question == IconEditorQuestion::CLEAR
                ? YesNoQuestion("icon-editor-question", kClearWord, kClearFirstLine, kClearSecondLine,
                                ui.answerYes, blinkOn, atlas, ramp)
                : YesNoQuestion("icon-editor-question",
                                ui.question == IconEditorQuestion::REVERT   ? kRevertWord
                                : ui.question == IconEditorQuestion::IMPORT ? kImportWord
                                                                            : kExitWord,
                                kQuestionFirstLine, kQuestionSecondLine, ui.answerYes, blinkOn, atlas, ramp),
        };
    }
    if (ui.file == kirpich::IconFileState::IMPORT_WHERE) {
        return {
            std::move(backdrop),
            StackedChoiceQuestion("icon-editor-question", kImportWord, kImportWhereLine, "", kImportToEditorWord,
                                  kImportToLibraryWord, ui.importToLibrary, blinkOn, atlas, ramp),
        };
    }
    if (ui.file == kirpich::IconFileState::IMPORT_FAILED) {
        return {
            std::move(backdrop),
            SpriteLayer("icon-editor-notice", kContentZ, {WarningNotice(kImportFailedLines, atlas, ramp)}),
        };
    }
    // While a file row's dialog is up the platform's window is over the game's, and the menu stays drawn under it.
    if (ui.menuOpen) {
        return {std::move(backdrop), ui.menuPage == kirpich::IconMenuPage::FIRST
                                         ? FirstPage(ui, custom, blinkOn, atlas, ramp)
                                         : SecondPage(ui, custom, blinkOn, atlas, ramp)};
    }
    Layers drawing{std::move(backdrop), Canvas(ui.canvas, atlas), Content(ui, blinkOn, atlas, ramp)};
    if (ui.grid) {
        drawing.push_back(PixelGrid(ui.canvas, atlas));
    }
    return drawing;
}

}  // namespace kirpich::render
