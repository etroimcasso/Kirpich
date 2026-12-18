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
using kirpich::GameRulesRow;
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

    [[nodiscard]] const TileAtlas& atlas() const { return atlas_; }
    [[nodiscard]] std::uint8_t     ramp() const { return ramp_; }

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

// A room's count against its maximum: 3 of 8.
std::string countLine(int count, int maxPlayers) {
    return std::to_string(count) + " " + std::string{kOfWord} + " " + std::to_string(maxPlayers);
}

// A room's kind as a word.
std::string_view kindWord(kirpich::RoomKind kind) {
    switch (kind) {
        case kirpich::RoomKind::ENDLESS: return kEndlessValue;
    }
    return kEndlessValue;
}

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
    if (ui.found->room.kind != kirpich::kNoRoomKind) {
        p.words(std::string{kRoomLabel} + " " + countLine(ui.found->room.count, ui.found->room.maxPlayers), kLabelX,
                kFoundRoomY);
    }
    if (!ui.found->keyed) {
        return;
    }
    passwordRows(p, ui, ui.fieldEntered && ui.searchRow == ConnectSearchRow::PASSWORD, blinkOn);
    const ConnectSearchRow cursorRow = kirpich::systems::drawnRow(ui.searchRow, ui.pointedRow, ui.fieldEntered);
    p.cursor(blinkOn, cursorRow == ConnectSearchRow::PASSWORD ? kPasswordLabelY : kConnectRowY);
}

// Host Game's setup screen, or Host Room's page with max players after the port; `set game rules` last.
void hostSetupPicture(Picture& p, const ConnectState& ui, bool blinkOn) {
    const bool room = ui.hostingRoom;
    const auto y    = [room](HostSetupRow row) { return hostRowY(row, room); };
    p.heading(room ? kHostRoomHeading : kHostGameHeading);

    p.words(kModeLabel, kLabelX, y(HostSetupRow::MODE));
    p.words(ui.hostKeyed ? kPasswordValue : kOpenValue, kModeValueX, y(HostSetupRow::MODE));
    if (ui.hostKeyed) {
        p.arrow("connect-mode-left", kModeLeftArrowX, y(HostSetupRow::MODE), ArrowDirection::LEFT);
    } else {
        p.arrow("connect-mode-right", kModeRightArrowX, y(HostSetupRow::MODE), ArrowDirection::RIGHT);
    }

    const bool locked = !ui.hostKeyed;
    if (locked) {
        p.dimWords(kPasswordLabel, kLabelX, y(HostSetupRow::PASSWORD));
    } else {
        p.words(kPasswordLabel, kLabelX, y(HostSetupRow::PASSWORD));
    }
    p.field("connect-field-password", ui.password, fieldAt(hostPasswordFieldY(room)),
            locked ? TextFieldLook::DIMMED : fieldLook(ui.fieldEntered && ui.hostRow == HostSetupRow::PASSWORD),
            blinkOn);

    // The port row takes a press whatever the mode, so it is never dimmed.
    p.words(kPortLabel, kLabelX, y(HostSetupRow::PORT));
    p.entry("connect-port", ui.port, portEntry(room), ui.fieldEntered && ui.hostRow == HostSetupRow::PORT);

    if (room) {
        p.words(kMaxPlayersLabel, kLabelX, y(HostSetupRow::MAX_PLAYERS));
        p.entry("connect-max-players", ui.maxPlayers, maxPlayersEntry(),
                ui.fieldEntered && ui.hostRow == HostSetupRow::MAX_PLAYERS);
    }

    p.words(kSetGameRules, kLabelX, y(HostSetupRow::RULES));
    p.cursor(blinkOn, y(kirpich::systems::drawnRow(ui.hostRow, ui.pointedRow, ui.fieldEntered)));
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

// The Game Rules page: the ghost piece; Host Game's wins, or Host Room's kind with no arrow, the one kind there
// is; `start hosting`; the cursor; and the status line, which reads cannot host here when the port is not taken.
void gameRulesPicture(Picture& p, const ConnectState& ui, bool blinkOn) {
    const auto y = [](GameRulesRow row) { return gameRulesRowY(row); };
    p.heading(kGameRulesHeading);
    p.words(kGhostLabel, kLabelX, y(GameRulesRow::GHOST));
    p.words(onOff(ui.rules.ghost), kModeValueX, y(GameRulesRow::GHOST));
    if (ui.rules.ghost) {
        p.arrow("connect-ghost-left", kModeLeftArrowX, y(GameRulesRow::GHOST), ArrowDirection::LEFT);
    } else {
        p.arrow("connect-ghost-right", kModeRightArrowX, y(GameRulesRow::GHOST), ArrowDirection::RIGHT);
    }
    if (ui.hostingRoom) {
        p.words(kRoomLabel, kLabelX, y(GameRulesRow::ROOM));
        p.words(kEndlessValue, kModeValueX, y(GameRulesRow::ROOM));
    } else {
        p.words(kWinsLabel, kLabelX, y(GameRulesRow::WINS));
        p.entry("connect-wins", ui.wins, winsEntry(), ui.fieldEntered && ui.rulesRow == GameRulesRow::WINS);
    }
    p.words(kStartHosting, kLabelX, y(GameRulesRow::START));
    p.cursor(blinkOn, y(kirpich::systems::drawnRow(ui.rulesRow, ui.pointedRow, ui.fieldEntered)));
    p.status(ui, kStatusBottomY);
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

// The confirm screen: the host, its address and port, `connected`, and the rules; and from a room, its kind
// and count under the rules. A room's lines that would run into the card leave `connected` out.
void joinConfirmPicture(Picture& p, const ConnectState& ui, const kirpich::GameRules& rules,
                        const std::optional<LinkedProfile>& host, const IconSheet& hostIcon,
                        const kirpich::RoomState& room) {
    const std::string port      = portLine(ui.joinedPort);
    const std::string gameRules = gameRulesLine(rules);
    p.heading(dialerHeading(ui));
    if (room.maxPlayers == 0) {
        p.notice(std::array{kHostWord, noticeAddress(ui.joinedHost), std::string_view{port}, kConnectedWord,
                            kGameRulesLabel, std::string_view{gameRules}});
    } else {
        const std::string roomLine =
            std::string{kindWord(room.kind)} + " " + countLine(room.welcomeCount, room.maxPlayers);
        const std::array full{kHostWord,       noticeAddress(ui.joinedHost),  std::string_view{port}, kConnectedWord,
                              kGameRulesLabel, std::string_view{gameRules}, std::string_view{roomLine}};
        if (noticeLineCount(full, kNoticeWidth) <= kNoticeMaxLines) {
            p.notice(full);
        } else {
            p.notice(std::array{kHostWord, noticeAddress(ui.joinedHost), std::string_view{port}, kGameRulesLabel,
                                std::string_view{gameRules}, std::string_view{roomLine}});
        }
    }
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
        case GameState::HOST_ROOM_SETUP:
        case GameState::HOST_WAITING:
        case GameState::GAME_RULES:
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
                     std::uint8_t ramp, const kirpich::RoomState& room) {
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
        case GameState::HOST_ROOM_SETUP:
            hostSetupPicture(p, ui, blinkOn);
            break;
        case GameState::HOST_WAITING:
            hostWaitingPicture(p, ui, ownAddress);
            break;
        case GameState::GAME_RULES:
            gameRulesPicture(p, ui, blinkOn);
            break;
        case GameState::HOST_APPROVAL:
            hostApprovalPicture(p, ui, other, otherIcon);
            break;
        case GameState::JOIN_WAITING:
            joinWaitingPicture(p, ui, other, otherIcon);
            break;
        case GameState::JOIN_CONFIRM:
            joinConfirmPicture(p, ui, rules, other, otherIcon, room);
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
