#pragma once

// Where the connect screens put things, in viewport pixels, and every word they draw.
//
// Every position here is a pixel. Each screen is a heading, rows of labels with the cursor before the
// row it is on, text fields drawn a place to a glyph, and a status line; or, where one copy answers the
// other, a heading over a notice's centered lines, and the other player's card under them. The checks at
// the bottom keep the words inside the screen and clear of each other. Shared by the screen function and by
// the tests that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/number_entry.h"  // NumberEntryLayout, kNumberEntryArrowRise, kNumberEntryGlyph
#include "render/components/player_card.h"  // PlayerCardLayout, kScoreWord
#include "render/components/selector_row.h"  // SelectorRowLayout, selectorArrowAt
#include "render/components/text_field.h"  // TextFieldLayout, kTextFieldArrowRise, kTextFieldUnderscore
#include "render/screens/connect/connect_state.h"
#include "state/player_profile.h"  // kProfileIconSide, kUsernameLength
#include "systems/back_button.h"   // the back arrow's place

namespace kirpich::render::connect {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// ── Words ───────────────────────────────────────────────────────────────────────────────────────

// The menu's three headings and their rows. `tournament` stands under both `connect` and `host`.
inline constexpr std::string_view kConnectHeading = "connect";
inline constexpr std::string_view kHostHeading    = "host";
inline constexpr std::string_view kUserHeading    = "user";
inline constexpr std::string_view kDirectWord     = "direct";
inline constexpr std::string_view kSearchWord     = "search";
inline constexpr std::string_view kGameWord       = "game";
inline constexpr std::string_view kRoomWord       = "room";
inline constexpr std::string_view kTournamentWord = "tournament";
inline constexpr std::string_view kProfileWord    = "profile";

// The screens' headings: the joiner's two, which its waiting and confirm screens keep from the screen it
// dialed from; the one Host Game's setup, waiting and approval screens share; Host Room's page's; and the
// Game Rules page's.
inline constexpr std::string_view kDirectHeading    = "direct";
inline constexpr std::string_view kSearchHeading    = "search";
inline constexpr std::string_view kHostGameHeading  = "host game";
inline constexpr std::string_view kHostRoomHeading  = "host room";
inline constexpr std::string_view kGameRulesHeading = "game rules";

// The rows' labels and the mode's two values. A setup screen's last row is `set game rules`, which opens the
// Game Rules page; that page's last row is `start hosting`, on the same line.
inline constexpr std::string_view kAddressLabel  = "address";
inline constexpr std::string_view kPasswordLabel = "password";
inline constexpr std::string_view kConnectLabel  = "connect";
inline constexpr std::string_view kModeLabel     = "mode";
inline constexpr std::string_view kOpenValue     = "open";
inline constexpr std::string_view kPasswordValue = "password";
inline constexpr std::string_view kSetGameRules  = "set game rules";
inline constexpr std::string_view kStartHosting  = "start hosting";

// The ghost rule's label and its two values, on the Game Rules page and, with a space between, on the search
// screen under a found host's port. The settings screen's ghost row reads the same word.
inline constexpr std::string_view kGhostLabel = "ghost";
inline constexpr std::string_view kOffValue   = "off";
inline constexpr std::string_view kOnValue    = "on";

// The port's label: before the number on the search, waiting and joiner's screens, and before the entry
// on the host's setup screen.
inline constexpr std::string_view kPortLabel = "port";

// The wins rule's label: before its entry on the Game Rules page Host Game opens, and before the number on
// the search screen under a found host's rules and on the confirm screen's rules line.
inline constexpr std::string_view kWinsLabel = "wins";

// A Series' games label, before its entry on the Game Rules page Host Room opens.
inline constexpr std::string_view kGamesLabel = "games";

// Host Room's max players label; a room's three modes, which the Game Rules page Host Room opens shows under
// kModeLabel; and the room's label, which stands before the count on the search screen.
inline constexpr std::string_view kMaxPlayersLabel = "max players";
inline constexpr std::string_view kSeriesValue     = "series";
inline constexpr std::string_view kKnockoutValue   = "knockout";
inline constexpr std::string_view kEndlessValue    = "endless";
inline constexpr std::string_view kRoomLabel       = "room";

// A room's count against its maximum, as the search screen and the confirm screen show it: 3 of 8.
inline constexpr std::string_view kOfWord = "of";

// The approval screen: who is asking, over kWantsToJoin. A joiner with a username is named by it; one
// without is kJoinerPlaceholder, followed by its address in parentheses when the address is known.
inline constexpr std::string_view kJoinerPlaceholder = "a player";
inline constexpr std::string_view kWantsToJoin       = "wants to join";

// The joiner's waiting screen: these words over the host's address and port.
inline constexpr std::string_view kAwaitingApproval = "awaiting approval from host";

// The joiner's confirm screen: the host's address and port between the first two, then the rules: the
// ghost piece while it is on, and always the wins, one after another.
inline constexpr std::string_view kHostWord       = "host";
inline constexpr std::string_view kConnectedWord  = "connected";
inline constexpr std::string_view kGameRulesLabel = "game rules:";
inline constexpr std::string_view kRuleSeparator  = " | ";

// The two presses the approval and confirm screens take, on one line.
inline constexpr std::string_view kAcceptDenyWords = "a accept  b deny";

// The cursor, as the DMG screen draws it.
inline constexpr std::string_view kCursor = "-";

// What the status line says for each status. IDLE says nothing.
inline constexpr std::string_view kSearchingWords        = "searching";
inline constexpr std::string_view kFoundWords            = "found";
inline constexpr std::string_view kDialingWords          = "dialing";
inline constexpr std::string_view kLinkedWords           = "linked";
inline constexpr std::string_view kWaitingWords          = "waiting";
inline constexpr std::string_view kNoAnswerWords         = "no answer";
inline constexpr std::string_view kWrongPasswordWords    = "wrong password";
inline constexpr std::string_view kDifferentVersionWords = "different version";
inline constexpr std::string_view kHostBusyWords         = "host is busy";
inline constexpr std::string_view kDeclinedWords         = "host declined";
inline constexpr std::string_view kBadAddressWords       = "bad address";
inline constexpr std::string_view kCannotSearchWords     = "cannot search here";
inline constexpr std::string_view kCannotHostWords       = "cannot host here";
inline constexpr std::string_view kDroppedWords          = "connection dropped";
inline constexpr std::string_view kRoomFullWords         = "room is full";

[[nodiscard]] constexpr std::string_view statusWords(kirpich::ConnectStatus status) noexcept {
    using kirpich::ConnectStatus;
    switch (status) {
        case ConnectStatus::IDLE:             return {};
        case ConnectStatus::SEARCHING:        return kSearchingWords;
        case ConnectStatus::FOUND:            return kFoundWords;
        case ConnectStatus::DIALING:          return kDialingWords;
        case ConnectStatus::LINKED:           return kLinkedWords;
        case ConnectStatus::WAITING:          return kWaitingWords;
        case ConnectStatus::NO_ANSWER:        return kNoAnswerWords;
        case ConnectStatus::REFUSED_PASSWORD: return kWrongPasswordWords;
        case ConnectStatus::REFUSED_VERSION:  return kDifferentVersionWords;
        case ConnectStatus::REFUSED_BUSY:     return kHostBusyWords;
        case ConnectStatus::DECLINED:         return kDeclinedWords;
        case ConnectStatus::BAD_ADDRESS:      return kBadAddressWords;
        case ConnectStatus::CANNOT_SEARCH:    return kCannotSearchWords;
        case ConnectStatus::CANNOT_HOST:      return kCannotHostWords;
        case ConnectStatus::DROPPED:          return kDroppedWords;
        case ConnectStatus::ROOM_FULL:        return kRoomFullWords;
    }
    return {};
}

// Whether the screen is waiting on the network in `status`, and so shows its dots.
[[nodiscard]] constexpr bool statusWaits(kirpich::ConnectStatus status) noexcept {
    using kirpich::ConnectStatus;
    return status == ConnectStatus::SEARCHING || status == ConnectStatus::DIALING ||
           status == ConnectStatus::WAITING || status == ConnectStatus::LINKED;
}

// The dots after a wait's words: one, two, three and round again, kWaitDotTicks ticks on each. `tick` is
// the screens' count (ConnectState::tick).
inline constexpr std::uint32_t kWaitDotTicks = 20;
inline constexpr int           kMaxWaitDots  = 3;

[[nodiscard]] constexpr int waitDots(std::uint32_t tick) noexcept {
    return 1 + static_cast<int>(tick / kWaitDotTicks) % kMaxWaitDots;
}

// ── The menu ────────────────────────────────────────────────────────────────────────────────────

// The three headings at kHeadingX, each with its rows under it, indented and kMenuRowPitch apart;
// the cursor stands before the row it is on.
inline constexpr int kHeadingX        = 24;
inline constexpr int kConnectHeadingY = 6;
inline constexpr int kHostHeadingY    = 57;
inline constexpr int kUserHeadingY    = 108;
inline constexpr int kMenuRowX        = 40;
inline constexpr int kMenuRowPitch    = 11;
inline constexpr int kMenuCursorX     = kMenuRowX - 2 * kGlyph;

[[nodiscard]] constexpr int menuRowY(kirpich::ConnectMenuRow row) noexcept {
    switch (row) {
        case kirpich::ConnectMenuRow::DIRECT:          return kConnectHeadingY + kMenuRowPitch;
        case kirpich::ConnectMenuRow::SEARCH:          return kConnectHeadingY + 2 * kMenuRowPitch;
        case kirpich::ConnectMenuRow::JOIN_TOURNAMENT: return kConnectHeadingY + 3 * kMenuRowPitch;
        case kirpich::ConnectMenuRow::HOST_GAME:       return kHostHeadingY + kMenuRowPitch;
        case kirpich::ConnectMenuRow::HOST_ROOM:       return kHostHeadingY + 2 * kMenuRowPitch;
        case kirpich::ConnectMenuRow::HOST_TOURNAMENT: return kHostHeadingY + 3 * kMenuRowPitch;
        case kirpich::ConnectMenuRow::PROFILE:         return kUserHeadingY + kMenuRowPitch;
    }
    return kConnectHeadingY;
}

// The row under a pixel of the screen, the dimmed ones among them, or nothing. A row is the screen's whole width
// and its pitch high, so two rows in a group have nothing between them. A heading's line is no row's.
[[nodiscard]] constexpr std::optional<kirpich::ConnectMenuRow> menuRowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (int i = 0; i <= static_cast<int>(kirpich::ConnectMenuRow::PROFILE); ++i) {
        const auto row = static_cast<kirpich::ConnectMenuRow>(i);
        const int  top = menuRowY(row) - (kMenuRowPitch - kGlyph) / 2;
        if (y >= top && y < top + kMenuRowPitch) return row;
    }
    return std::nullopt;
}

// ── The other eight screens ─────────────────────────────────────────────────────────────────────

// Each screen's heading, centered on the heading line.
inline constexpr int kScreenHeadingY = 16;

[[nodiscard]] constexpr int centeredX(std::string_view text) noexcept {
    return (kScreenWidth - static_cast<int>(text.size()) * kGlyph) / 2;
}

// A row's label at kLabelX, with the cursor before it at kCursorX.
inline constexpr int kLabelX  = 24;
inline constexpr int kCursorX = 8;

// A text field: its places a glyph apart from kFieldX, kFieldPlacesPerLine to a line and its lines
// kFieldLineGap apart, which leaves a line between them for the arrows over and under the picked
// place. A field keeps kFieldMargin clear at each side of the screen, as the rest of the screen's words
// do. A place nothing is written in shows an underscore (kTextFieldUnderscore), so the field's length
// shows before anything is typed.
inline constexpr int kFieldMargin        = 16;
inline constexpr int kFieldX             = kFieldMargin;
inline constexpr int kFieldPlacesPerLine = (kScreenWidth - 2 * kFieldMargin) / kGlyph;
inline constexpr int kFieldLineGap       = 16;

// A field whose first line stands at `y`.
[[nodiscard]] constexpr TextFieldLayout fieldAt(int y) noexcept {
    return {.x             = kFieldX,
            .y             = y,
            .placesPerLine = kFieldPlacesPerLine,
            .lineGap       = kFieldLineGap,
            .emptyPlace    = kTextFieldUnderscore};
}

// How many lines the address takes.
inline constexpr int kAddressLines =
    (kirpich::kAddressLimit + kFieldPlacesPerLine - 1) / kFieldPlacesPerLine;

// The direct screen: the address label, the address's lines, the password label and its line, and
// `connect`.
inline constexpr int kAddressLabelY  = 32;
inline constexpr int kAddressFieldY  = 48;
inline constexpr int kPasswordLabelY = 96;
inline constexpr int kPasswordFieldY = 112;
inline constexpr int kConnectRowY    = 128;

// The status line, centered at the bottom of the direct and setup screens and under the heading of
// the search and waiting screens.
inline constexpr int kStatusBottomY = 136;
inline constexpr int kStatusTopY    = 32;

// A row as the mouse finds it is the screen's whole width, and reaches from its label down over its field: the
// direct screen's three, and the password row and `connect` of the search screen, which stand where they do there.
[[nodiscard]] constexpr std::optional<kirpich::ConnectDirectRow> directRowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth || y < kAddressLabelY || y >= kStatusBottomY) {
        return std::nullopt;
    }
    return y < kPasswordLabelY ? kirpich::ConnectDirectRow::ADDRESS
           : y < kConnectRowY  ? kirpich::ConnectDirectRow::PASSWORD
                               : kirpich::ConnectDirectRow::CONNECT;
}
[[nodiscard]] constexpr std::optional<kirpich::ConnectSearchRow> searchRowAt(int x, int y) noexcept {
    const std::optional<kirpich::ConnectDirectRow> row = directRowAt(x, y);
    if (!row || *row == kirpich::ConnectDirectRow::ADDRESS) {
        return std::nullopt;
    }
    return *row == kirpich::ConnectDirectRow::PASSWORD ? kirpich::ConnectSearchRow::PASSWORD
                                                       : kirpich::ConnectSearchRow::CONNECT;
}

// The search screen: the found host's address, its port and its rules under the status line, then a game's
// wins or, in their place, a room's count; the password rows stand where the direct screen's do.
inline constexpr int kFoundHostY  = 48;
inline constexpr int kFoundPortY  = 56;
inline constexpr int kFoundRulesY = 64;
inline constexpr int kFoundWinsY  = kFoundRulesY + kGlyph;
inline constexpr int kFoundRoomY  = kFoundWinsY;  // a room has no wins rule, so its count takes their line

// The host's setup: the mode row with its selector, the password label and line, the port row with its
// label and entry on one line, and `set game rules` on the last line, kLastRowY, which the Game Rules page's
// `start hosting` shares. The mode's value and the port's entry stand in one column, at kModeValueX.
inline constexpr int kModeRowY           = 32;
inline constexpr int kModeLeftArrowX     = 72;
inline constexpr int kModeValueX         = 80;
inline constexpr int kModeRightArrowX    = 144;
inline constexpr int kHostPasswordLabelY = 48;
inline constexpr int kHostPasswordFieldY = 64;
inline constexpr int kPortRowY           = 88;
inline constexpr int kPortFieldX         = kModeValueX;
inline constexpr int kLastRowY           = 120;

// How far above and below its glyphs a one-line row of the host's screens reaches for the mouse.
inline constexpr int kRowMargin = 4;

// Host Room's page: Host Game's rows with max players after the port, the five lines down to it kRoomRowPitch
// apart from the mode row, the password's field on a line of its own, and `set game rules` on kLastRowY. The
// values stand in the mode's column, but max players' entry at kMaxPlayersEntryX, after its longer label. An
// entered number's arrows stand over the neighboring lines.
inline constexpr int kRoomRowPitch     = 12;
inline constexpr int kMaxPlayersEntryX = 128;

// The line a row of the host's setup screen stands on: Host Game's, or Host Room's page's.
[[nodiscard]] constexpr int hostRowY(kirpich::HostSetupRow row, bool hostingRoom) noexcept {
    using kirpich::HostSetupRow;
    if (row == HostSetupRow::RULES) {
        return kLastRowY;
    }
    if (!hostingRoom) {
        switch (row) {
            case HostSetupRow::MODE:        return kModeRowY;
            case HostSetupRow::PASSWORD:    return kHostPasswordLabelY;
            case HostSetupRow::PORT:        return kPortRowY;
            case HostSetupRow::MAX_PLAYERS: return kPortRowY;  // not on Host Game's screen
            case HostSetupRow::RULES:       return kLastRowY;
        }
        return kModeRowY;
    }
    // The password's field takes the line after its label, so every row below it stands one line lower.
    const int line = static_cast<int>(row) + (row > HostSetupRow::PASSWORD ? 1 : 0);
    return kModeRowY + line * kRoomRowPitch;
}

// The password's field on the host's setup screen.
[[nodiscard]] constexpr int hostPasswordFieldY(bool hostingRoom) noexcept {
    return hostingRoom ? hostRowY(kirpich::HostSetupRow::PASSWORD, true) + kRoomRowPitch : kHostPasswordFieldY;
}

// The port entry and max players', each on its row's line.
[[nodiscard]] constexpr NumberEntryLayout portEntry(bool hostingRoom) noexcept {
    return {.x = kPortFieldX, .y = hostRowY(kirpich::HostSetupRow::PORT, hostingRoom)};
}
[[nodiscard]] constexpr NumberEntryLayout maxPlayersEntry() noexcept {
    return {.x = kMaxPlayersEntryX, .y = hostRowY(kirpich::HostSetupRow::MAX_PLAYERS, true)};
}

// The host's setup rows as the mouse finds them, each the screen's whole width: Host Game's, or Host Room's
// page's with max players. The password's reaches down over its field, the rest are one line; on Host Room's
// page, whose lines stand closer, each above `set game rules` reaches halfway to its neighbors.
[[nodiscard]] constexpr std::optional<kirpich::HostSetupRow> hostSetupRowAt(int x, int y, bool hostingRoom = false) noexcept {
    using kirpich::HostSetupRow;
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    const int margin = hostingRoom ? (kRoomRowPitch - kGlyph) / 2 : kRowMargin;
    const auto line  = [y](int rowY, int reach) { return y >= rowY - reach && y < rowY + kGlyph + reach; };
    const int passwordY = hostRowY(HostSetupRow::PASSWORD, hostingRoom);
    if (y >= passwordY - margin && y < hostPasswordFieldY(hostingRoom) + kGlyph + margin) {
        return HostSetupRow::PASSWORD;
    }
    for (int i = 0; i <= static_cast<int>(HostSetupRow::RULES); ++i) {
        const auto row    = static_cast<HostSetupRow>(i);
        const bool onPage = hostingRoom || row != HostSetupRow::MAX_PLAYERS;
        const int  reach  = row == HostSetupRow::RULES ? kRowMargin : margin;
        if (onPage && row != HostSetupRow::PASSWORD && line(hostRowY(row, hostingRoom), reach)) return row;
    }
    return std::nullopt;
}

// The Game Rules page: a rule a line, kRulesRowPitch apart from the mode row's line, so the ghost row's value
// and arrows stand where the setup screen's mode has them; the wins row (Host Game's) or the room's mode row
// (Host Room's) on the line under it, its entry or its mode and arrows in the same columns; a Series' games
// on the line under that; and `start hosting` on kLastRowY.
inline constexpr int kRulesRowPitch = 16;

// The line a row of the Game Rules page stands on.
[[nodiscard]] constexpr int gameRulesRowY(kirpich::GameRulesRow row) noexcept {
    using kirpich::GameRulesRow;
    switch (row) {
        case GameRulesRow::GHOST: return kModeRowY;
        case GameRulesRow::WINS:
        case GameRulesRow::MODE:  return kModeRowY + kRulesRowPitch;
        case GameRulesRow::GAMES: return kModeRowY + 2 * kRulesRowPitch;
        case GameRulesRow::START: return kLastRowY;
    }
    return kModeRowY;
}

// The wins entry: its kWinsPlaces digits on the wins row's line.
[[nodiscard]] constexpr NumberEntryLayout winsEntry() noexcept {
    return {.x = kModeValueX, .y = gameRulesRowY(kirpich::GameRulesRow::WINS)};
}

// A Series' games entry: its kGamesPlaces digits on the games row's line.
[[nodiscard]] constexpr NumberEntryLayout gamesEntry() noexcept {
    return {.x = kModeValueX, .y = gameRulesRowY(kirpich::GameRulesRow::GAMES)};
}

// A selector row (render/components/selector_row.h) on the line at `y`, in the columns every connect screen's
// selector shares: the label at kLabelX, the arrows either side of the value at kModeValueX. The setup screens'
// mode, the Game Rules page's ghost piece and the room's mode are each one.
[[nodiscard]] constexpr SelectorRowLayout selectorAt(int y) noexcept {
    return {.labelX      = kLabelX,
            .leftArrowX  = kModeLeftArrowX,
            .valueX      = kModeValueX,
            .rightArrowX = kModeRightArrowX,
            .y           = y,
            .arrowZ      = 30};
}

// The Game Rules rows as the mouse finds them, each the screen's whole width and one line: the wins row on
// the page Host Game opens, the mode row and the games row on the page Host Room opens. Whether the games row
// is shown is the caller's to read (gameRulesRowShown, connect.h).
[[nodiscard]] constexpr std::optional<kirpich::GameRulesRow> gameRulesRowAt(int x, int y, bool hostingRoom) noexcept {
    using kirpich::GameRulesRow;
    const auto line = [y](int rowY) { return y >= rowY - kRowMargin && y < rowY + kGlyph + kRowMargin; };
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    if (line(gameRulesRowY(GameRulesRow::GHOST))) return GameRulesRow::GHOST;
    if (line(gameRulesRowY(GameRulesRow::WINS))) return hostingRoom ? GameRulesRow::MODE : GameRulesRow::WINS;
    if (hostingRoom && line(gameRulesRowY(GameRulesRow::GAMES))) return GameRulesRow::GAMES;
    if (line(gameRulesRowY(GameRulesRow::START))) return GameRulesRow::START;
    return std::nullopt;
}

// The waiting screen: the address label and the address, the port, and the password label and the
// password while the host wants one.
inline constexpr int kOwnAddressLabelY = 56;
inline constexpr int kOwnAddressY      = 64;
inline constexpr int kOwnPortY         = 80;
inline constexpr int kOwnPasswordLabelY = 96;
inline constexpr int kOwnPasswordY      = 104;

// A notice, which the approval screen and the joiner's two screens are: centered lines of at most
// kNoticeWidth characters, kNoticeLineStep apart from kNoticeTextY, the other player's card under them, and
// the two presses at the bottom. The words and the card share the room between the heading and the presses,
// about half each. An address on a notice is cut to its first kNoticeAddressLimit characters, two lines.
// The confirm screen's words are the longest: `host`, the address on two lines, the port, `connected`, and
// the rules on two.
inline constexpr int         kNoticeWidth        = kFieldPlacesPerLine;
inline constexpr int         kNoticeTextY        = 32;
inline constexpr int         kNoticeLineStep     = 8;
inline constexpr int         kNoticeMaxLines     = 7;
inline constexpr std::size_t kNoticeAddressLimit = 32;
inline constexpr int         kNoticePressesY     = 132;

// The answer under a pixel of the presses' line, true for accept, or nothing off it. The two halve the screen's
// width, as they stand on it.
[[nodiscard]] constexpr std::optional<bool> noticeAnswerAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth || y < kNoticePressesY - kRowMargin ||
        y >= kNoticePressesY + kGlyph + kRowMargin) {
        return std::nullopt;
    }
    return x < kScreenWidth / 2;
}

// The card: a box with a border kCardBorder thick, the picture kCardPad inside it, and the three rows beside
// the picture, the first two as tall together as it is.
inline constexpr int kCardX         = 4;
inline constexpr int kCardY         = 92;
inline constexpr int kCardWidth     = 152;
inline constexpr int kCardHeight    = 32;
inline constexpr int kCardBorder    = 1;
inline constexpr int kCardPad       = 3;
inline constexpr int kCardIconX     = kCardX + kCardBorder + kCardPad;
inline constexpr int kCardIconY     = kCardY + kCardBorder + kCardPad;
inline constexpr int kCardTextX     = kCardIconX + kirpich::kProfileIconSide + 4;
inline constexpr int kCardNameY     = kCardIconY;
inline constexpr int kCardScoreY    = kCardNameY + kGlyph;
inline constexpr int kCardRecordY   = kCardScoreY + kGlyph;
inline constexpr int kCardValueEndX = kCardX + kCardWidth - kCardBorder - kCardPad;

inline constexpr PlayerCardLayout kCardLayout{
    .iconX     = kCardIconX,
    .iconY     = kCardIconY,
    .textX     = kCardTextX,
    .nameY     = kCardNameY,
    .scoreY    = kCardScoreY,
    .recordY   = kCardRecordY,
    .valueEndX = kCardValueEndX,
};

// The content draws over the backdrop; the arrows stand above the glyphs inside it.
inline constexpr std::int32_t kConnectContentZ = 10;
inline constexpr std::int32_t kArrowZ          = 30;

// ── Checks ──────────────────────────────────────────────────────────────────────────────────────

static_assert(kFieldX + kFieldPlacesPerLine * kGlyph <= kScreenWidth - kFieldMargin,
              "a field's line runs into the right margin");
static_assert(kAddressLines == 3, "the address takes three lines");
static_assert(kirpich::kPasswordLimit <= kFieldPlacesPerLine, "a password is one line");
static_assert(kMenuCursorX >= 0, "the menu's cursor runs off the screen");
static_assert(kMenuCursorX + kGlyph <= kMenuRowX, "the menu's cursor runs into its row");
static_assert(systems::kBackButtonWidth <= kHeadingX &&
                  !menuRowAt(systems::kBackButtonX, systems::kBackButtonHeight - 1),
              "the back arrow's corner reaches the menu");
static_assert(systems::kBackButtonHeight <= kScreenHeadingY, "the back arrow's corner reaches the headings");
static_assert(kMenuRowPitch > kGlyph, "the menu's rows run into each other");
static_assert(kMenuRowX + static_cast<int>(kTournamentWord.size()) * kGlyph <= kScreenWidth,
              "the menu's longest row runs off the screen");
static_assert(menuRowY(kirpich::ConnectMenuRow::JOIN_TOURNAMENT) + kGlyph <= kHostHeadingY,
              "the connect rows run into the host heading");
static_assert(menuRowY(kirpich::ConnectMenuRow::HOST_TOURNAMENT) + kGlyph <= kUserHeadingY,
              "the host rows run into the user heading");
static_assert(menuRowY(kirpich::ConnectMenuRow::PROFILE) + kGlyph <= kScreenHeight,
              "the user rows run off the screen");
static_assert(kCursorX + kGlyph <= kLabelX, "the cursor runs into a label");
static_assert(kLabelX + static_cast<int>(kSetGameRules.size()) * kGlyph <= kScreenWidth,
              "the longest label runs off the screen");
static_assert(kAddressLabelY + kGlyph <= kAddressFieldY - kTextFieldArrowRise,
              "the address label runs into the arrow over the first line");
static_assert(kAddressFieldY + (kAddressLines - 1) * kFieldLineGap + kTextFieldArrowRise + kGlyph <=
                  kPasswordLabelY,
              "the address's arrows run into the password label");
static_assert(kPasswordLabelY + kGlyph <= kPasswordFieldY - kTextFieldArrowRise,
              "the password label runs into the arrow over its line");
static_assert(kPasswordFieldY + kTextFieldArrowRise + kGlyph <= kConnectRowY,
              "the password's arrow runs into the connect row");
static_assert(kConnectRowY + kGlyph <= kStatusBottomY, "the connect row runs into the status line");
static_assert(kStatusBottomY + kGlyph <= kScreenHeight, "the status line runs off the screen");
static_assert(static_cast<int>(kDroppedWords.size()) * kGlyph <= kScreenWidth,
              "the longest status runs off the screen");
static_assert(static_cast<int>(kDifferentVersionWords.size()) <= static_cast<int>(kDroppedWords.size()),
              "connection dropped is the longest status");
static_assert((static_cast<int>(kSearchingWords.size()) + 2 * kMaxWaitDots) * kGlyph <= kScreenWidth,
              "the longest wait's dots run off the screen");
static_assert(kStatusTopY + kGlyph <= kFoundHostY, "the status runs into the found host");
static_assert(kFoundPortY + kGlyph <= kFoundRulesY, "the found port runs into the rules");
static_assert(kFoundWinsY + kGlyph <= kPasswordLabelY, "the found wins run into the password label");
static_assert(kLabelX + static_cast<int>(kModeLabel.size()) * kGlyph <= kModeLeftArrowX,
              "the mode label runs into its arrow");
static_assert(kModeLeftArrowX + kGlyph <= kModeValueX, "the left arrow runs into the mode");
static_assert(kModeValueX + static_cast<int>(kPasswordValue.size()) * kGlyph <= kModeRightArrowX,
              "the longest mode runs into the right arrow");
static_assert(kModeRightArrowX + kGlyph <= kScreenWidth, "the right arrow runs off the screen");
static_assert(kModeRowY + kGlyph <= kHostPasswordLabelY, "the mode row runs into the password label");
static_assert(kHostPasswordLabelY + kGlyph <= kHostPasswordFieldY - kTextFieldArrowRise,
              "the host's password label runs into the arrow over its line");
static_assert(kHostPasswordFieldY + kTextFieldArrowRise + kGlyph <= kPortRowY - kNumberEntryArrowRise,
              "the host's password arrow runs into the port's arrow");
static_assert(kLabelX + static_cast<int>(kPortLabel.size()) * kGlyph <= kPortFieldX - kNumberEntryGlyph,
              "the port label runs into its entry's left arrow");
static_assert(kPortFieldX + (kirpich::kPortLimit + 1) * kNumberEntryGlyph <= kScreenWidth - kFieldMargin,
              "the port's right arrow runs into the right margin");
static_assert(kPortRowY + kNumberEntryArrowRise + kGlyph <= kLastRowY,
              "the port's arrow runs into set game rules");
static_assert(gameRulesRowY(kirpich::GameRulesRow::GHOST) + kGlyph <=
                  gameRulesRowY(kirpich::GameRulesRow::WINS) - kNumberEntryArrowRise,
              "the wins entry's up arrow runs into the ghost row");
static_assert(kLabelX + static_cast<int>(kWinsLabel.size()) * kGlyph <= kModeValueX - kNumberEntryGlyph,
              "the wins label runs into its entry's left arrow");
static_assert(kModeValueX + (kirpich::kWinsPlaces + 1) * kNumberEntryGlyph <= kScreenWidth,
              "the wins entry's right arrow runs off the screen");
static_assert(winsEntry().y + kNumberEntryArrowRise + kGlyph <= kLastRowY,
              "the wins entry's down arrow runs into start hosting");
static_assert(kStartHosting.size() <= kSetGameRules.size() && kMaxPlayersLabel.size() <= kSetGameRules.size(),
              "set game rules is the longest label");
static_assert(hostRowY(kirpich::HostSetupRow::MODE, true) == 32 && hostRowY(kirpich::HostSetupRow::PORT, true) == 68 &&
                  hostRowY(kirpich::HostSetupRow::MAX_PLAYERS, true) == 80 &&
                  hostRowY(kirpich::HostSetupRow::RULES, true) == 120 && hostPasswordFieldY(true) == 56,
              "Host Room's page is mode, password, its field, port and max players at a pitch of 12 from 32, and set "
              "game rules at 120");
static_assert(kRoomRowPitch >= kGlyph + 2, "Host Room's lines run into each other");
static_assert(maxPlayersEntry().y + kNumberEntryArrowRise + kGlyph <= kLastRowY - kRowMargin,
              "max players' down arrow runs into set game rules");
static_assert(kLabelX + static_cast<int>(kMaxPlayersLabel.size()) * kGlyph <= kMaxPlayersEntryX - kNumberEntryGlyph,
              "max players runs into its entry's left arrow");
static_assert(kMaxPlayersEntryX + (kirpich::kMaxPlayersPlaces + 1) * kNumberEntryGlyph <= kScreenWidth,
              "max players' right arrow runs off the screen");
static_assert(kModeValueX + static_cast<int>(std::max({kSeriesValue.size(), kKnockoutValue.size(),
                                                        kEndlessValue.size()})) * kGlyph <= kModeRightArrowX,
              "a room's mode runs into its right arrow");
static_assert(hostSetupRowAt(kLabelX, hostRowY(kirpich::HostSetupRow::MAX_PLAYERS, true), true) ==
                      kirpich::HostSetupRow::MAX_PLAYERS &&
                  hostSetupRowAt(kLabelX, hostPasswordFieldY(true), true) == kirpich::HostSetupRow::PASSWORD &&
                  hostSetupRowAt(kLabelX, kLastRowY, true) == kirpich::HostSetupRow::RULES &&
                  hostSetupRowAt(kLabelX, kLastRowY) == kirpich::HostSetupRow::RULES &&
                  hostSetupRowAt(kLabelX, hostRowY(kirpich::HostSetupRow::PORT, false)) == kirpich::HostSetupRow::PORT,
              "the mouse finds the setup screens' rows on their lines");
static_assert(gameRulesRowY(kirpich::GameRulesRow::MODE) + kGlyph <=
                  gameRulesRowY(kirpich::GameRulesRow::GAMES) - kNumberEntryArrowRise,
              "the room's mode and its arrows run into the games' up arrow");
static_assert(gamesEntry().y + kNumberEntryArrowRise + kGlyph <= kLastRowY,
              "the games' down arrow runs into start hosting");
static_assert(kLabelX + static_cast<int>(kGamesLabel.size()) * kGlyph <= kModeValueX - kNumberEntryGlyph,
              "games runs into its entry's left arrow");
static_assert(kModeValueX + (kirpich::kGamesPlaces + 1) * kNumberEntryGlyph <= kScreenWidth,
              "the games' right arrow runs off the screen");
static_assert(selectorAt(0).arrowZ == kArrowZ, "a selector's arrows stand at every connect arrow's depth");
static_assert(gameRulesRowAt(kLabelX, gameRulesRowY(kirpich::GameRulesRow::GAMES), true) ==
                      kirpich::GameRulesRow::GAMES &&
                  !gameRulesRowAt(kLabelX, gameRulesRowY(kirpich::GameRulesRow::GAMES), false),
              "the games row is found on Host Room's page alone");
static_assert(gameRulesRowAt(kLabelX, gameRulesRowY(kirpich::GameRulesRow::WINS), false) ==
                      kirpich::GameRulesRow::WINS &&
                  gameRulesRowAt(kLabelX, gameRulesRowY(kirpich::GameRulesRow::MODE), true) ==
                      kirpich::GameRulesRow::MODE &&
                  gameRulesRowAt(kLabelX, kLastRowY, false) == kirpich::GameRulesRow::START,
              "the mouse finds the Game Rules rows on their lines");
static_assert(kFoundRoomY + kGlyph <= kPasswordLabelY, "a found room's line runs into the password label");
static_assert(kLabelX + static_cast<int>(kGhostLabel.size()) * kGlyph <= kModeLeftArrowX,
              "the ghost label runs into its arrow");
static_assert(kOffValue.size() <= kPasswordValue.size() && kOnValue.size() <= kPasswordValue.size(),
              "a rule's value runs into its right arrow");
static_assert(kLastRowY + kGlyph + kRowMargin <= kStatusBottomY,
              "set game rules and start hosting run into the status line");
static_assert(kStatusTopY + kGlyph <= kOwnAddressLabelY, "the status runs into the address label");
static_assert(kOwnPasswordY + kGlyph <= kScreenHeight, "the host's password runs off the screen");
static_assert(kScreenHeadingY + kGlyph <= kNoticeTextY, "the heading runs into a notice");
static_assert(kNoticeTextY + (kNoticeMaxLines - 1) * kNoticeLineStep + kGlyph <= kCardY,
              "a notice runs into the card");
static_assert(kNoticeAddressLimit <= 2 * static_cast<std::size_t>(kNoticeWidth),
              "a notice's address takes more than two lines");
static_assert(kCardY + kCardHeight <= kNoticePressesY, "the card runs into the presses");
static_assert(kCardRecordY + kGlyph <= kCardY + kCardHeight - kCardBorder, "the card's record runs into its border");
static_assert(noticeAnswerAt(centeredX(kAcceptDenyWords) + 7 * kGlyph, kNoticePressesY) == true &&
                  noticeAnswerAt(centeredX(kAcceptDenyWords) + 10 * kGlyph, kNoticePressesY) == false,
              "the presses' halves do not part the two words");
static_assert(kCardX + kCardWidth <= kScreenWidth, "the card runs off the screen");
static_assert(kCardIconY + kirpich::kProfileIconSide <= kCardY + kCardHeight - kCardBorder,
              "the card's picture runs into its border");
static_assert(kCardTextX + static_cast<int>(kirpich::kUsernameLength) * kGlyph <= kCardValueEndX,
              "a full username runs out of the card");
static_assert(kCardTextX + static_cast<int>(kScoreWord.size()) * kGlyph <= kCardValueEndX - 10 * kGlyph,
              "the longest score, ten digits, runs into its label");
static_assert(kNoticePressesY + kGlyph <= kScreenHeight, "a notice's presses run off the screen");
static_assert(static_cast<int>(kAcceptDenyWords.size()) <= kNoticeWidth,
              "the presses run into the margins");

}  // namespace kirpich::render::connect
