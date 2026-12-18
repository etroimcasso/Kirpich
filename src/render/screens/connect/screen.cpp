#include "render/screens/connect/screen.h"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "render/components/arrow.h"
#include "render/components/back_button.h"
#include "render/components/background_layer.h"
#include "render/components/backdrop.h"
#include "render/components/box_border.h"
#include "render/components/glyphs.h"
#include "render/components/notice_lines.h"
#include "render/components/number_entry.h"
#include "render/components/player_card.h"
#include "render/components/sprite_layer.h"
#include "render/components/text_field.h"
#include "render/screens/connect/layout.h"
#include "render/screens/connect/menu_rows.h"
#include "render/screens/connect/status_line.h"
#include "systems/field_row.h"  // drawnRow
#include "systems/text_field.h"

namespace kirpich::render {

using namespace connect;

namespace {

using kirpich::ConnectDirectRow;
using kirpich::ConnectSearchRow;
using kirpich::ConnectState;
using kirpich::GameState;
using kirpich::GameOptionsRow;
using kirpich::HostSetupRow;
using kirpich::LinkedProfile;
using kirpich::SerialRole;

// Draws the parts of one picture into one run of sprites, and the bars around a card into one run of regions.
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
    void status(const ConnectState& ui, int y) { add(StatusLine(ui.status, ui.tick, y, atlas_, ramp_)); }
    void notice(std::span<const std::string_view> passages, int dots = 0) {
        add(NoticeLines(passages, kNoticeTextY, kNoticeLineStep, kNoticeWidth, dots, atlas_, ramp_));
    }
    // The other player's card in its border, by the role that player takes; nothing until their profile is
    // known.
    void card(const std::optional<LinkedProfile>& other, SerialRole role, const IconSheet& sheet) {
        if (!other) return;
        add(PlayerCard("connect-card", *other, role, sheet, kCardLayout, atlas_, ramp_));
        regions_ = BoxBorder("connect-card", kCardX, kCardY, kCardWidth, kCardHeight, kCardBorder,
                             shadesOf(atlas_, ramp_)[0]);
    }
    void presses() { words(kAcceptDenyWords, centeredX(kAcceptDenyWords), kNoticePressesY); }
    void field(std::string_view key, const kirpich::systems::TextField& field, const TextFieldLayout& layout,
               TextFieldLook look, bool blinkOn) {
        add(TextField(key, field, layout, look, blinkOn, atlas_, ramp_));
    }
    void entry(std::string_view key, const kirpich::systems::NumberEntry& entry, NumberEntryLayout layout,
               bool entered) {
        add(NumberEntry(key, entry, layout, entered ? NumberEntryLook::FOCUSED : NumberEntryLook::PLAIN, atlas_,
                        ramp_));
    }
    void arrow(std::string key, int x, int y, ArrowDirection direction) {
        add(Arrow(std::move(key), x, y, direction, kArrowZ, atlas_, ramp_));
    }

    [[nodiscard]] Sprites take() { return std::move(out_); }
    [[nodiscard]] Regions takeRegions() { return std::move(regions_); }

private:
    const TileAtlas& atlas_;
    std::uint8_t     ramp_;
    Sprites          out_;
    Regions          regions_;
};

std::string_view onOff(bool on) { return on ? kOnValue : kOffValue; }

// A found host's rules on one line: the ghost rule's label and its value.
std::string rulesLine(const kirpich::GameRules& rules) {
    return std::string{kGhostLabel} + " " + std::string{onOff(rules.ghost)};
}

// The wins rule on one line: its label and its number.
std::string winsLine(const kirpich::GameRules& rules) {
    return std::string{kWinsLabel} + " " + std::to_string(rules.wins);
}

std::string portLine(std::uint16_t port) { return std::string{kPortLabel} + " " + std::to_string(port); }

// A game's rules on one line, under kGameRulesLabel: the ghost piece while it is on, then the wins, with the
// separator between.
std::string gameRulesLine(const kirpich::GameRules& rules) {
    std::string line;
    if (rules.ghost) {
        line.append(kGhostLabel).append(kRuleSeparator);
    }
    return line + winsLine(rules);
}

// An address as a notice shows it, cut to the two lines a notice gives it.
std::string_view noticeAddress(const kirpich::AddressPlaces& address) {
    return kirpich::addressText(address).substr(0, kNoticeAddressLimit);
}

// Who is asking to join: by username, or as a player, with the address when it is known.
std::string joinerWords(const std::optional<LinkedProfile>& joiner, std::string_view address) {
    if (joiner && joiner->name) {
        return std::string{kirpich::usernameText(*joiner->name)};
    }
    std::string words{kJoinerPlaceholder};
    if (!address.empty()) {
        words.append(" (").append(address).append(")");
    }
    return words;
}

// The heading of the screen the joiner dialed from.
std::string_view dialerHeading(const ConnectState& ui) {
    return ui.joinedFrom == GameState::CONNECT_SEARCH ? kSearchHeading : kDirectHeading;
}

// How a field the cursor may be on draws.
TextFieldLook fieldLook(bool focused) {
    return focused ? TextFieldLook::FOCUSED : TextFieldLook::PLAIN;
}

// The password rows and `connect`, where the direct and search screens both draw them.
void passwordRows(Picture& p, const ConnectState& ui, bool passwordFocused, bool blinkOn) {
    p.words(kPasswordLabel, kLabelX, kPasswordLabelY);
    p.field("connect-field-password", ui.password, fieldAt(kPasswordFieldY), fieldLook(passwordFocused),
            blinkOn);
    p.words(kConnectLabel, kLabelX, kConnectRowY);
}

void directPicture(Picture& p, const ConnectState& ui, bool blinkOn) {
    p.heading(kDirectHeading);
    p.words(kAddressLabel, kLabelX, kAddressLabelY);
    p.field("connect-field-address", ui.address, fieldAt(kAddressFieldY),
            fieldLook(ui.fieldEntered && ui.directRow == ConnectDirectRow::ADDRESS), blinkOn);
    passwordRows(p, ui, ui.fieldEntered && ui.directRow == ConnectDirectRow::PASSWORD, blinkOn);
    const ConnectDirectRow cursorRow = kirpich::systems::drawnRow(ui.directRow, ui.pointedRow, ui.fieldEntered);
    const int cursorY = cursorRow == ConnectDirectRow::ADDRESS    ? kAddressLabelY
                        : cursorRow == ConnectDirectRow::PASSWORD ? kPasswordLabelY
                                                                  : kConnectRowY;
    p.cursor(blinkOn, cursorY);
    p.status(ui, kStatusBottomY);
}

void searchPicture(Picture& p, const ConnectState& ui, bool blinkOn) {
    p.heading(kSearchHeading);
    p.status(ui, kStatusTopY);
    if (!ui.found) {
        return;
    }
    p.words(kirpich::foundHostName(*ui.found), kLabelX, kFoundHostY);
    p.words(portLine(ui.found->port), kLabelX, kFoundPortY);
    p.words(rulesLine(ui.found->rules), kLabelX, kFoundRulesY);
    p.words(winsLine(ui.found->rules), kLabelX, kFoundWinsY);
    if (!ui.found->keyed) {
        return;
    }
    passwordRows(p, ui, ui.fieldEntered && ui.searchRow == ConnectSearchRow::PASSWORD, blinkOn);
    const ConnectSearchRow cursorRow = kirpich::systems::drawnRow(ui.searchRow, ui.pointedRow, ui.fieldEntered);
    p.cursor(blinkOn, cursorRow == ConnectSearchRow::PASSWORD ? kPasswordLabelY : kConnectRowY);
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
    p.field("connect-field-password", ui.password, fieldAt(kHostPasswordFieldY),
            locked ? TextFieldLook::DIMMED : fieldLook(ui.fieldEntered && ui.hostRow == HostSetupRow::PASSWORD),
            blinkOn);

    // The port row takes a press whatever the mode, so it is never dimmed.
    p.words(kPortLabel, kLabelX, kPortRowY);
    p.entry("connect-port", ui.port, portEntry(), ui.fieldEntered && ui.hostRow == HostSetupRow::PORT);

    p.words(kOptionsWord, kLabelX, kOptionsRowY);
    p.words(kStartHosting, kLabelX, kStartHostingY);
    const HostSetupRow cursorRow = kirpich::systems::drawnRow(ui.hostRow, ui.pointedRow, ui.fieldEntered);
    const int cursorY = cursorRow == HostSetupRow::MODE       ? kModeRowY
                        : cursorRow == HostSetupRow::PASSWORD ? kHostPasswordLabelY
                        : cursorRow == HostSetupRow::PORT     ? kPortRowY
                        : cursorRow == HostSetupRow::OPTIONS  ? kOptionsRowY
                                                              : kStartHostingY;
    p.cursor(blinkOn, cursorY);
    p.status(ui, kStatusBottomY);
}

void hostWaitingPicture(Picture& p, const ConnectState& ui, std::string_view ownAddress) {
    p.heading(kHostGameHeading);
    p.status(ui, kStatusTopY);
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
    p.words(kWinsLabel, kLabelX, kWinsRowY);
    p.entry("connect-wins", ui.wins, winsEntry(), ui.fieldEntered && ui.optionsRow == GameOptionsRow::WINS);
    const GameOptionsRow cursorRow = kirpich::systems::drawnRow(ui.optionsRow, ui.pointedRow, ui.fieldEntered);
    p.cursor(blinkOn, cursorRow == GameOptionsRow::WINS ? kWinsRowY : kGhostRowY);
}

void hostApprovalPicture(Picture& p, const ConnectState& ui, const std::optional<LinkedProfile>& joiner,
                         const IconSheet& joinerIcon) {
    const std::string who = joinerWords(joiner, noticeAddress(ui.joinerName));
    p.heading(kHostGameHeading);
    p.notice(std::array{std::string_view{who}, kWantsToJoin});
    p.card(joiner, SerialRole::SLAVE, joinerIcon);
    p.presses();
}

void joinWaitingPicture(Picture& p, const ConnectState& ui, const std::optional<LinkedProfile>& host,
                        const IconSheet& hostIcon) {
    const std::string port = portLine(ui.joinedPort);
    p.heading(dialerHeading(ui));
    p.notice(std::array{kAwaitingApproval, noticeAddress(ui.joinedHost), std::string_view{port}},
             waitDots(ui.tick));
    p.card(host, SerialRole::MASTER, hostIcon);
}

void joinConfirmPicture(Picture& p, const ConnectState& ui, const kirpich::GameRules& rules,
                        const std::optional<LinkedProfile>& host, const IconSheet& hostIcon) {
    const std::string port      = portLine(ui.joinedPort);
    const std::string gameRules = gameRulesLine(rules);
    p.heading(dialerHeading(ui));
    p.notice(std::array{kHostWord, noticeAddress(ui.joinedHost), std::string_view{port}, kConnectedWord,
                        kGameRulesLabel, std::string_view{gameRules}});
    p.card(host, SerialRole::MASTER, hostIcon);
    p.presses();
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
        case GameState::HOST_APPROVAL:
        case GameState::JOIN_WAITING:
        case GameState::JOIN_CONFIRM:
            return true;
        default:
            return false;
    }
}

Layers ConnectScreen(const ConnectState& ui, GameState state, const kirpich::GameRules& rules,
                     std::string_view ownAddress, const std::optional<LinkedProfile>& other,
                     const IconSheet& otherIcon, bool blinkOn, const TileAtlas& atlas,
                     std::uint8_t ramp) {
    Picture p(atlas, ramp);
    // Once this copy has accepted the game there is nothing to go back from: only the host's answer moves it on.
    const bool canGoBack = state != GameState::JOIN_CONFIRM || !ui.joinConfirmed;
    p.add(BackButton(ui.mouseHere && canGoBack, atlas, ramp));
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
        case GameState::HOST_APPROVAL:
            hostApprovalPicture(p, ui, other, otherIcon);
            break;
        case GameState::JOIN_WAITING:
            joinWaitingPicture(p, ui, other, otherIcon);
            break;
        case GameState::JOIN_CONFIRM:
            joinConfirmPicture(p, ui, rules, other, otherIcon);
            break;
        default:
            break;
    }
    return {
        BackgroundLayer("connect-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("connect", kConnectContentZ, {p.take()}, LayerOptions{.regions = p.takeRegions()}),
    };
}

}  // namespace kirpich::render
