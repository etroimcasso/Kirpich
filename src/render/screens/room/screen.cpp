#include "render/screens/room/screen.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "render/components/back_button.h"
#include "render/components/background_layer.h"
#include "render/components/backdrop.h"
#include "render/components/box_border.h"
#include "render/components/glyphs.h"
#include "render/components/notice_lines.h"
#include "render/components/player_card.h"
#include "render/components/sprite_layer.h"
#include "render/components/yes_no_question.h"
#include "render/screens/connect/room_lines.h"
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

    // A player's card in its border, by the role they take.
    void card(const LinkedProfile& profile, SerialRole role, const IconSheet& sheet) {
        add(PlayerCard("room-card", profile, role, sheet, kCardLayout, atlas_, ramp_));
        regions_ = BoxBorder("room-card", kCardX, kCardY, kCardWidth, kCardHeight, kCardBorder,
                             shadesOf(atlas_, ramp_)[0]);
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
                  const kirpich::GameRules& rules, std::span<const IconSheet> roomIcons) {
    const std::string countLine = std::string{connect::roomKindWord(room.kind)} + "  " +
                                  connect::roomCountLine(static_cast<int>(room.roster.size()), room.maxPlayers);
    p.centered(lobbyHeading(room), kScreenHeadingY);
    p.centered(countLine, kRoomCountLineY);
    p.centered(connect::roomRulesLine(rules), kRoomRulesLineY);
    p.add(Roster(room.roster, room.standing, ui.scroll, roomIcons, p.atlas(), p.ramp()));
    p.centered(!room.hosting         ? kLobbyJoinerPresses
               : room.matchPlaying ? kLobbyHostPlayingPresses
                                   : kLobbyHostPresses,
               kNoticePressesY);
}

// A room's end-of-match screen, by what the match came to for this copy.
void roomResultPicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room,
                       std::span<const IconSheet> roomIcons) {
    const std::optional<int> next = room.lastMatch ? room.lastMatch->next : std::nullopt;
    const LinkedProfile*     challenger = seatProfile(room, next);

    if (ui.played && !ui.won) {
        p.centered(kYouLost, kResultWordsY);
        p.lines(std::array{room.kind == kirpich::RoomKind::KNOCKOUT ? kEliminated : kBackOfTheQueue}, kFateWordsY,
                kFateWidth);
    } else {
        if (ui.played) {
            p.centered(kYouWon, kResultWordsY);
            if (challenger != nullptr) p.centered(kTheNextChallenger, kChallengerWordsY);
        } else if (room.lastMatch) {
            const LinkedProfile* winner = seatProfile(room, room.lastMatch->winner);
            const LinkedProfile* loser  = seatProfile(room, room.lastMatch->loser);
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

void updatesPicture(Picture& p, const kirpich::RoomState& room) {
    p.centered(kUpdatesHeading, kScreenHeadingY);
    int       y   = kUpdatesFirstY;
    const int end = kUpdatesFirstY + kUpdatesMaxLines * kResultLineStep;
    for (const LinkedProfile& gone : room.departures) {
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

void choicePicture(Picture& p, const kirpich::RoomScreenState& ui, const kirpich::RoomState& room, bool blinkOn) {
    p.centered(lobbyHeading(room), kScreenHeadingY);
    if (const LinkedProfile* winner = seatProfile(room, room.winner)) {
        const std::string_view verdict = room.kind == kirpich::RoomKind::KNOCKOUT ? kLastOneStanding
                                         : room.kind == kirpich::RoomKind::SERIES ? kWinsTheSeries
                                                                                  : kHasWon;
        const std::string line = std::string{nameOf(*winner)} + " " + std::string{verdict};
        p.lines(std::array{std::string_view{line}}, kResultWordsY, kFateWidth);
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
           state == GameState::ROOM_TIE_BREAK || state == GameState::ROOM_CHOICE;
}

Layers RoomScreen(const kirpich::RoomScreenState& ui, const kirpich::RoomState& room, GameState state,
                  const kirpich::GameRules& rules, SerialRole role, const std::optional<LinkedProfile>& other,
                  const IconSheet& otherIcon, std::span<const IconSheet> roomIcons, bool blinkOn,
                  const TileAtlas& atlas, std::uint8_t ramp) {
    if (ui.asking && (state == GameState::ROOM_LOBBY || state == GameState::ROOM_TIE_BREAK ||
                      state == GameState::ROOM_CHOICE)) {
        return {
            BackgroundLayer("room-backdrop", 0, Backdrop(atlas, ramp)),
            YesNoQuestion("room-question", lobbyHeading(room), room.hosting ? kCloseFirstLine : kLeaveFirstLine,
                          kTheRoomLine, ui.answerYes, blinkOn, atlas, ramp),
        };
    }
    Picture p(atlas, ramp);
    switch (state) {
        case GameState::ROOM_LOBBY:
            p.add(BackButton(ui.mouseHere, atlas, ramp));
            lobbyPicture(p, ui, room, rules, roomIcons);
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
            updatesPicture(p, room);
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
        default:
            break;
    }
    return {
        BackgroundLayer("room-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("room", kRoomContentZ, {p.take()}, LayerOptions{.regions = p.takeRegions()}),
    };
}

}  // namespace kirpich::render
