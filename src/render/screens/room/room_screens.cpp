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
#include "render/screens/room/layout.h"
#include "render/screens/room/roster.h"  // rosterScrollLimit
#include "retropp/input.h"               // actionId
#include "systems/back_button.h"
#include "systems/game_state_dispatcher.h"
#include "systems/link_discovery.h"  // kAnnounceEveryTicks
#include "systems/link_notice.h"     // returnProtocolToBoot
#include "systems/profile_figures.h"  // countMatch
#include "systems/serial_link.h"     // startHandshake
#include "systems/settings_screen.h"  // blinkScreenCursor, kScreenBlinkFrames
#include "systems/title_screens.h"    // launchMultiplayer
#include "systems/yes_no_question.h"

namespace kirpich::systems {

namespace {

namespace layout = render::room;

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

// Onto another of the three screens: the cursor shown and the blink armed, with the screen-change cue.
void moveTo(GameContext& game, GameState state) {
    game.roomScreen.asking     = false;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = state;
    cue(game, SquareSfxId::CHANGE_SCREEN);
}

// What every screen does first each frame. A copy in a room offers the SLAVE code to whoever clocks it, as a
// copy on a connect screen does, so the next match's master finds its answer staged.
void beginFrame(GameContext& game) {
    RoomScreenState& ui = game.roomScreen;
    blinkScreenCursor(game);
    ++ui.tick;
    ui.mouseHere = mouseHereNow(ui.mouseHere, game.joypad.pointer);
    if (game.room.inRoom) {
        game.link.staged = static_cast<std::uint8_t>(SerialRole::SLAVE);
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

// Take up the match the host has told this copy is starting. A copy that does not play it goes to the lobby to
// wait. A copy that plays it names its opponent, and then the master clocks the handshake and the slave
// waits for the clock; once the answer elects this copy the role the host gave it, the copy goes to the music
// screen. An answer that elects nothing - the wait ran out - has the master clock again. Returns whether the
// match took the frame.
bool followMatchStart(GameContext& game) {
    RoomState&       room = game.room;
    RoomScreenState& ui   = game.roomScreen;
    if (!room.matchStart) {
        return false;
    }
    const RoomMatchStart start = *room.matchStart;
    if (!start.opponentSeat) {
        room.matchStart.reset();
        ui.played = false;
        if (game.flow.gameState != GameState::ROOM_LOBBY) {
            moveTo(game, GameState::ROOM_LOBBY);
            return true;
        }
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

// Every way out of the lobby asks first: the shared question, opening on "no".
void askToLeave(GameContext& game) {
    game.roomScreen.asking = true;
    openYesNoQuestion(game, game.roomScreen.answerYes);
}

// The lobby's way out, once the question has had its "yes": the host stops hosting and returns to the Game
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
    if (const std::optional<bool> down = layout::scrollArrowAt(mouse.cursor.x, mouse.cursor.y)) {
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

// The question's frame: "yes" leaves the room; "no" and B return to the lobby as it was.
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

    if (raisedApproval(game) || followMatchStart(game)) {
        return;
    }
    if (!game.room.lastMatch) {
        ui.resultShown = false;
    } else if (!ui.resultShown) {
        toResultAsWatcher(game);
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
        scrollRoster(game, -1);
    } else if (pressed(game, Action::MenuDown)) {
        scrollRoster(game, +1);
    } else if (game.room.hosting && pressed(game, Action::Start)) {
        startNextMatch(room);
    } else if (pressed(game, Action::Back)) {
        askToLeave(game);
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
    if (raisedApproval(game) || followMatchStart(game)) {
        return;
    }
    // Who has left is told first, as soon as the host has said so.
    if (!ui.updatesShown && !game.room.departures.empty()) {
        ui.updatesShown = true;
        moveTo(game, GameState::ROOM_UPDATES);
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
    if (raisedApproval(game) || followMatchStart(game)) {
        return;
    }
    const PointerState& mouse = game.joypad.pointer;
    if (pressed(game, Action::Confirm) || pressed(game, Action::Back) || pressed(game, Action::Start) ||
        mouseGoesBack(mouse) || (mouse.onScreen && mouse.clicked)) {
        moveTo(game, GameState::ROOM_RESULT);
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
}

}  // namespace kirpich::systems
