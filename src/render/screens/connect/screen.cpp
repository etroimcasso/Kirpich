#include "render/screens/connect/screen.h"

#include <string>
#include <string_view>
#include <utility>

#include "render/components/arrow.h"
#include "render/components/background_layer.h"
#include "render/components/backdrop.h"
#include "render/components/glyphs.h"
#include "render/components/sprite_layer.h"
#include "render/screens/connect/layout.h"
#include "render/screens/connect/menu_rows.h"
#include "render/screens/connect/status_line.h"
#include "render/screens/connect/text_field_lines.h"
#include "systems/text_field.h"

namespace kirpich::render {

using namespace connect;

namespace {

using kirpich::ConnectDirectRow;
using kirpich::ConnectSearchRow;
using kirpich::ConnectState;
using kirpich::GameState;
using kirpich::HostSetupRow;

// Draws the parts of one picture into one run of sprites.
class Picture {
public:
    Picture(const TileAtlas& atlas, std::uint8_t ramp) : atlas_(atlas), ramp_(ramp) {}

    void add(const Sprites& part) { out_.insert(out_.end(), part.begin(), part.end()); }

    void words(std::string_view text, int x, int y) {
        add(Glyphs(text, x, y, kGlyph, atlas_, ramp_));
    }
    void dimWords(std::string_view text, int x, int y) {
        add(DimGlyphs(text, x, y, kGlyph, atlas_, ramp_));
    }
    void heading(std::string_view text) { words(text, centeredX(text), kScreenHeadingY); }
    void cursor(bool blinkOn, int y) {
        if (blinkOn) words(kCursor, kCursorX, y);
    }
    void status(kirpich::ConnectStatus status, int y) { add(StatusLine(status, y, atlas_, ramp_)); }
    void field(std::string_view stem, const kirpich::systems::TextField& field, int y, bool focused,
               bool locked, bool blinkOn) {
        add(TextFieldLines(stem, field, kFieldX, y, kFieldPlacesPerLine, focused, locked, blinkOn,
                           atlas_, ramp_));
    }
    void arrow(std::string key, int x, int y, ArrowDirection direction) {
        add(Arrow(std::move(key), x, y, direction, kArrowZ, atlas_, ramp_));
    }

    [[nodiscard]] Sprites take() { return std::move(out_); }

private:
    const TileAtlas& atlas_;
    std::uint8_t     ramp_;
    Sprites          out_;
};

std::string_view onOff(bool on) { return on ? kOnValue : kOffValue; }

// A found host's rules on one line: the ghost rule's label and its value.
std::string rulesLine(const kirpich::GameRules& rules) {
    return std::string{kGhostLabel} + " " + std::string{onOff(rules.ghost)};
}

std::string portLine(std::uint16_t port) { return std::string{kPortLabel} + " " + std::to_string(port); }

// The password rows and `connect`, where the direct and search screens both draw them.
void passwordRows(Picture& p, const ConnectState& ui, bool passwordFocused, bool blinkOn) {
    p.words(kPasswordLabel, kLabelX, kPasswordLabelY);
    p.field("password", ui.password, kPasswordFieldY, passwordFocused, false, blinkOn);
    p.words(kConnectLabel, kLabelX, kConnectRowY);
}

void directPicture(Picture& p, const ConnectState& ui, bool blinkOn) {
    p.heading(kDirectHeading);
    p.words(kAddressLabel, kLabelX, kAddressLabelY);
    p.field("address", ui.address, kAddressFieldY, ui.directRow == ConnectDirectRow::ADDRESS, false,
            blinkOn);
    passwordRows(p, ui, ui.directRow == ConnectDirectRow::PASSWORD, blinkOn);
    const int cursorY = ui.directRow == ConnectDirectRow::ADDRESS    ? kAddressLabelY
                        : ui.directRow == ConnectDirectRow::PASSWORD ? kPasswordLabelY
                                                                     : kConnectRowY;
    p.cursor(blinkOn, cursorY);
    p.status(ui.status, kStatusBottomY);
}

void searchPicture(Picture& p, const ConnectState& ui, bool blinkOn) {
    p.heading(kSearchHeading);
    p.status(ui.status, kStatusTopY);
    if (!ui.found) {
        return;
    }
    p.words(kirpich::foundHostName(*ui.found), kLabelX, kFoundHostY);
    p.words(portLine(ui.found->port), kLabelX, kFoundPortY);
    p.words(rulesLine(ui.found->rules), kLabelX, kFoundRulesY);
    if (!ui.found->keyed) {
        return;
    }
    passwordRows(p, ui, ui.searchRow == ConnectSearchRow::PASSWORD, blinkOn);
    p.cursor(blinkOn, ui.searchRow == ConnectSearchRow::PASSWORD ? kPasswordLabelY : kConnectRowY);
}

void hostSetupPicture(Picture& p, const ConnectState& ui, bool blinkOn) {
    p.heading(kHostGameHeading);

    p.words(kModeLabel, kLabelX, kModeRowY);
    p.words(ui.hostKeyed ? kPasswordValue : kOpenValue, kModeValueX, kModeRowY);
    if (ui.hostKeyed) {
        p.arrow("connect-mode-left", kModeLeftArrowX, kModeRowY, ArrowDirection::LEFT);
    } else {
        p.arrow("connect-mode-right", kModeRightArrowX, kModeRowY, ArrowDirection::RIGHT);
    }

    const bool locked = !ui.hostKeyed;
    if (locked) {
        p.dimWords(kPasswordLabel, kLabelX, kHostPasswordLabelY);
    } else {
        p.words(kPasswordLabel, kLabelX, kHostPasswordLabelY);
    }
    p.field("password", ui.password, kHostPasswordFieldY,
            !locked && ui.hostRow == HostSetupRow::PASSWORD, locked, blinkOn);

    p.words(kOptionsWord, kLabelX, kOptionsRowY);
    p.words(kStartHosting, kLabelX, kStartHostingY);
    const int cursorY = ui.hostRow == HostSetupRow::MODE       ? kModeRowY
                        : ui.hostRow == HostSetupRow::PASSWORD ? kHostPasswordLabelY
                        : ui.hostRow == HostSetupRow::OPTIONS  ? kOptionsRowY
                                                               : kStartHostingY;
    p.cursor(blinkOn, cursorY);
    p.status(ui.status, kStatusBottomY);
}

void hostWaitingPicture(Picture& p, const ConnectState& ui, std::string_view ownAddress) {
    p.heading(kHostGameHeading);
    p.status(ui.status, kStatusTopY);
    p.words(kAddressLabel, kLabelX, kOwnAddressLabelY);
    p.words(ownAddress, kLabelX, kOwnAddressY);
    p.words(portLine(ui.hostPort), kLabelX, kOwnPortY);
    if (ui.hostKeyed) {
        p.words(kPasswordLabel, kLabelX, kOwnPasswordLabelY);
        p.words(kirpich::systems::textFieldValue(ui.password), kLabelX, kOwnPasswordY);
    }
}

void gameOptionsPicture(Picture& p, const ConnectState& ui, bool blinkOn) {
    p.heading(kGameOptionsHeading);
    p.words(kGhostLabel, kLabelX, kGhostRowY);
    p.words(onOff(ui.rules.ghost), kModeValueX, kGhostRowY);
    if (ui.rules.ghost) {
        p.arrow("connect-ghost-left", kModeLeftArrowX, kGhostRowY, ArrowDirection::LEFT);
    } else {
        p.arrow("connect-ghost-right", kModeRightArrowX, kGhostRowY, ArrowDirection::RIGHT);
    }
    p.cursor(blinkOn, kGhostRowY);
}

}  // namespace

bool connectScreenShown(GameState state) noexcept {
    switch (state) {
        case GameState::CONNECT_MENU:
        case GameState::CONNECT_DIRECT:
        case GameState::CONNECT_SEARCH:
        case GameState::HOST_SETUP:
        case GameState::HOST_WAITING:
        case GameState::GAME_OPTIONS:
            return true;
        default:
            return false;
    }
}

Layers ConnectScreen(const ConnectState& ui, GameState state, std::string_view ownAddress,
                     bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    Picture p(atlas, ramp);
    switch (state) {
        case GameState::CONNECT_MENU:
            p.add(MenuRows(ui.menuRow, blinkOn, atlas, ramp));
            break;
        case GameState::CONNECT_DIRECT:
            directPicture(p, ui, blinkOn);
            break;
        case GameState::CONNECT_SEARCH:
            searchPicture(p, ui, blinkOn);
            break;
        case GameState::HOST_SETUP:
            hostSetupPicture(p, ui, blinkOn);
            break;
        case GameState::HOST_WAITING:
            hostWaitingPicture(p, ui, ownAddress);
            break;
        case GameState::GAME_OPTIONS:
            gameOptionsPicture(p, ui, blinkOn);
            break;
        default:
            break;
    }
    return {
        BackgroundLayer("connect-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("connect", kConnectContentZ, {p.take()}),
    };
}

}  // namespace kirpich::render
