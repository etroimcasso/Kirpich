#include "render/screens/room/screen.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "render/components/back_button.h"
#include "render/components/background_layer.h"
#include "render/components/backdrop.h"
#include "render/components/box_border.h"
#include "render/components/glyphs.h"
#include "render/components/arrow.h"
#include "render/components/notice_lines.h"
#include "render/components/page_arrows.h"
#include "render/components/player_card.h"
#include "render/components/sprite_layer.h"
#include "render/components/yes_no_question.h"
#include "render/screens/connect/connection_info.h"
#include "render/screens/connect/room_lines.h"
#include "render/screens/room/card_list.h"
#include "render/screens/room/layout.h"
#include "render/screens/room/roster.h"

namespace kirpich::render {

using namespace room;

namespace {

using kirpich::GameState;
using kirpich::LinkedProfile;
using kirpich::SerialRole;

// Draws the parts of one picture into one run of sprites, and the bars around a card into one run of regions.
class Picture {
public:
    Picture(const TileAtlas& atlas, std::uint8_t ramp) : atlas_(atlas), ramp_(ramp) {}

    void add(const Sprites& part) { out_.insert(out_.end(), part.begin(), part.end()); }

    void centered(std::string_view text, int y) { add(Glyphs(text, centeredX(text), y, kGlyph, atlas_, ramp_)); }

    // Centered lines of at most `width` characters, `kResultLineStep` apart from `y`, a passage starting a line
    // of its own.
    void lines(std::span<const std::string_view> passages, int y, int width) {
        add(NoticeLines(passages, y, kResultLineStep, width, 0, atlas_, ramp_));
    }

    void addRegions(const Regions& part) { regions_.insert(regions_.end(), part.begin(), part.end()); }

    // A player's card in its border, by the role they take.
    void card(const LinkedProfile& profile, SerialRole role, const IconSheet& sheet) {
        cardAt("room-card", profile, role, sheet, kCardY);
    }

    // The same, keyed from `keyStem`, its box's top at `top`.
    void cardAt(std::string_view keyStem, const LinkedProfile& profile, SerialRole role, const IconSheet& sheet,
                int top) {
        add(PlayerCard(keyStem, profile, role, sheet, menuCardLayout(top), atlas_, ramp_));
        addRegions(BoxBorder(keyStem, kCardX, static_cast<float>(top), kCardWidth, kCardHeight, kCardBorder,
                             shadesOf(atlas_, ramp_)[0]));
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

std::string_view nameOf(const LinkedProfile& profile) {
    return profile.name ? kirpich::usernameText(*profile.name) : kirpich::kUnnamedPlayer;
}

const IconSheet& sheetFor(std::span<const IconSheet> sheets, int seat) {
    static const IconSheet kNone{};
    return seat >= 0 && seat < static_cast<int>(sheets.size()) ? sheets[static_cast<std::size_t>(seat)] : kNone;
}

// The profile in seat `seat` of `room`, or nothing for a seat it does not hold.
const LinkedProfile* seatProfile(const kirpich::RoomState& room, std::optional<int> seat) {
    if (!seat || *seat < 0 || *seat >= static_cast<int>(room.roster.size())) {
        return nullptr;
    }
    return &room.roster[static_cast<std::size_t>(*seat)];
}

// The heading of the lobby, the tie-breaker screen and the choice screen: the host's `hosting room`, a joiner's
// `room`. The question to leave stands under it too.
std::string_view lobbyHeading(const kirpich::RoomState& room) {
    return room.hosting ? kHostingRoomHeading : kRoomHeading;
}

void lobbyPicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room,
                  const kirpich::GameRules& rules, std::span<const IconSheet> roomIcons,
                  const RoomConnection& connection) {
    const std::string countLine = std::string{connect::roomKindWord(room.kind)} + "  " +
                                  connect::roomCountLine(static_cast<int>(room.roster.size()), room.maxPlayers);
    p.centered(lobbyHeading(room), kScreenHeadingY);
    if (room.hosting && ui.connectionShown) {
        // The page above the roster: where the room can be reached, as Host Game's waiting screen shows it, and
        // the page arrow back down to the roster.
        p.add(ConnectionInfo(connection.address, connection.port, connection.password, p.atlas(), p.ramp()));
        p.add(Arrow("room-page-down", kPageArrowX, kConnectionDownArrowY, ArrowDirection::DOWN, kPageArrowZ,
                    p.atlas(), p.ramp()));
    } else {
        p.centered(countLine, kRoomCountLineY);
        p.centered(connect::roomRulesLine(rules), kRoomRulesLineY);
        p.add(Roster(room.roster, room.standing, ui.scroll, roomIcons, p.atlas(), p.ramp()));
        if (room.hosting) {
            p.add(PageArrows("room-page", /*up=*/true, /*down=*/false, p.atlas(), p.ramp()));
        }
    }
    p.centered(!room.hosting         ? kLobbyJoinerPresses
               : room.matchPlaying ? kLobbyHostPlayingPresses
                                   : kLobbyHostPresses,
               kNoticePressesY);
}

// A room's end-of-match screen, by what the match came to for this copy.
void roomResultPicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room,
                       std::span<const IconSheet> roomIcons) {
    const std::optional<kirpich::MatchEnd>& end  = room.lastMatch ? room.lastMatch : ui.shownMatch;
    const std::optional<int>               next = end ? end->next : std::nullopt;
    const LinkedProfile*     challenger = seatProfile(room, next);

    if (ui.played && !ui.won) {
        p.centered(kYouLost, kResultWordsY);
        p.lines(std::array{room.kind == kirpich::RoomKind::KNOCKOUT ? kEliminated : kBackOfTheQueue}, kFateWordsY,
                kFateWidth);
    } else {
        if (ui.played) {
            p.centered(kYouWon, kResultWordsY);
            if (challenger != nullptr) p.centered(kTheNextChallenger, kChallengerWordsY);
        } else if (end) {
            const LinkedProfile* winner = seatProfile(room, end->winner);
            const LinkedProfile* loser  = seatProfile(room, end->loser);
            const std::string    who =
                winner == nullptr ? std::string{}
                : loser == nullptr
                    ? std::string{nameOf(*winner)} + " " + std::string{kHasWon}
                    : std::string{nameOf(*winner)} + " " + std::string{kHasDefeated} + " " +
                          std::string{nameOf(*loser)} + "!";
            p.lines(std::array{std::string_view{who}}, kResultWordsY, kFateWidth);
            if (challenger != nullptr) p.centered(kNextChallenger, kChallengerWordsY);
        }
        if (challenger != nullptr) {
            p.card(*challenger, SerialRole::SLAVE, sheetFor(roomIcons, *next));
        }
    }
    // While the match has brought the room to its tie-breaker or its end, the next match starts from there.
    if (room.hosting && room.canStart && room.phase == kirpich::RoomPhase::PLAYING) {
        p.centered(kStartNextMatch, kNoticePressesY);
    }
}

// A Host Game's end-of-match screen: the same opponent is the next challenger.
void hostGameResultPicture(Picture& p, const kirpich::RoomScreenState& ui, SerialRole role,
                           const std::optional<LinkedProfile>& other, const IconSheet& otherIcon) {
    p.centered(ui.won ? kYouWon : kYouLost, kResultWordsY);
    p.centered(kTheNextChallenger, kChallengerWordsY);
    if (other) {
        p.card(*other, role == SerialRole::MASTER ? SerialRole::SLAVE : SerialRole::MASTER, otherIcon);
    }
    if (role == SerialRole::MASTER) {
        p.centered(kPushStart, kNoticePressesY);
    }
}

void updatesPicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room) {
    p.centered(kUpdatesHeading, kScreenHeadingY);
    const std::vector<LinkedProfile>& departures = room.departures.empty() ? ui.shownDepartures : room.departures;
    int       y   = kUpdatesFirstY;
    const int end = kUpdatesFirstY + kUpdatesMaxLines * kResultLineStep;
    for (const LinkedProfile& gone : departures) {
        const std::string                   passage = std::string{nameOf(gone)} + " " + std::string{kHasLeftTheRoom};
        const std::array<std::string_view, 1> one{passage};
        const int lines = noticeLineCount(one, kUpdatesWidth);
        if (y + lines * kResultLineStep > end) {
            break;
        }
        p.lines(one, y, kUpdatesWidth);
        y += (lines + 1) * kResultLineStep;
    }
}

void tieBreakPicture(Picture& p, const kirpich::RoomState& room, std::span<const IconSheet> roomIcons) {
    p.centered(lobbyHeading(room), kScreenHeadingY);
    p.centered(kSeriesIsTied, kTieWordsY);
    p.centered(kTieBreaker, kTieBreakerWordsY);
    p.add(TieBreakRows(room.roster, room.standings, roomIcons, p.atlas(), p.ramp()));
    if (room.hosting) {
        p.centered(kTieBreakHostPresses, kNoticePressesY);
    }
}

// The Room menu's cards: the lobby's heading and count line, two of the seats' cards with the cursor's corners and
// the standing winner's mark, and the presses - a member's, or the host's, whose Start opens its menu while that
// offers a row, and otherwise B alone.
void menuCardsPicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room,
                      std::span<const IconSheet> roomIcons, bool blinkOn) {
    const std::string countLine = std::string{connect::roomKindWord(room.kind)} + "  " +
                                  connect::roomCountLine(static_cast<int>(room.roster.size()), room.maxPlayers);
    p.centered(lobbyHeading(room), kScreenHeadingY);
    p.centered(countLine, kRoomCountLineY);
    CardListPicture cards = CardList(room, ui.menu.first, ui.menu.cursor, roomIcons, blinkOn, p.atlas(), p.ramp());
    p.add(cards.sprites);
    p.addRegions(cards.regions);
    const std::string_view presses = !room.hosting                                      ? kMenuPresses
                                     : kirpich::hostMenuRowCount(room, ui.menu) > 0 ? kMenuHostPresses
                                                                                    : kBackPress;
    p.centered(presses, kNoticePressesY);
}

// A row of one of the host's two menus, and the cursor before it while it is the cursor's and the blink is on.
void menuRow(Picture& p, std::string_view label, int y, bool cursorHere, bool blinkOn) {
    p.add(Glyphs(label, connect::kLabelX, y, kGlyph, p.atlas(), p.ramp()));
    if (cursorHere && blinkOn) {
        p.add(Glyphs(connect::kCursor, connect::kCursorX, y, kGlyph, p.atlas(), p.ramp()));
    }
}

// The card menu: the card of the seat the cursor is on, then `view profile` and, while the menu offers it
// (cardMenuOffersRemove), `remove player`.
void cardMenuPicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room,
                     std::span<const IconSheet> roomIcons, bool blinkOn) {
    p.centered(lobbyHeading(room), kScreenHeadingY);
    const int seat = ui.menu.cursor;
    if (const LinkedProfile* profile = seatProfile(room, seat)) {
        p.cardAt("room-menu-card", *profile, seat == 0 ? SerialRole::MASTER : SerialRole::SLAVE,
                 sheetFor(roomIcons, seat), kCardMenuCardY);
    }
    const bool onRemove = ui.menu.cardRow == kirpich::RoomCardMenuRow::REMOVE_PLAYER;
    menuRow(p, kViewProfile, menuRowY(kCardMenuFirstRowY, 0), !onRemove, blinkOn);
    if (kirpich::cardMenuOffersRemove(room, ui.menu, seat)) {
        menuRow(p, kRemovePlayer, menuRowY(kCardMenuFirstRowY, 1), onRemove, blinkOn);
    }
    p.centered(kBackPress, kNoticePressesY);
}

// The host's menu: the rows it offers, top to bottom - `end game` while the room can end, reading
// `cancel end game` while the match being played is marked the last, then `close room` but over the host's own
// round.
void hostMenuPicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room, bool blinkOn) {
    using kirpich::RoomHostMenuRow;
    p.centered(lobbyHeading(room), kScreenHeadingY);
    const int cursorRow = kirpich::hostMenuRowIndex(room, ui.menu.hostRow);
    if (kirpich::hostMenuOffersEnd(room)) {
        const int endRow = kirpich::hostMenuRowIndex(room, RoomHostMenuRow::END_GAME);
        menuRow(p, room.lastGame ? kCancelEndGame : kEndGame, menuRowY(kHostMenuFirstRowY, endRow), cursorRow == endRow,
                blinkOn);
    }
    if (kirpich::hostMenuOffersClose(ui.menu)) {
        const int closeRow = kirpich::hostMenuRowIndex(room, RoomHostMenuRow::CLOSE_ROOM);
        menuRow(p, kCloseRoom, menuRowY(kHostMenuFirstRowY, closeRow), cursorRow == closeRow, blinkOn);
    }
    p.centered(kBackPress, kNoticePressesY);
}

// The two lines of the question the Room menu is asking.
std::pair<std::string, std::string> menuQuestionLines(const kirpich::RoomScreenState& ui,
                                                      const kirpich::RoomState& room) {
    switch (ui.menu.ask) {
        case kirpich::RoomMenuAsk::REMOVE: {
            const LinkedProfile* profile = seatProfile(room, ui.menu.cursor);
            const std::string_view name  = profile != nullptr ? nameOf(*profile) : kirpich::kUnnamedPlayer;
            return {std::string{kRemoveFirstWord} + " " + std::string{name}, std::string{kFromTheRoomLine}};
        }
        case kirpich::RoomMenuAsk::END: {
            if (room.matchPlaying) {
                return {std::string{kEndTheGameAfterLine}, std::string{kAfterThisMatchLine}};
            }
            const LinkedProfile* winner = seatProfile(room, room.standing);
            const std::string_view name = winner != nullptr ? nameOf(*winner) : kirpich::kUnnamedPlayer;
            return {std::string{kEndTheGameLine}, std::string{name} + " " + std::string{kHasWonLine}};
        }
        case kirpich::RoomMenuAsk::CLOSE:
            return {std::string{kCloseFirstLine}, std::string{kTheRoomLine}};
    }
    return {};
}

void choicePicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room, bool blinkOn) {
    p.centered(lobbyHeading(room), kScreenHeadingY);
    if (const LinkedProfile* winner = seatProfile(room, room.winner)) {
        const std::string_view verdict = room.kind == kirpich::RoomKind::KNOCKOUT ? kLastOneStanding
                                         : room.kind == kirpich::RoomKind::SERIES ? kWinsTheSeries
                                                                                  : kHasWon;
        const std::string line = std::string{nameOf(*winner)} + " " + std::string{verdict};
        if (room.kind == kirpich::RoomKind::ENDLESS) {
            p.lines(std::array{kHostEndedEarly, std::string_view{line}}, kResultWordsY, kFateWidth);
        } else {
            p.lines(std::array{std::string_view{line}}, kResultWordsY, kFateWidth);
        }
    }
    if (!room.hosting) {
        p.centered(kWaitingForTheHost, kChoiceFirstRowY);
        return;
    }
    p.add(Glyphs(kPlayAgain, connect::kLabelX, choiceRowY(false), kGlyph, p.atlas(), p.ramp()));
    p.add(Glyphs(kCloseRoom, connect::kLabelX, choiceRowY(true), kGlyph, p.atlas(), p.ramp()));
    if (blinkOn) {
        p.add(Glyphs(connect::kCursor, connect::kCursorX, choiceRowY(ui.chooseClose), kGlyph, p.atlas(), p.ramp()));
    }
}

}  // namespace

bool roomScreenShown(GameState state) noexcept {
    return state == GameState::ROOM_LOBBY || state == GameState::ROOM_RESULT || state == GameState::ROOM_UPDATES ||
           state == GameState::ROOM_TIE_BREAK || state == GameState::ROOM_CHOICE || state == GameState::ROOM_MENU;
}

Layers RoomScreen(const kirpich::RoomScreenState& ui, const kirpich::RoomState& room, GameState state,
                  const kirpich::GameRules& rules, SerialRole role, const std::optional<LinkedProfile>& other,
                  const IconSheet& otherIcon, std::span<const IconSheet> roomIcons, bool blinkOn,
                  const TileAtlas& atlas, std::uint8_t ramp, const RoomConnection& connection) {
    if (ui.asking && (state == GameState::ROOM_LOBBY || state == GameState::ROOM_TIE_BREAK ||
                      state == GameState::ROOM_CHOICE)) {
        return {
            BackgroundLayer("room-backdrop", 0, Backdrop(atlas, ramp)),
            YesNoQuestion("room-question", lobbyHeading(room), room.hosting ? kCloseFirstLine : kLeaveFirstLine,
                          kTheRoomLine, ui.answerYes, blinkOn, atlas, ramp),
        };
    }
    if (ui.asking && state == GameState::ROOM_MENU) {
        const auto [first, second] = menuQuestionLines(ui, room);
        return {
            BackgroundLayer("room-backdrop", 0, Backdrop(atlas, ramp)),
            YesNoQuestion("room-question", lobbyHeading(room), first, second, ui.answerYes, blinkOn, atlas, ramp),
        };
    }
    Picture p(atlas, ramp);
    switch (state) {
        case GameState::ROOM_LOBBY:
            p.add(BackButton(ui.mouseHere, atlas, ramp));
            lobbyPicture(p, ui, room, rules, roomIcons, connection);
            break;
        case GameState::ROOM_RESULT:
            if (room.inRoom) {
                p.add(BackButton(ui.mouseHere, atlas, ramp));
                roomResultPicture(p, ui, room, roomIcons);
            } else {
                hostGameResultPicture(p, ui, role, other, otherIcon);
            }
            break;
        case GameState::ROOM_UPDATES:
            p.add(BackButton(ui.mouseHere, atlas, ramp));
            updatesPicture(p, ui, room);
            break;
        case GameState::ROOM_TIE_BREAK:
            p.add(BackButton(ui.mouseHere, atlas, ramp));
            tieBreakPicture(p, room, roomIcons);
            break;
        case GameState::ROOM_CHOICE:
            // The host's ways out are its two rows; a joiner's back arrow asks to leave, as the lobby's does.
            if (!room.hosting) p.add(BackButton(ui.mouseHere, atlas, ramp));
            choicePicture(p, ui, room, blinkOn);
            break;
        case GameState::ROOM_MENU:
            p.add(BackButton(ui.mouseHere, atlas, ramp));
            switch (ui.menu.view) {
                case kirpich::RoomMenuView::CARDS:     menuCardsPicture(p, ui, room, roomIcons, blinkOn); break;
                case kirpich::RoomMenuView::CARD_MENU: cardMenuPicture(p, ui, room, roomIcons, blinkOn); break;
                case kirpich::RoomMenuView::HOST_MENU: hostMenuPicture(p, ui, room, blinkOn); break;
            }
            break;
        default:
            break;
    }
    return {
        BackgroundLayer("room-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("room", kRoomContentZ, {p.take()}, LayerOptions{.regions = p.takeRegions()}),
    };
}

}  // namespace kirpich::render
