#include "render/screens/room/room_screens.h"

#include <algorithm>
#include <cstddef>
#include <optional>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>

#include "data/sfx.h"  // SquareSfxId
#include "render/screens/connect/connect.h"
#include "render/screens/profile/profile.h"  // openProfileOf
#include "render/screens/room/layout.h"
#include "render/screens/room/roster.h"  // rosterScrollLimit
#include "retropp/input.h"               // actionId
#include "systems/back_button.h"
#include "systems/field_row.h"  // showRowCursor
#include "systems/game_state_dispatcher.h"
#include "systems/link_discovery.h"  // kAnnounceEveryTicks
#include "systems/link_notice.h"     // returnProtocolToBoot
#include "systems/profile_figures.h"  // countMatch
#include "systems/serial_link.h"     // startHandshake
#include "systems/settings_screen.h"  // blinkScreenCursor, kScreenBlinkFrames, openSettings
#include "systems/spectate.h"         // watchedMatchShown
#include "systems/title_screens.h"    // launchMultiplayer
#include "systems/yes_no_question.h"

namespace kirpich::systems {

namespace {

namespace layout = render::room;

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

// Onto another of the room's screens: the cursor shown and the blink armed, with the screen-change cue.
void moveTo(GameContext& game, GameState state) {
    game.roomScreen.asking     = false;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = state;
    cue(game, SquareSfxId::CHANGE_SCREEN);
}

// What every screen does first each frame. A copy in a room offers the SLAVE code to whoever clocks it, as a
// copy on a connect screen does, so the next match's master finds its answer staged - except under the Room menu
// over the host's own paused round, where the round's exchange owns the staged byte. The last match's end and its
// departures are kept as the room holds them, so the end-of-match screen and Room Updates still show them once the
// next match's start has emptied the room's.
void beginFrame(GameContext& game) {
    RoomScreenState& ui = game.roomScreen;
    blinkScreenCursor(game);
    ++ui.tick;
    ui.mouseHere = mouseHereNow(ui.mouseHere, game.joypad.pointer);
    if (game.room.inRoom && !(game.flow.gameState == GameState::ROOM_MENU && menuOverOwnRound(ui.menu))) {
        game.link.staged = static_cast<std::uint8_t>(SerialRole::SLAVE);
    }
    if (game.room.lastMatch) {
        ui.shownMatch = game.room.lastMatch;
    }
    if (!game.room.departures.empty()) {
        ui.shownDepartures = game.room.departures;
    }
}

// A left click on the presses' line, and which half: true for the left.
std::optional<bool> clickedPresses(const GameContext& game) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen || !mouse.clicked) {
        return std::nullopt;
    }
    return layout::noticeAnswerAt(mouse.cursor.x, mouse.cursor.y);
}

// ── A match the host has started ──────────────────────────────────────────────────────────────────

// Take up the match the host has told this copy is starting. A copy that does not play it stays where it is,
// and goes to watch the match once there is something of it to show (followWatchedMatch). A copy that plays it
// names its opponent, and then the master clocks the handshake and the slave waits for the clock; once the
// answer elects this copy the role the host gave it, the copy goes to the music screen. An answer that elects
// nothing - the wait ran out - has the master clock again. Returns whether the match took the frame.
bool followMatchStart(GameContext& game) {
    RoomState&       room = game.room;
    RoomScreenState& ui   = game.roomScreen;
    if (!room.matchStart) {
        return false;
    }
    const RoomMatchStart start = *room.matchStart;
    if (!start.opponentSeat) {
        room.matchStart.reset();
        return false;
    }

    if (!ui.matchTaken) {
        ui.matchTaken       = true;
        ui.handshakeClocked = false;
        // The host's transport names the host's own opponent; a joiner reads its opponent from the roster.
        const auto seat = static_cast<std::size_t>(*start.opponentSeat);
        if (!room.hosting && seat < room.roster.size()) {
            game.link.opponentProfile     = room.roster[seat];
            game.link.opponentIconPending = room.roster[seat].iconEdited;
        }
    }

    MultiplayerState& multiplayer = game.multiplayer;
    if (start.clocks && !ui.handshakeClocked) {
        multiplayer.role              = SerialRole{};
        multiplayer.transferCompleted = 0;
        startHandshake(game);
        ui.handshakeClocked = true;
        return true;
    }
    if (multiplayer.transferCompleted == 0) {
        return true;
    }
    const SerialRole role = start.clocks ? SerialRole::MASTER : SerialRole::SLAVE;
    if (multiplayer.role == role) {
        room.matchStart.reset();
        ui.matchTaken       = false;
        ui.handshakeClocked = false;
        ui.asking           = false;
        launchMultiplayer(game);
        return true;
    }
    multiplayer.transferCompleted = 0;
    ui.handshakeClocked           = false;
    return true;
}

// A copy watching the match goes to the watched match once its round, or its winner's victory screen, has
// reached it - the music and height screens are not shown - unless it is asking whether to leave, which it
// answers first. Returns whether it took the frame.
bool followWatchedMatch(GameContext& game) {
    if (game.flow.gameState == GameState::SPECTATING || game.roomScreen.asking ||
        !watchedMatchShown(game.room)) {
        return false;
    }
    moveTo(game, GameState::SPECTATING);
    return true;
}

// The room's host starts the next match. Nothing happens when none can start.
void startNextMatch(const RoomWiring& wiring) {
    if (wiring.startMatch) (void)wiring.startMatch();
}

// A joiner is asking to come in: the host's approval screen, over the screen this copy is on.
bool raisedApproval(GameContext& game) {
    if (!game.room.hosting || !game.connect.joinerKnocking) {
        return false;
    }
    raiseHostApproval(game, game.flow.gameState);
    return true;
}

// ── The room's tie-breaker and its end ───────────────────────────────────────────────────────────

// The screen the room's mode puts a copy on once it has stopped playing: the tie-breaker's while its Series is
// tied, the choice's once it is over.
GameState roomEndScreen(const RoomState& room) {
    return room.phase == RoomPhase::TIE_BREAK ? GameState::ROOM_TIE_BREAK : GameState::ROOM_CHOICE;
}

// On to the tie-breaker or the room's end, the choice's cursor on `play again`.
void toRoomEnd(GameContext& game) {
    game.roomScreen.endShown    = true;
    game.roomScreen.chooseClose = false;
    moveTo(game, roomEndScreen(game.room));
}

// The tie-breaker screen and the choice screen follow the room: once the host has played again it is playing,
// and every copy goes to the lobby, the roster from its front; a tie a departure has settled is over, and the
// tie-breaker screen gives way to the choice. Returns whether it took the frame.
bool followRoomPhase(GameContext& game) {
    if (game.room.phase == RoomPhase::PLAYING) {
        game.roomScreen.scroll   = 0;
        game.roomScreen.endShown = false;
        moveTo(game, GameState::ROOM_LOBBY);
        return true;
    }
    if (roomEndScreen(game.room) != game.flow.gameState) {
        toRoomEnd(game);
        return true;
    }
    return false;
}

// ── The lobby ─────────────────────────────────────────────────────────────────────────────────────

// Scroll the roster a row; beyond either end it stays, and says nothing.
void scrollRoster(GameContext& game, int delta) {
    RoomScreenState& ui   = game.roomScreen;
    const int        next = ui.scroll + delta;
    if (next < 0 || next > render::rosterScrollLimit(static_cast<int>(game.room.roster.size()))) {
        return;
    }
    ui.scroll = static_cast<std::uint8_t>(next);
    cue(game, SquareSfxId::TINK);
}

// The host's lobby has a page above its roster, where the room can be reached: onto it, or back to the roster, with
// TINK.
void showConnection(GameContext& game, bool shown) {
    game.roomScreen.connectionShown = shown;
    cue(game, SquareSfxId::TINK);
}

// Up and Down on the lobby: the roster a row. On the host's, Up from the roster's top goes to the page above it,
// and Down there comes back; the page above does not scroll.
void stepLobby(GameContext& game, int delta) {
    const RoomScreenState& ui = game.roomScreen;
    if (game.room.hosting && ui.connectionShown) {
        if (delta > 0) showConnection(game, false);
        return;
    }
    if (game.room.hosting && delta < 0 && ui.scroll == 0) {
        showConnection(game, true);
        return;
    }
    scrollRoster(game, delta);
}

// Every way out of the lobby, the tie-breaker screen and a joiner's choice screen asks first: the shared
// question, opening on "no".
void askToLeave(GameContext& game) {
    game.roomScreen.asking = true;
    openYesNoQuestion(game, game.roomScreen.answerYes);
}

// The way out of a room's screen, once the question has had its "yes": the host stops hosting and returns to the Game
// Rules page; a joiner hangs up and returns to the screen it dialed from. The room is forgotten either way.
void leaveLobby(GameContext& game, const ConnectWiring& connect) {
    if (game.room.hosting) {
        stopHostingToGameRules(game, connect);
    } else {
        hangUpOnHost(game, connect);
    }
    game.room.reset();
    game.roomScreen.reset();
}

// A seated player who watched the match is brought to the end-of-match screen once the host says it ended.
void toResultAsWatcher(GameContext& game) {
    RoomScreenState& ui = game.roomScreen;
    ui.played           = false;
    ui.won              = false;
    ui.reportOwed       = false;
    ui.resultShown      = true;
    ui.endShown         = false;
    ui.updatesShown     = !game.room.departures.empty();
    moveTo(game, ui.updatesShown ? GameState::ROOM_UPDATES : GameState::ROOM_RESULT);
}

// What a match's end owes on whichever of its two screens comes up first. The protocol returns to boot before
// the frame stages anything; the report goes to the host after.
void resetOwedProtocol(GameContext& game) {
    RoomScreenState& ui = game.roomScreen;
    if (ui.protocolResetOwed) {
        ui.protocolResetOwed = false;
        returnProtocolToBoot(game);
        game.multiplayer.isMultiplayer = true;
    }
}

void reportOwedResult(GameContext& game, const RoomWiring& wiring) {
    RoomScreenState& ui = game.roomScreen;
    if (ui.reportOwed) {
        ui.reportOwed = false;
        if (wiring.report) wiring.report(ui.won);
    }
}

// The mouse on the lobby. Returns whether one of its buttons was the frame's.
bool lobbyPointerFrame(GameContext& game, const RoomWiring& room) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    if (mouseGoesBack(mouse)) {
        askToLeave(game);
        return true;
    }
    if (!mouse.clicked) {
        return false;
    }
    // On the host's lobby a click on the page arrow above the heading goes to the page above, and one on the page
    // above's down arrow comes back; the roster's scroll arrows act only where the roster is shown.
    if (game.room.hosting) {
        const std::optional<bool> page = layout::pageArrowAt(mouse.cursor.x, mouse.cursor.y);
        if (page && *page == game.roomScreen.connectionShown) {
            showConnection(game, !*page);
            return true;
        }
    }
    if (const std::optional<bool> down = layout::scrollArrowAt(mouse.cursor.x, mouse.cursor.y);
        down && !game.roomScreen.connectionShown) {
        scrollRoster(game, *down ? +1 : -1);
        return true;
    }
    if (const std::optional<bool> left = clickedPresses(game)) {
        if (game.room.hosting && !game.room.matchPlaying && *left) {
            startNextMatch(room);
        } else {
            askToLeave(game);
        }
        return true;
    }
    return false;
}

// The question's frame: "yes" leaves the room; "no" and B return to the screen as it was.
void leaveQuestionFrame(GameContext& game, const ConnectWiring& connect) {
    RoomScreenState&     ui     = game.roomScreen;
    const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES) {
        leaveLobby(game, connect);
        return;
    }
    ui.asking = false;
    closeYesNoQuestion(game, ui.answerYes);
}

// Whether this frame's presses move on from the end-of-match screen while the room is at its tie-breaker or its
// end: A, Start, B, a click anywhere, the right button or the back arrow.
bool movesOnToRoomEnd(const GameContext& game) {
    const PointerState& mouse = game.joypad.pointer;
    return pressed(game, Action::Confirm) || pressed(game, Action::Start) || pressed(game, Action::Back) ||
           mouseGoesBack(mouse) || (mouse.onScreen && mouse.clicked);
}

// The host's choice once its Series or Knockout is over: play again, or close the room - every player hung up on,
// and the host back on the Game Rules page with the room forgotten.
void choose(GameContext& game, const RoomWiring& wiring, bool close) {
    if (!close) {
        if (wiring.restart) wiring.restart();
        return;
    }
    if (wiring.closeRoom) wiring.closeRoom();
    game.room.reset();
    game.roomScreen.reset();
}

// The mouse on the host's choice screen: moving onto a row puts the cursor there, and a click on one takes it.
// Returns whether the mouse took the frame.
bool choicePointerFrame(GameContext& game, const RoomWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen || !(mouse.moved || mouse.clicked)) {
        return false;
    }
    const std::optional<bool> over = layout::choiceRowAt(mouse.cursor.x, mouse.cursor.y);
    if (!over) {
        return false;
    }
    if (*over != game.roomScreen.chooseClose) {
        game.roomScreen.chooseClose = *over;
        showRowCursor(game);
    }
    if (mouse.clicked) {
        choose(game, wiring, *over);
        return true;
    }
    return false;
}

// ── The end-of-match screen ───────────────────────────────────────────────────────────────────────

// A Host Game's next match: both copies start it on the height screen, the tallies cleared.
void nextHostGameMatch(GameContext& game) {
    game.multiplayer.subsequentRound = false;
    game.flow.gameState              = GameState::INIT_2P_DIFFICULTY;
}

// A Host Game's end-of-match screen: the master's Start, or a click on its presses, leaves and sends the start
// code as it goes; the slave leaves when it reads the start code.
void hostGameResult(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;
    if (multiplayer.role == SerialRole::MASTER) {
        if (pressed(game, Action::Start) || clickedPresses(game)) {
            multiplayer.tx          = kSerialStartGame;
            multiplayer.sendPending = kSerialStartGame;
            nextHostGameMatch(game);
        }
        return;
    }
    if (multiplayer.rx == kSerialStartGame) {
        nextHostGameMatch(game);
    }
}

// ── The Room menu ─────────────────────────────────────────────────────────────────────────────────

// Onto another of the menu's views, its cursor shown, with the screen-change cue.
void showMenuView(GameContext& game, RoomMenuView view) {
    game.roomScreen.menu.view = view;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    cue(game, SquareSfxId::CHANGE_SCREEN);
}

// Out of the menu, to the screen it was opened from.
void leaveRoomMenu(GameContext& game) {
    const GameState back  = game.roomScreen.menu.returnTo;
    game.roomScreen.menu  = RoomMenuState{};
    moveTo(game, back);
}

// B, the back arrow and the right button: from the card menu or the host's menu, the cards; from the cards, out.
void menuBack(GameContext& game) {
    if (game.roomScreen.menu.view == RoomMenuView::CARDS) {
        leaveRoomMenu(game);
    } else {
        showMenuView(game, RoomMenuView::CARDS);
    }
}

// The menu kept within the room as it stands: the cursor on a seat the roster holds and its card shown; once a
// player has left - every seat behind theirs moved up, so a seat no longer names whom it named - the card menu and
// a question about removing a player give way to the cards; the host's cursor on a row its menu offers, and its
// menu given way to the cards while it offers none.
void keepMenuInRoom(GameContext& game) {
    RoomMenuState&  menu  = game.roomScreen.menu;
    const int       seats = static_cast<int>(game.room.roster.size());
    const int       last  = std::max(0, seats - 1);
    if (seats < menu.seats) {
        if (game.roomScreen.asking && menu.ask == RoomMenuAsk::REMOVE) {
            game.roomScreen.asking = false;
            closeYesNoQuestion(game, game.roomScreen.answerYes);
        }
        if (menu.view == RoomMenuView::CARD_MENU) menu.view = RoomMenuView::CARDS;
    }
    menu.seats = static_cast<std::uint8_t>(seats);
    if (menu.cursor > last) {
        menu.cursor = static_cast<std::uint8_t>(last);
    }
    const int lastFirst = std::max(0, seats - layout::kMenuCards);
    const int lowFirst  = std::max(0, menu.cursor - layout::kMenuCards + 1);
    const int highFirst = std::min<int>(menu.cursor, lastFirst);
    menu.first          = static_cast<std::uint8_t>(std::clamp<int>(menu.first, lowFirst, highFirst));
    if (!cardMenuOffersRemove(game.room, menu, menu.cursor)) menu.cardRow = RoomCardMenuRow::VIEW_PROFILE;
    const int hostRows = hostMenuRowCount(game.room, menu);
    if (hostMenuRowIndex(game.room, menu.hostRow) >= hostRows) menu.hostRow = hostMenuRowAt(game.room, 0);
    if (menu.view == RoomMenuView::HOST_MENU && hostRows == 0) menu.view = RoomMenuView::CARDS;
}

// Up and Down on the cards: the cursor a card, with TINK, the cards following so the cursor's is shown; beyond
// either end it stays, and says nothing.
void stepCardCursor(GameContext& game, int delta) {
    RoomMenuState& menu = game.roomScreen.menu;
    const int      next = menu.cursor + delta;
    if (next < 0 || next >= static_cast<int>(game.room.roster.size())) {
        return;
    }
    menu.cursor = static_cast<std::uint8_t>(next);
    if (next < menu.first) menu.first = static_cast<std::uint8_t>(next);
    if (next >= menu.first + layout::kMenuCards) {
        menu.first = static_cast<std::uint8_t>(next - layout::kMenuCards + 1);
    }
    showRowCursor(game);
    cue(game, SquareSfxId::TINK);
}

// A click on a scroll arrow: the cards a card on, the cursor kept on a card that is shown.
void scrollCards(GameContext& game, int delta) {
    RoomMenuState& menu = game.roomScreen.menu;
    const int      next = menu.first + delta;
    if (next < 0 || next > std::max(0, static_cast<int>(game.room.roster.size()) - layout::kMenuCards)) {
        return;
    }
    menu.first  = static_cast<std::uint8_t>(next);
    menu.cursor = static_cast<std::uint8_t>(
        std::clamp<int>(menu.cursor, next, next + layout::kMenuCards - 1));
    cue(game, SquareSfxId::TINK);
}

// A or a click on a card: on the host, that card's menu; on a member, that player's profile.
void chooseCard(GameContext& game) {
    RoomMenuState& menu = game.roomScreen.menu;
    if (menu.cursor >= game.room.roster.size()) {
        return;
    }
    if (!game.room.hosting) {
        openProfileOf(game, menu.cursor);
        return;
    }
    menu.cardRow = RoomCardMenuRow::VIEW_PROFILE;
    showMenuView(game, RoomMenuView::CARD_MENU);
}

// The host's Start on the cards: its menu, the cursor on its first row. Nothing while the menu offers no row.
void openHostMenu(GameContext& game) {
    if (hostMenuRowCount(game.room, game.roomScreen.menu) == 0) {
        return;
    }
    game.roomScreen.menu.hostRow = hostMenuRowAt(game.room, 0);
    showMenuView(game, RoomMenuView::HOST_MENU);
}

// Put one of the menu's questions up.
void askOnMenu(GameContext& game, RoomMenuAsk ask) {
    game.roomScreen.menu.ask = ask;
    game.roomScreen.asking   = true;
    openYesNoQuestion(game, game.roomScreen.answerYes);
}

// A or a click on a row of the card menu.
void chooseCardMenuRow(GameContext& game) {
    if (game.roomScreen.menu.cardRow == RoomCardMenuRow::REMOVE_PLAYER) {
        askOnMenu(game, RoomMenuAsk::REMOVE);
    } else {
        openProfileOf(game, game.roomScreen.menu.cursor);
    }
}

// A or a click on a row of the host's menu. `cancel end game` takes the mark back at once, with no question, the
// cursor staying on the row, which reads `end game` again; the other rows ask first.
void chooseHostMenuRow(GameContext& game, const RoomWiring& wiring) {
    if (game.roomScreen.menu.hostRow == RoomHostMenuRow::END_GAME && game.room.lastGame) {
        if (wiring.markLastGame) wiring.markLastGame(false);
        return;
    }
    askOnMenu(game, game.roomScreen.menu.hostRow == RoomHostMenuRow::END_GAME ? RoomMenuAsk::END : RoomMenuAsk::CLOSE);
}

// Up and Down on the card menu and the host's menu: the cursor a row, with TINK, stopping at either end.
void stepMenuRow(GameContext& game, int delta) {
    RoomMenuState& menu = game.roomScreen.menu;
    if (menu.view == RoomMenuView::CARD_MENU) {
        const int rows = cardMenuOffersRemove(game.room, menu, menu.cursor) ? 2 : 1;
        const int next = static_cast<int>(menu.cardRow) + delta;
        if (next < 0 || next >= rows) return;
        menu.cardRow = static_cast<RoomCardMenuRow>(next);
    } else {
        const int next = hostMenuRowIndex(game.room, menu.hostRow) + delta;
        if (next < 0 || next >= hostMenuRowCount(game.room, menu)) return;
        menu.hostRow = hostMenuRowAt(game.room, next);
    }
    showRowCursor(game);
    cue(game, SquareSfxId::TINK);
}

// The question's frame: "yes" removes the player, ends the room's game - during a match, marks the match the room's
// last - or closes the room; "no" and B return to the menu as it was. A removal, an end or a mark returns to the
// cards; the room's end then takes every copy on.
void menuQuestionFrame(GameContext& game, const RoomWiring& wiring, const ConnectWiring& connect) {
    RoomScreenState&     ui     = game.roomScreen;
    const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES) {
        switch (ui.menu.ask) {
            case RoomMenuAsk::REMOVE:
                if (wiring.removePlayer) wiring.removePlayer(ui.menu.cursor);
                ui.menu.view = RoomMenuView::CARDS;
                break;
            case RoomMenuAsk::END:
                // During a match the match is marked the room's last; between matches the room ends at once.
                if (game.room.matchPlaying) {
                    if (wiring.markLastGame) wiring.markLastGame(true);
                } else if (wiring.endGame) {
                    wiring.endGame();
                }
                ui.menu.view = RoomMenuView::CARDS;
                break;
            case RoomMenuAsk::CLOSE:
                leaveLobby(game, connect);
                return;
        }
    }
    ui.asking = false;
    closeYesNoQuestion(game, ui.answerYes);
}

// The mouse on the menu. Returns whether it took the frame.
bool menuPointerFrame(GameContext& game, const RoomWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    if (mouseGoesBack(mouse)) {
        menuBack(game);
        return true;
    }
    RoomMenuState& menu = game.roomScreen.menu;
    const int      x    = mouse.cursor.x;
    const int      y    = mouse.cursor.y;
    switch (menu.view) {
        case RoomMenuView::CARDS: {
            if (mouse.clicked) {
                if (const std::optional<bool> down = layout::menuScrollArrowAt(x, y)) {
                    scrollCards(game, *down ? +1 : -1);
                    return true;
                }
            }
            const std::optional<int> shown = layout::menuCardAt(x, y);
            if (!shown || menu.first + *shown >= static_cast<int>(game.room.roster.size()) ||
                !(mouse.moved || mouse.clicked)) {
                return false;
            }
            menu.cursor = static_cast<std::uint8_t>(menu.first + *shown);
            showRowCursor(game);
            if (mouse.clicked) {
                chooseCard(game);
                return true;
            }
            return false;
        }
        case RoomMenuView::CARD_MENU: {
            const int rows = cardMenuOffersRemove(game.room, menu, menu.cursor) ? 2 : 1;
            const std::optional<int> row = layout::menuRowAt(layout::kCardMenuFirstRowY, rows, x, y);
            if (!row || !(mouse.moved || mouse.clicked)) return false;
            menu.cardRow = static_cast<RoomCardMenuRow>(*row);
            showRowCursor(game);
            if (mouse.clicked) {
                chooseCardMenuRow(game);
                return true;
            }
            return false;
        }
        case RoomMenuView::HOST_MENU: {
            const std::optional<int> row =
                layout::menuRowAt(layout::kHostMenuFirstRowY, hostMenuRowCount(game.room, menu), x, y);
            if (!row || !(mouse.moved || mouse.clicked)) return false;
            menu.hostRow = hostMenuRowAt(game.room, *row);
            showRowCursor(game);
            if (mouse.clicked) {
                chooseHostMenuRow(game, wiring);
                return true;
            }
            return false;
        }
    }
    return false;
}

// The menu's presses, by its view.
void menuPresses(GameContext& game, const RoomWiring& wiring) {
    RoomMenuState& menu = game.roomScreen.menu;
    if (pressed(game, Action::Back)) {
        menuBack(game);
        return;
    }
    switch (menu.view) {
        case RoomMenuView::CARDS:
            if (pressed(game, Action::MenuUp)) {
                stepCardCursor(game, -1);
            } else if (pressed(game, Action::MenuDown)) {
                stepCardCursor(game, +1);
            } else if (pressed(game, Action::Confirm)) {
                chooseCard(game);
            } else if (game.room.hosting && pressed(game, Action::Start)) {
                openHostMenu(game);
            }
            return;
        case RoomMenuView::CARD_MENU:
        case RoomMenuView::HOST_MENU:
            if (pressed(game, Action::MenuUp)) {
                stepMenuRow(game, -1);
            } else if (pressed(game, Action::MenuDown)) {
                stepMenuRow(game, +1);
            } else if (pressed(game, Action::Confirm)) {
                if (menu.view == RoomMenuView::CARD_MENU) {
                    chooseCardMenuRow(game);
                } else {
                    chooseHostMenuRow(game, wiring);
                }
            }
            return;
    }
}

}  // namespace

void enterRoomResult(GameContext& game, bool won, bool report) {
    RoomScreenState& ui = game.roomScreen;
    ui.reset();
    ui.played       = true;
    ui.won          = won;
    ui.resultShown  = true;
    ui.updatesShown = game.room.inRoom && !game.room.departures.empty();
    ui.reportOwed        = report && game.room.inRoom;
    ui.protocolResetOwed = game.room.inRoom;
    // A Host Game's card is the other player's profile as it crossed: it counts the match just played. A
    // room's cards are its queue's, which the host counts.
    if (!game.room.inRoom && game.link.opponentProfile) {
        countMatch(game.link.opponentProfile->figures, won ? MatchOutcome::LOST : MatchOutcome::WON);
    }
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = ui.updatesShown ? GameState::ROOM_UPDATES : GameState::ROOM_RESULT;
}

void roomLobby(GameContext& game, const RoomWiring& room, const ConnectWiring& connect) {
    beginFrame(game);
    RoomScreenState& ui = game.roomScreen;
    ui.scroll = static_cast<std::uint8_t>(
        std::min<int>(ui.scroll, render::rosterScrollLimit(static_cast<int>(game.room.roster.size()))));

    if (raisedApproval(game) || followMatchStart(game) || followWatchedMatch(game)) {
        return;
    }
    if (!game.room.lastMatch) {
        ui.resultShown = false;
    } else if (!ui.resultShown) {
        toResultAsWatcher(game);
        return;
    }
    // A room that has stopped playing - a seat leaving settled a Knockout or a tie, or this copy was seated after
    // it stopped - takes a copy on to its tie-breaker or its end, once.
    if (game.room.phase == RoomPhase::PLAYING) {
        ui.endShown = false;
    } else if (!ui.endShown) {
        toRoomEnd(game);
        return;
    }
    if (game.room.hosting && (ui.tick - 1) % kAnnounceEveryTicks == 0 && connect.announce) {
        connect.announce();
    }
    if (ui.asking) {
        leaveQuestionFrame(game, connect);
        return;
    }

    if (lobbyPointerFrame(game, room)) {
        return;
    }
    if (pressed(game, Action::MenuUp)) {
        stepLobby(game, -1);
    } else if (pressed(game, Action::MenuDown)) {
        stepLobby(game, +1);
    } else if (game.room.hosting && pressed(game, Action::Start)) {
        startNextMatch(room);
    } else if (pressed(game, Action::Select)) {
        openRoomMenu(game, GameState::ROOM_LOBBY);
    } else if (pressed(game, Action::Back)) {
        askToLeave(game);
    }
}

void spectate(GameContext& game, const RoomWiring&, const ConnectWiring& connect) {
    beginFrame(game);
    RoomScreenState& ui = game.roomScreen;
    if (raisedApproval(game) || followMatchStart(game)) {
        return;
    }
    if (!game.room.lastMatch) {
        ui.resultShown = false;
    } else if (!ui.resultShown) {
        toResultAsWatcher(game);
        return;
    }
    if (game.room.phase == RoomPhase::PLAYING) {
        ui.endShown = false;
    } else if (!ui.endShown) {
        toRoomEnd(game);
        return;
    }
    if (game.room.hosting && (ui.tick - 1) % kAnnounceEveryTicks == 0 && connect.announce) {
        connect.announce();
    }
    if (pressed(game, Action::Start)) {
        openSettings(game);
    } else if (pressed(game, Action::Select)) {
        openRoomMenu(game, GameState::SPECTATING);
    }
}

void openRoomMenu(GameContext& game, GameState returnTo) {
    game.roomScreen.menu          = RoomMenuState{};
    game.roomScreen.menu.returnTo = returnTo;
    keepMenuInRoom(game);
    moveTo(game, GameState::ROOM_MENU);
}

void closeRoomMenuOverRound(GameContext& game) {
    RoomScreenState& ui = game.roomScreen;
    if (ui.asking) {
        ui.asking = false;
        closeYesNoQuestion(game, ui.answerYes);
    }
    ui.menu                        = RoomMenuState{};
    game.profileScreen.viewingSeat = std::nullopt;
    game.flow.gameState            = GameState::TWO_PLAYER_GAME;
}

bool roomEventWaiting(const GameContext& game) noexcept {
    const RoomState&       room = game.room;
    const RoomScreenState& ui   = game.roomScreen;
    return room.matchStart.has_value() || room.roster.size() < ui.menu.seats ||
           (room.lastMatch.has_value() && !ui.resultShown) ||
           (room.phase != RoomPhase::PLAYING && !ui.endShown) ||
           (ui.menu.returnTo != GameState::SPECTATING && watchedMatchShown(room));
}

void roomMenu(GameContext& game, const RoomWiring& room, const ConnectWiring& connect) {
    beginFrame(game);
    RoomScreenState& ui = game.roomScreen;
    if (raisedApproval(game) || followMatchStart(game)) {
        return;
    }
    // Opened from the lobby, the menu gives way to the watched match once its round reaches this copy, as the
    // lobby does; opened from the watched match, it stays up over it.
    if (ui.menu.returnTo != GameState::SPECTATING && followWatchedMatch(game)) {
        return;
    }
    if (!game.room.lastMatch) {
        ui.resultShown = false;
    } else if (!ui.resultShown) {
        toResultAsWatcher(game);
        return;
    }
    if (game.room.phase == RoomPhase::PLAYING) {
        ui.endShown = false;
    } else if (!ui.endShown) {
        toRoomEnd(game);
        return;
    }
    // The host announces the room from the menu as from the lobby, but not from over its own round, as it does
    // not from the round.
    if (game.room.hosting && !menuOverOwnRound(ui.menu) && (ui.tick - 1) % kAnnounceEveryTicks == 0 &&
        connect.announce) {
        connect.announce();
    }
    keepMenuInRoom(game);
    if (ui.asking) {
        menuQuestionFrame(game, room, connect);
        return;
    }
    if (!menuPointerFrame(game, room)) {
        menuPresses(game, room);
    }
}

void roomResult(GameContext& game, const RoomWiring& room, const ConnectWiring&) {
    RoomScreenState& ui = game.roomScreen;
    resetOwedProtocol(game);
    beginFrame(game);
    if (!game.room.inRoom) {
        hostGameResult(game);
        return;
    }

    reportOwedResult(game, room);
    if (raisedApproval(game) || followMatchStart(game) || followWatchedMatch(game)) {
        return;
    }
    // Who has left is told first, as soon as the host has said so.
    if (!ui.updatesShown && !game.room.departures.empty()) {
        ui.updatesShown = true;
        moveTo(game, GameState::ROOM_UPDATES);
        return;
    }

    // A match that has brought the room to its tie-breaker or its end moves every copy on to it, on any press.
    if (game.room.phase != RoomPhase::PLAYING) {
        if (movesOnToRoomEnd(game)) toRoomEnd(game);
        return;
    }
    if (pressed(game, Action::Back) || mouseGoesBack(game.joypad.pointer)) {
        moveTo(game, GameState::ROOM_LOBBY);
        return;
    }
    if (game.room.hosting && (pressed(game, Action::Start) || clickedPresses(game))) {
        startNextMatch(room);
    }
}

void roomUpdates(GameContext& game, const RoomWiring& room, const ConnectWiring&) {
    resetOwedProtocol(game);
    beginFrame(game);
    reportOwedResult(game, room);
    if (raisedApproval(game) || followMatchStart(game) || followWatchedMatch(game)) {
        return;
    }
    const PointerState& mouse = game.joypad.pointer;
    if (pressed(game, Action::Confirm) || pressed(game, Action::Back) || pressed(game, Action::Start) ||
        mouseGoesBack(mouse) || (mouse.onScreen && mouse.clicked)) {
        moveTo(game, GameState::ROOM_RESULT);
    }
}

void roomTieBreak(GameContext& game, const RoomWiring& room, const ConnectWiring& connect) {
    beginFrame(game);
    if (raisedApproval(game) || followMatchStart(game) || followWatchedMatch(game) || followRoomPhase(game)) {
        return;
    }
    if (game.roomScreen.asking) {
        leaveQuestionFrame(game, connect);
        return;
    }
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        askToLeave(game);
        return;
    }
    if (game.room.hosting && (pressed(game, Action::Start) || clickedPresses(game))) {
        startNextMatch(room);
    } else if (pressed(game, Action::Back)) {
        askToLeave(game);
    }
}

void roomChoice(GameContext& game, const RoomWiring& room, const ConnectWiring& connect) {
    beginFrame(game);
    if (raisedApproval(game) || followMatchStart(game) || followWatchedMatch(game) || followRoomPhase(game)) {
        return;
    }
    RoomScreenState& ui = game.roomScreen;
    if (!game.room.hosting) {
        if (ui.asking) {
            leaveQuestionFrame(game, connect);
        } else if (pressed(game, Action::Back) || mouseGoesBack(game.joypad.pointer)) {
            askToLeave(game);
        }
        return;
    }
    if (choicePointerFrame(game, room)) {
        return;
    }
    if (pressed(game, Action::MenuUp) && ui.chooseClose) {
        ui.chooseClose = false;
        cue(game, SquareSfxId::TINK);
    } else if (pressed(game, Action::MenuDown) && !ui.chooseClose) {
        ui.chooseClose = true;
        cue(game, SquareSfxId::TINK);
    } else if (pressed(game, Action::Confirm)) {
        choose(game, room, ui.chooseClose);
    }
}

void installRoomScreens(GameStateDispatcher& dispatcher, RoomWiring room, ConnectWiring connect) {
    const auto install = [&dispatcher, &room, &connect](GameState state,
                                                        void (*handler)(GameContext&, const RoomWiring&,
                                                                        const ConnectWiring&)) {
        dispatcher.setHandler(state, [room, connect, handler](GameContext& g) { handler(g, room, connect); });
    };
    install(GameState::ROOM_LOBBY, roomLobby);
    install(GameState::ROOM_RESULT, roomResult);
    install(GameState::ROOM_UPDATES, roomUpdates);
    install(GameState::ROOM_TIE_BREAK, roomTieBreak);
    install(GameState::ROOM_CHOICE, roomChoice);
    install(GameState::SPECTATING, spectate);
    install(GameState::ROOM_MENU, roomMenu);
}

}  // namespace kirpich::systems
