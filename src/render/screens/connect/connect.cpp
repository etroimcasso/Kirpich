#include "render/screens/connect/connect.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "data/sfx.h"                 // SquareSfxId
#include "render/screens/connect/layout.h"   // menuRowAt
#include "render/screens/profile/profile.h"  // openProfile
#include "retropp/input.h"            // actionId
#include "systems/field_row.h"
#include "systems/back_button.h"
#include "systems/game_state_dispatcher.h"
#include "systems/link_discovery.h"   // kAnnounceEveryTicks
#include "systems/serial_link.h"      // startHandshake
#include "systems/settings_screen.h"  // blinkScreenCursor, kScreenBlinkFrames
#include "systems/number_entry.h"
#include "systems/room/room.h"        // kRoomPlayers*, kGames*
#include "systems/text_field.h"
#include "systems/title_screens.h"    // launchMultiplayer

namespace kirpich::systems {

namespace {

namespace net    = retropp::net;
namespace layout = render::connect;

constexpr int kMenuRows        = static_cast<int>(ConnectMenuRow::PROFILE) + 1;
constexpr int kDirectRows      = static_cast<int>(ConnectDirectRow::CONNECT) + 1;
constexpr int kSearchRows      = static_cast<int>(ConnectSearchRow::CONNECT) + 1;
constexpr int kHostSetupRows   = static_cast<int>(HostSetupRow::RULES) + 1;
constexpr int kGameRulesRows   = static_cast<int>(GameRulesRow::START) + 1;
constexpr int kTicksPerSecond  = 60;

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

// Between the joiner's screens: the cursor shown, the blink armed and no field entered. The screens' counts
// go on, so a search that gets a refused dial back still waits before it dials again.
void moveTo(GameContext& game, GameState state) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.connect.fieldEntered  = false;
    game.connect.pointedRow.reset();
    game.flow.gameState        = state;
}

// Into a screen opened afresh: as moveTo, with the screen's counts from zero.
void enter(GameContext& game, GameState state) {
    moveTo(game, state);
    game.connect.tick          = 0;
    game.connect.attempt       = 0;
    game.connect.notBeforeTick = 0;
}

// What every screen does first each frame. A copy on a connect screen offers the SLAVE code to whoever
// clocks it, as a copy at its title does, so the host's handshake finds the joiner's answer staged.
void beginFrame(GameContext& game) {
    blinkScreenCursor(game);
    ++game.connect.tick;
    game.connect.mouseHere = mouseHereNow(game.connect.mouseHere, game.joypad.pointer);
    game.link.staged       = static_cast<std::uint8_t>(SerialRole::SLAVE);
}

// Whether the player asked to go back this frame, where a screen has no text field to take the B: that button, or the
// mouse.
bool goesBack(const GameContext& game) {
    return pressed(game, Action::Back) || mouseGoesBack(game.joypad.pointer);
}

// ── The mouse on a screen's rows ──────────────────────────────────────────────────────────────────

bool keyedHostFound(const ConnectState& ui) { return ui.found && ui.found->keyed; }

// ── The fields ────────────────────────────────────────────────────────────────────────────────────

// The field on the row the cursor stands on, on the screen `state` is, or nothing: the direct screen's address
// and password, the search screen's password once a host that wants one is found, the setup screen's password
// while its mode is password.
const TextField* rowField(const ConnectState& ui, GameState state) {
    switch (state) {
        case GameState::CONNECT_DIRECT:
            return ui.directRow == ConnectDirectRow::ADDRESS    ? &ui.address
                   : ui.directRow == ConnectDirectRow::PASSWORD ? &ui.password
                                                                : nullptr;
        case GameState::CONNECT_SEARCH:
            return keyedHostFound(ui) && ui.searchRow == ConnectSearchRow::PASSWORD ? &ui.password : nullptr;
        case GameState::HOST_SETUP:
        case GameState::HOST_ROOM_SETUP:
            return ui.hostRow == HostSetupRow::PASSWORD && ui.hostKeyed ? &ui.password : nullptr;
        default:
            return nullptr;
    }
}

TextField* rowField(ConnectState& ui, GameState state) {
    return const_cast<TextField*>(rowField(std::as_const(ui), state));
}

// The field that has been entered, or nothing.
TextField* enteredField(GameContext& game) {
    return game.connect.fieldEntered ? rowField(game.connect, game.flow.gameState) : nullptr;
}

// The number entry on the row the cursor stands on, on the screen `state` is, or nothing: the host's port on its
// setup screens, max players on Host Room's page, the wins on the Game Rules page Host Game opens, and a
// Series' games on the page Host Room opens.
const NumberEntry* rowEntry(const ConnectState& ui, GameState state) {
    switch (state) {
        case GameState::HOST_SETUP:
            return ui.hostRow == HostSetupRow::PORT ? &ui.port : nullptr;
        case GameState::HOST_ROOM_SETUP:
            return ui.hostRow == HostSetupRow::PORT          ? &ui.port
                   : ui.hostRow == HostSetupRow::MAX_PLAYERS ? &ui.maxPlayers
                                                             : nullptr;
        case GameState::GAME_RULES:
            if (ui.rulesRow == GameRulesRow::WINS && !ui.hostingRoom) {
                return &ui.wins;
            }
            return ui.rulesRow == GameRulesRow::GAMES &&
                           gameRulesRowShown(GameRulesRow::GAMES, ui.hostingRoom, ui.roomKind)
                       ? &ui.games
                       : nullptr;
        default:
            return nullptr;
    }
}

NumberEntry* rowEntry(ConnectState& ui, GameState state) {
    return const_cast<NumberEntry*>(rowEntry(std::as_const(ui), state));
}

// The number entry that has been entered, or nothing.
NumberEntry* enteredEntry(GameContext& game) {
    return game.connect.fieldEntered ? rowEntry(game.connect, game.flow.gameState) : nullptr;
}

// Where the number entry on the cursor's row stands, on the screen `state` is.
render::NumberEntryLayout entryLayout(const ConnectState& ui, GameState state) {
    if (state == GameState::GAME_RULES) {
        return ui.rulesRow == GameRulesRow::GAMES ? layout::gamesEntry() : layout::winsEntry();
    }
    return ui.hostRow == HostSetupRow::MAX_PLAYERS ? layout::maxPlayersEntry() : layout::portEntry(ui.hostingRoom);
}

// Where the text field on the cursor's row stands, on the screen `state` is.
render::TextFieldLayout rowFieldLayout(const ConnectState& ui, GameState state) {
    switch (state) {
        case GameState::CONNECT_DIRECT:
            return layout::fieldAt(ui.directRow == ConnectDirectRow::ADDRESS ? layout::kAddressFieldY
                                                                             : layout::kPasswordFieldY);
        case GameState::HOST_SETUP:
        case GameState::HOST_ROOM_SETUP:
            return layout::fieldAt(layout::hostPasswordFieldY(ui.hostingRoom));
        default:
            return layout::fieldAt(layout::kPasswordFieldY);
    }
}

// Whether the mouse is over what has been entered: a field's places or its picked place's arrows, or a number's
// digits or arrows. Those arrows can stand on a neighboring row's line.
bool mouseOnEntered(GameContext& game) {
    const retropp::Vec2i at = game.joypad.pointer.cursor;
    if (const NumberEntry* entry = enteredEntry(game)) {
        return render::numberEntryHit(entryLayout(game.connect, game.flow.gameState), *entry, at.x, at.y).has_value();
    }
    if (const TextField* field = enteredField(game)) {
        const render::TextFieldLayout fieldAt = rowFieldLayout(game.connect, game.flow.gameState);
        return render::textFieldPlaceAt(fieldAt, field->limit, at.x, at.y).has_value() ||
               render::textFieldArrowAt(fieldAt, field->place, at.x, at.y) != 0;
    }
    return false;
}

// The cursor to the row the mouse is over, as every screen with field rows does it (pointAtRow, systems/field_row.h):
// with something entered, the cursor is drawn where the next click lands and the entry stays entered. Over what is
// entered is over its own row. A click on no row leaves what is entered, its text or value standing.
template <typename Row>
bool mouseOnRow(GameContext& game, Row& row, std::optional<Row> over) {
    if (mouseOnEntered(game)) {
        over = row;
    } else if (!over && game.joypad.pointer.onScreen && game.joypad.pointer.clicked) {
        game.connect.fieldEntered = false;
    }
    return pointAtRow(game, row, game.connect.pointedRow, over, connectFieldFocused(game));
}

// A or a click enters the field on the cursor's row (enterFieldRow, systems/field_row.h).
void enterField(GameContext& game) { enterFieldRow(game, game.connect.fieldEntered); }

// Out of the field, the cursor kept on its row (leaveFieldRow).
void leaveField(GameContext& game, TextField& field) { leaveFieldRow(game, game.connect.fieldEntered, field); }

// A right click in an entered field leaves it, the cursor kept on its row. The back arrow is no step back but the way
// off the screen, and leaves it whatever is entered. Answers whether the right click left a field.
bool rightClickLeavesField(GameContext& game) {
    return rightClickLeavesFieldRow(game, game.connect.fieldEntered, enteredField(game)) ||
           rightClickLeavesEntryRow(game, game.connect.fieldEntered, enteredEntry(game));
}

// A frame on the entered number entry (numberEntryFrame): A or Start keeps its value and B or Escape puts it back,
// either leaving it with the cursor on its row; Tab goes on to the next row. Answers the frame's result.
NumberEntryResult entryFrame(GameContext& game, NumberEntry& entry) {
    const NumberEntryResult result = numberEntryFrame(game, entry);
    if (result == NumberEntryResult::KEPT || result == NumberEntryResult::RESTORED) {
        leaveEntryRow(game, game.connect.fieldEntered);
    } else if (result == NumberEntryResult::NEXT_FIELD) {
        game.connect.fieldEntered = false;
    }
    return result;
}

// A click on a row of a screen with fields: on a field it enters it and puts the pick under the click, or turns
// the picked place by one of its arrows when it was already entered; anywhere else it leaves the field that
// was. `sameRow` is whether the cursor was on this row before the click, and `layout` where the row's field
// stands. Answers whether the click was on a field.
bool clickRow(GameContext& game, bool sameRow, const render::TextFieldLayout& layout) {
    ConnectState& ui    = game.connect;
    TextField*    field = rowField(ui, game.flow.gameState);
    if (!field) {
        ui.fieldEntered = false;
        return false;
    }
    clickFieldRow(game, ui.fieldEntered, *field, layout, sameRow);
    return true;
}

// What a click on the presses' line of a notice answers: true for accept, false for deny, nothing for no click there.
std::optional<bool> clickedAnswer(const GameContext& game) {
    const PointerState& mouse = game.joypad.pointer;
    return mouse.onScreen && mouse.clicked ? layout::noticeAnswerAt(mouse.cursor.x, mouse.cursor.y)
                                           : std::nullopt;
}

// Up and Down along `count` rows, stopping at either end. A move cues the menu move; an end stop says
// nothing.
template <typename Row>
void walkRow(GameContext& game, Row& row, int count, int delta) {
    const int next = static_cast<int>(row) + delta;
    if (next < 0 || next >= count) {
        return;
    }
    row = static_cast<Row>(next);
    cue(game, SquareSfxId::TINK);
}

// NextField: the next row, from the last back to the first.
template <typename Row>
void nextRow(GameContext& game, Row& row, int count) {
    row = static_cast<Row>((static_cast<int>(row) + 1) % count);
    cue(game, SquareSfxId::TINK);
}

// Up and Down along `count` rows, past those `selectable` denies - rows the page has not, or the cursor never
// stands on - stopping at either end.
template <typename Row, typename Selectable>
void walkRowWhere(GameContext& game, Row& row, int count, int delta, Selectable selectable) {
    for (int next = static_cast<int>(row) + delta; next >= 0 && next < count; next += delta) {
        if (selectable(static_cast<Row>(next))) {
            row = static_cast<Row>(next);
            cue(game, SquareSfxId::TINK);
            return;
        }
    }
}

// NextField along `count` rows: the next `selectable` allows, from the last back to the first.
template <typename Row, typename Selectable>
void nextRowWhere(GameContext& game, Row& row, int count, Selectable selectable) {
    int next = static_cast<int>(row);
    do {
        next = (next + 1) % count;
    } while (!selectable(static_cast<Row>(next)));
    row = static_cast<Row>(next);
    cue(game, SquareSfxId::TINK);
}

// The host's setup rows the cursor can stand on, and the Game Rules page's, for the page that is up.
auto hostRowsOf(const ConnectState& ui) {
    return [room = ui.hostingRoom](HostSetupRow row) { return hostSetupRowSelectable(row, room); };
}
auto rulesRowsOf(const ConnectState& ui) {
    return [room = ui.hostingRoom, kind = ui.roomKind](GameRulesRow row) {
        return gameRulesRowSelectable(row, room, kind);
    };
}

void walkHostRow(GameContext& game, int delta) {
    walkRowWhere(game, game.connect.hostRow, kHostSetupRows, delta, hostRowsOf(game.connect));
}
void nextHostRow(GameContext& game) { nextRowWhere(game, game.connect.hostRow, kHostSetupRows, hostRowsOf(game.connect)); }

// ── The joiner, once a host has answered its dial ───────────────────────────────────────────────────

// Whether `status` is one the transport ends a dial with: the host refused this copy, or went without a
// word.
constexpr bool dialEnded(ConnectStatus status) noexcept {
    switch (status) {
        case ConnectStatus::NO_ANSWER:
        case ConnectStatus::REFUSED_PASSWORD:
        case ConnectStatus::REFUSED_VERSION:
        case ConnectStatus::REFUSED_BUSY:
        case ConnectStatus::DECLINED:
        case ConnectStatus::ROOM_FULL:
            return true;
        default:
            return false;
    }
}

// Dial `host` from the screen that is up. A host that answers takes the joiner to its waiting screen;
// one that does not leaves it where it is, reading no answer. Returns whether the host answered.
bool dialThrough(GameContext& game, const ConnectWiring& wiring, std::string_view host,
                 std::uint16_t port, std::string_view password) {
    ConnectState& ui = game.connect;
    if (!wiring.dial || wiring.dial(host, port, password) != net::Status::Ok) {
        ui.status = ConnectStatus::NO_ANSWER;
        return false;
    }
    ui.status        = ConnectStatus::DIALING;
    game.room.reset();  // a room this copy was in before is not the one it dials now
    ui.joinedHost    = addressPlaces(host);
    ui.joinedPort    = port;
    ui.joinedFrom    = game.flow.gameState;
    ui.joinConfirmed = false;
    moveTo(game, GameState::JOIN_WAITING);
    return true;
}

bool sameHost(const FoundHost& a, const FoundHost& b) { return a.host == b.host && a.port == b.port; }

bool passedOver(const ConnectState& ui, const FoundHost& host) {
    return std::any_of(ui.passedOver.begin(), ui.passedOver.end(),
                       [&host](const FoundHost& past) { return sameHost(past, host); });
}

// The host the search found, and one of the two players said no: a search leaves an open host alone from
// here, and goes on listening for another. A host that wants a password is dialed only by a press, so it
// stays on the screen.
void passOverFound(ConnectState& ui) {
    if (!ui.found || ui.found->keyed) {
        return;
    }
    ui.passedOver.push_back(*ui.found);
    ui.found.reset();
}

// What the screen the joiner dialed from reads once the player has backed out: a search goes on with its
// own, and the direct screen has nothing to say.
ConnectStatus statusAfterBack(const ConnectState& ui) {
    if (ui.joinedFrom != GameState::CONNECT_SEARCH) {
        return ConnectStatus::IDLE;
    }
    return ui.found ? ConnectStatus::FOUND : ConnectStatus::SEARCHING;
}

// Back to the screen the dial was made from, which reads `status`.
void backToDialer(GameContext& game, ConnectStatus status) {
    game.connect.status = status;
    moveTo(game, game.connect.joinedFrom);
}

// The player's B on either of the joiner's screens: hang up on the host, and return.
void giveUpHost(GameContext& game, const ConnectWiring& wiring) { hangUpOnHost(game, wiring); }

// ── The menu ──────────────────────────────────────────────────────────────────────────────────────

// Up and Down along the menu, past the rows the cursor never stands on. A move cues the menu move; with
// no such row left that way it is an end stop and says nothing.
void walkMenu(GameContext& game, int delta) {
    ConnectState& ui = game.connect;
    for (int next = static_cast<int>(ui.menuRow) + delta; next >= 0 && next < kMenuRows; next += delta) {
        const auto row = static_cast<ConnectMenuRow>(next);
        if (connectMenuRowSelectable(row)) {
            ui.menuRow = row;
            cue(game, SquareSfxId::TINK);
            return;
        }
    }
}

void openDirect(GameContext& game) {
    ConnectState& ui = game.connect;
    openTextField(ui.address, kAddressLimit);
    openTextField(ui.password, kPasswordLimit);
    ui.directRow = ConnectDirectRow::ADDRESS;
    ui.status    = ConnectStatus::IDLE;
    enter(game, GameState::CONNECT_DIRECT);
}

void openSearch(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    openTextField(ui.password, kPasswordLimit);
    ui.found.reset();
    ui.passedOver.clear();
    ui.searchRow = ConnectSearchRow::PASSWORD;
    ui.status    = (wiring.startSearch && wiring.startSearch()) ? ConnectStatus::SEARCHING
                                                                : ConnectStatus::CANNOT_SEARCH;
    enter(game, GameState::CONNECT_SEARCH);
}

// Host Game's setup screen, or with `room` Host Room's page: the mode open, the fields empty, the port at 0,
// max players at four, the ghost piece off, the wins at four for a game or kRoomDefaultWins for a room, and the
// room's mode at series with its games at kGamesDefault.
void openHostSetup(GameContext& game, bool room) {
    ConnectState& ui = game.connect;
    ui.hostKeyed     = false;
    ui.hostingRoom   = room;
    openTextField(ui.password, kPasswordLimit);
    openNumberEntry(ui.port, 0, 0, kHighestPort, kPortLimit);
    openNumberEntry(ui.wins, kDefaultWins, kWinsLow, kWinsHigh, kWinsPlaces);
    openNumberEntry(ui.maxPlayers, kRoomPlayersDefault, kRoomPlayersLow, kRoomPlayersHigh, kMaxPlayersPlaces);
    openNumberEntry(ui.games, kGamesDefault, kGamesLow, kGamesHigh, kGamesPlaces);
    ui.roomKind = RoomKind::SERIES;
    ui.rules   = GameRules{.wins = room ? kRoomDefaultWins : kDefaultWins};
    ui.hostRow = HostSetupRow::MODE;
    ui.status  = ConnectStatus::IDLE;
    enter(game, room ? GameState::HOST_ROOM_SETUP : GameState::HOST_SETUP);
}

void openMenuRow(GameContext& game, const ConnectWiring& wiring) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    switch (game.connect.menuRow) {
        case ConnectMenuRow::DIRECT:
            openDirect(game);
            return;
        case ConnectMenuRow::SEARCH:
            openSearch(game, wiring);
            return;
        case ConnectMenuRow::HOST_GAME:
            openHostSetup(game, false);
            return;
        case ConnectMenuRow::HOST_ROOM:
            openHostSetup(game, true);
            return;
        case ConnectMenuRow::PROFILE:
            openProfile(game);
            return;
        case ConnectMenuRow::JOIN_TOURNAMENT:
        case ConnectMenuRow::HOST_TOURNAMENT:
            return;  // drawn, never the cursor's
    }
}

void leaveMenu(GameContext& game) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    game.flow.gameState = GameState::INIT_TITLE_SCREEN;
}

// The mouse on the menu. Moving it onto a row the cursor can stand on puts the cursor there, shown at once. Returns
// whether one of its buttons was the frame's: the left one on such a row or on the back arrow, or the right one
// anywhere.
bool menuPointerFrame(GameContext& game, const ConnectWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    const std::optional<ConnectMenuRow> row = layout::menuRowAt(mouse.cursor.x, mouse.cursor.y);
    if (row && connectMenuRowSelectable(*row) && (mouse.moved || mouse.clicked)) {
        game.connect.menuRow       = *row;
        game.screens.cursorVisible = true;
        game.flow.timer1           = kScreenBlinkFrames;
        if (mouse.clicked) {
            openMenuRow(game, wiring);
            return true;
        }
    }
    if (mouseGoesBack(mouse)) {
        leaveMenu(game);
        return true;
    }
    return false;
}

// ── Direct ────────────────────────────────────────────────────────────────────────────────────────

void dialAddress(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    cue(game, SquareSfxId::TINK);
    const std::optional<net::Endpoint> endpoint = net::parseEndpoint(textFieldValue(ui.address));
    if (!endpoint || endpoint->host.empty() || endpoint->port == 0) {
        ui.status = ConnectStatus::BAD_ADDRESS;
        return;
    }
    dialThrough(game, wiring, endpoint->host, endpoint->port, textFieldValue(ui.password));
}

void leaveDirect(GameContext& game, const ConnectWiring& wiring) {
    if (wiring.cancelDial) wiring.cancelDial();
    returnToConnectMenu(game, ConnectMenuRow::DIRECT);
}

// The mouse on the direct screen. Returns whether one of its buttons was the frame's; a click in a field enters it
// and leaves the rest of the frame to the field.
bool directPointerFrame(GameContext& game, const ConnectWiring& wiring) {
    ConnectState&       ui    = game.connect;
    const PointerState& mouse = game.joypad.pointer;
    if (rightClickLeavesField(game)) {
        return true;
    }
    if (mouseGoesBack(mouse)) {
        leaveDirect(game, wiring);
        return true;
    }
    const ConnectDirectRow was = ui.directRow;
    if (!mouseOnRow(game, ui.directRow, layout::directRowAt(mouse.cursor.x, mouse.cursor.y))) {
        return false;
    }
    const int fieldY = ui.directRow == ConnectDirectRow::ADDRESS ? layout::kAddressFieldY : layout::kPasswordFieldY;
    if (clickRow(game, was == ui.directRow, layout::fieldAt(fieldY))) {
        return false;
    }
    dialAddress(game, wiring);
    return true;
}

// ── Search ────────────────────────────────────────────────────────────────────────────────────────

// Dial the host the search heard. Each dial sets the earliest the next may go, growing with the dials
// made since the last link, so a host that does not answer is tried less and less often.
void dialFound(GameContext& game, const ConnectWiring& wiring, std::string_view password) {
    ConnectState& ui = game.connect;
    ui.notBeforeTick = ui.tick + dialBackoffTicks(ui.attempt, wiring.backoffSeed);
    if (ui.attempt < UINT8_MAX) {
        ++ui.attempt;
    }
    // An open host that did not answer is tried again only once it is heard again.
    if (!dialThrough(game, wiring, foundHostName(*ui.found), ui.found->port, password) &&
        !ui.found->keyed) {
        ui.found.reset();
    }
}

// Listen, and dial an open host as soon as it is heard and the wait since the last dial has passed. An
// open host passed over is not heard, and a host that wants a password waits for the player.
void searchTick(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    if (ui.status == ConnectStatus::CANNOT_SEARCH) {
        return;
    }
    if (wiring.hear) {
        const std::optional<FoundHost> heard = wiring.hear();
        if (heard && (heard->keyed || !passedOver(ui, *heard))) {
            const bool wasKeyed = keyedHostFound(ui);
            ui.found            = heard;
            if (heard->keyed && !wasKeyed) {
                ui.searchRow = ConnectSearchRow::PASSWORD;
            }
        }
    }
    if (!ui.found) {
        return;
    }
    if (ui.found->keyed) {
        if (ui.status == ConnectStatus::SEARCHING) {
            ui.status = ConnectStatus::FOUND;
        }
        return;
    }
    if (ui.tick >= ui.notBeforeTick) {
        dialFound(game, wiring, {});
    }
}

void dialKeyedHost(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    if (!keyedHostFound(ui)) {
        return;
    }
    cue(game, SquareSfxId::TINK);
    dialFound(game, wiring, textFieldValue(ui.password));
}

void leaveSearch(GameContext& game, const ConnectWiring& wiring) {
    if (wiring.stopSearch) wiring.stopSearch();
    if (wiring.cancelDial) wiring.cancelDial();
    returnToConnectMenu(game, ConnectMenuRow::SEARCH);
}

// The mouse on the search screen once a host that wants a password is found, as directPointerFrame.
bool searchPointerFrame(GameContext& game, const ConnectWiring& wiring) {
    ConnectState&          ui    = game.connect;
    const PointerState&    mouse = game.joypad.pointer;
    const ConnectSearchRow was   = ui.searchRow;
    if (!mouseOnRow(game, ui.searchRow, layout::searchRowAt(mouse.cursor.x, mouse.cursor.y))) {
        return false;
    }
    if (clickRow(game, was == ui.searchRow, layout::fieldAt(layout::kPasswordFieldY))) {
        return false;
    }
    dialKeyedHost(game, wiring);
    return true;
}

// ── Host ──────────────────────────────────────────────────────────────────────────────────────────

// Listen on the port the setup screen's entry holds - 0 asks the operating system to pick one - with the rules the
// Game Rules page set: for a game, to its waiting screen; for a room, seating at most max players and run as the
// mode the page reads - a Series of the games it holds - to its lobby. A port that cannot be taken keeps the page,
// reading cannot host here.
void startHosting(GameContext& game, const ConnectWiring& wiring) {
    ConnectState&                    ui   = game.connect;
    const auto                       port = static_cast<std::uint16_t>(ui.port.value);
    const std::optional<HostStarted> started =
        ui.hostingRoom ? (wiring.hostRoom ? wiring.hostRoom(textFieldValue(ui.password), port,
                                                            static_cast<int>(ui.maxPlayers.value), ui.roomKind,
                                                            static_cast<int>(ui.games.value))
                                          : std::nullopt)
                       : (wiring.host ? wiring.host(textFieldValue(ui.password), port) : std::nullopt);
    if (!started) {
        ui.status = ConnectStatus::CANNOT_HOST;
        return;
    }
    game.flow.twoPlayerRules = ui.rules;

    if (ui.hostingRoom) {
        game.room.reset();
        game.room.inRoom     = true;
        game.room.hosting    = true;
        game.room.maxPlayers = static_cast<int>(ui.maxPlayers.value);
        game.room.kind       = ui.roomKind;
        game.room.games      = static_cast<int>(ui.games.value);
        ui.hostPort          = started->port;
        ui.joinerKnocking    = false;
        ui.status            = ConnectStatus::WAITING;
        cue(game, SquareSfxId::CHANGE_SCREEN);
        enter(game, GameState::ROOM_LOBBY);
        return;
    }

    ui.hostPort         = started->port;
    ui.joinerKnocking   = false;
    ui.joinerConfirmed  = false;
    ui.handshakeClocked = false;
    ui.status           = ConnectStatus::WAITING;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    enter(game, GameState::HOST_WAITING);
}

// Left is open, Right is a password. A press on the value already held is an end stop.
void setHostKeyed(GameContext& game, bool keyed) {
    if (game.connect.hostKeyed == keyed) {
        return;
    }
    game.connect.hostKeyed = keyed;
    cue(game, SquareSfxId::TINK);
}

// ── Game rules ────────────────────────────────────────────────────────────────────────────────────

// The Game Rules page for the setup screen that is up, the cursor on the ghost piece and nothing said yet.
void openGameRules(GameContext& game) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    game.connect.rulesRow = GameRulesRow::GHOST;
    game.connect.status   = ConnectStatus::IDLE;
    enter(game, GameState::GAME_RULES);
}

// The mouse on the Game Rules page. The right button in an entered number puts its value back and leaves it; a
// click on the back arrow, or the right button with nothing entered, goes back to the setup screen whatever is
// entered. A click on an entered number is the number's, a click on the wins' or the games' row enters it, a
// click on the ghost row gives the rule its other value, a click on one of the room's mode arrows steps the mode
// and elsewhere on its row puts the cursor there, and a click on `start hosting` starts hosting. Returns whether
// one of its buttons was the frame's.
bool rulesPointerFrame(GameContext& game, const ConnectWiring& wiring);

// Back to the setup screen the page was opened from, the cursor on `set game rules`, whatever is entered.
void leaveGameRules(GameContext& game) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    game.connect.hostRow = HostSetupRow::RULES;
    game.connect.status  = ConnectStatus::IDLE;
    enter(game, game.connect.hostingRoom ? GameState::HOST_ROOM_SETUP : GameState::HOST_SETUP);
}

// Back to the connection menu from a setup screen, the cursor on the row that opened it.
void leaveHostSetup(GameContext& game) {
    returnToConnectMenu(game, game.connect.hostingRoom ? ConnectMenuRow::HOST_ROOM : ConnectMenuRow::HOST_GAME);
}

// Left is off, Right is on. A press on the value already held is an end stop.
void setGhostRule(GameContext& game, bool on) {
    if (game.connect.rules.ghost == on) {
        return;
    }
    game.connect.rules.ghost = on;
    cue(game, SquareSfxId::TINK);
}

// Step the room's mode a place through kRoomModeOrder, -1 toward series and +1 toward endless. Beyond either
// end is an end stop. A mode with no games takes the cursor off the games row.
void stepRoomKind(GameContext& game, int delta) {
    ConnectState&  ui    = game.connect;
    const auto     at    = std::ranges::find(kRoomModeOrder, ui.roomKind);
    const auto     index = static_cast<int>(at - kRoomModeOrder.begin()) + delta;
    if (index < 0 || index >= static_cast<int>(kRoomModeOrder.size())) {
        return;
    }
    ui.roomKind = kRoomModeOrder[static_cast<std::size_t>(index)];
    if (!gameRulesRowShown(ui.rulesRow, ui.hostingRoom, ui.roomKind)) {
        ui.rulesRow     = GameRulesRow::MODE;
        ui.fieldEntered = false;
    }
    cue(game, SquareSfxId::TINK);
}

// The mouse on the host's setup screens, as directPointerFrame. A click on an entered number is the number's, a
// click on its row enters it, a click on `mode` gives the mode its other value, and a click on `set game rules`
// opens the Game Rules page.
bool hostPointerFrame(GameContext& game) {
    ConnectState&       ui    = game.connect;
    const PointerState& mouse = game.joypad.pointer;
    if (rightClickLeavesField(game)) {
        return true;
    }
    if (mouseGoesBack(mouse)) {
        leaveHostSetup(game);
        return true;
    }
    if (clickEnteredEntry(game, enteredEntry(game), entryLayout(ui, game.flow.gameState))) {
        ui.pointedRow.reset();
        return true;
    }
    std::optional<HostSetupRow> over = layout::hostSetupRowAt(mouse.cursor.x, mouse.cursor.y, ui.hostingRoom);
    if (over && !hostSetupRowSelectable(*over, ui.hostingRoom)) {
        over.reset();
    }
    const HostSetupRow was = ui.hostRow;
    if (!mouseOnRow(game, ui.hostRow, over)) {
        return false;
    }
    if (NumberEntry* entry = rowEntry(ui, game.flow.gameState)) {
        if (!(ui.fieldEntered && was == ui.hostRow)) {
            clickEntryRow(game, ui.fieldEntered, *entry, entryLayout(ui, game.flow.gameState));
        }
        return true;
    }
    if (clickRow(game, was == ui.hostRow, layout::fieldAt(layout::hostPasswordFieldY(ui.hostingRoom)))) {
        return false;
    }
    switch (ui.hostRow) {
        case HostSetupRow::MODE:
            setHostKeyed(game, !ui.hostKeyed);
            return true;
        case HostSetupRow::PASSWORD:  // dimmed while the mode is open
        case HostSetupRow::PORT:
        case HostSetupRow::MAX_PLAYERS:
            return false;
        case HostSetupRow::RULES:
            break;
    }
    openGameRules(game);
    return true;
}

bool rulesPointerFrame(GameContext& game, const ConnectWiring& wiring) {
    ConnectState&       ui    = game.connect;
    const PointerState& mouse = game.joypad.pointer;
    if (rightClickLeavesField(game)) {
        return true;
    }
    if (mouseGoesBack(mouse)) {
        leaveGameRules(game);
        return true;
    }
    if (clickEnteredEntry(game, enteredEntry(game), entryLayout(ui, game.flow.gameState))) {
        ui.pointedRow.reset();
        return true;
    }
    std::optional<GameRulesRow> over = layout::gameRulesRowAt(mouse.cursor.x, mouse.cursor.y, ui.hostingRoom);
    if (over && !gameRulesRowSelectable(*over, ui.hostingRoom, ui.roomKind)) {
        over.reset();
    }
    const GameRulesRow was = ui.rulesRow;
    if (!mouseOnRow(game, ui.rulesRow, over)) {
        return false;
    }
    switch (ui.rulesRow) {
        case GameRulesRow::GHOST:
            ui.fieldEntered = false;
            setGhostRule(game, !ui.rules.ghost);  // a click gives the rule its other value
            return true;
        case GameRulesRow::WINS:
        case GameRulesRow::GAMES:
            if (!(ui.fieldEntered && was == ui.rulesRow)) {
                clickEntryRow(game, ui.fieldEntered, *rowEntry(ui, game.flow.gameState),
                              entryLayout(ui, game.flow.gameState));
            }
            return true;
        case GameRulesRow::MODE:
            ui.fieldEntered = false;
            if (const int step = render::selectorArrowAt(layout::selectorAt(layout::gameRulesRowY(GameRulesRow::MODE)),
                                                         mouse.cursor.x, mouse.cursor.y, layout::kRowMargin);
                step != 0) {
                stepRoomKind(game, step);
            }
            return true;
        case GameRulesRow::START:
            break;
    }
    startHosting(game, wiring);
    return true;
}

}  // namespace

std::uint32_t dialBackoffTicks(int attempt, std::uint32_t seed) {
    const std::chrono::milliseconds wait = net::backoffDelay(attempt, {.seed = seed});
    const auto ms = static_cast<std::uint32_t>(wait.count());
    return (ms * kTicksPerSecond + 999U) / 1000U;
}

void openConnectMenu(GameContext& game) {
    game.connect.reset();
    game.connect.mouseHere = mouseHereOnOpening(game.joypad.pointer);
    enter(game, GameState::CONNECT_MENU);
}

void returnToConnectMenu(GameContext& game, ConnectMenuRow row) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    openConnectMenu(game);
    game.connect.menuRow = row;
}

bool connectFieldFocused(const GameContext& game) noexcept {
    return game.connect.fieldEntered && (rowField(game.connect, game.flow.gameState) != nullptr ||
                                         rowEntry(game.connect, game.flow.gameState) != nullptr);
}

void connectMenu(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;
    if (ui.tick == 1) {
        // What an earlier match left behind: a host goes on listening after its joiner has gone, and
        // a transport that is listening never reads the answer to a dial.
        if (wiring.stopHosting) wiring.stopHosting();
        if (wiring.cancelDial) wiring.cancelDial();
    }
    if (menuPointerFrame(game, wiring)) {
        return;
    }
    if (pressed(game, Action::MenuUp)) {
        walkMenu(game, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkMenu(game, +1);
    } else if (pressed(game, Action::Confirm) || pressed(game, Action::Start)) {
        openMenuRow(game, wiring);
    } else if (pressed(game, Action::Back)) {
        leaveMenu(game);
    }
}

void connectDirect(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    if (directPointerFrame(game, wiring)) {
        return;
    }
    ConnectState& ui = game.connect;
    if (TextField* field = enteredField(game)) {
        switch (textFieldFrame(game, *field)) {
            case TextFieldResult::EDITING:
                return;
            case TextFieldResult::FINISHED:
                dialAddress(game, wiring);
                return;
            case TextFieldResult::NEXT_FIELD:
                ui.fieldEntered = false;
                nextRow(game, ui.directRow, kDirectRows);
                return;
            case TextFieldResult::BACKED_OUT:
                leaveField(game, *field);
                return;
        }
    }
    if (pressed(game, Action::Start)) {
        dialAddress(game, wiring);
    } else if (pressed(game, Action::NextField)) {
        nextRow(game, ui.directRow, kDirectRows);
    } else if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.directRow, kDirectRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.directRow, kDirectRows, +1);
    } else if (pressed(game, Action::Confirm)) {
        if (rowField(ui, game.flow.gameState)) {
            enterField(game);
        } else {
            dialAddress(game, wiring);
        }
    } else if (pressed(game, Action::Back)) {
        leaveDirect(game, wiring);
    }
}

void connectSearch(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    searchTick(game, wiring);
    if (game.flow.gameState != GameState::CONNECT_SEARCH) {
        return;  // an open host answered its dial
    }

    ConnectState& ui = game.connect;
    if (rightClickLeavesField(game)) {
        return;
    }
    if (mouseGoesBack(game.joypad.pointer)) {
        leaveSearch(game, wiring);
        return;
    }
    if (!keyedHostFound(ui)) {
        // No rows to walk: B is the only press.
        if (pressed(game, Action::Back)) {
            leaveSearch(game, wiring);
        }
        return;
    }
    if (searchPointerFrame(game, wiring)) {
        return;
    }

    if (TextField* field = enteredField(game)) {
        switch (textFieldFrame(game, *field)) {
            case TextFieldResult::EDITING:
                return;
            case TextFieldResult::FINISHED:
                dialKeyedHost(game, wiring);
                return;
            case TextFieldResult::NEXT_FIELD:
                ui.fieldEntered = false;
                nextRow(game, ui.searchRow, kSearchRows);
                return;
            case TextFieldResult::BACKED_OUT:
                leaveField(game, *field);
                return;
        }
    }
    if (pressed(game, Action::Start)) {
        dialKeyedHost(game, wiring);
    } else if (pressed(game, Action::NextField)) {
        nextRow(game, ui.searchRow, kSearchRows);
    } else if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.searchRow, kSearchRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.searchRow, kSearchRows, +1);
    } else if (pressed(game, Action::Confirm)) {
        if (rowField(ui, game.flow.gameState)) {
            enterField(game);
        } else {
            dialKeyedHost(game, wiring);
        }
    } else if (pressed(game, Action::Back)) {
        leaveSearch(game, wiring);
    }
}

void hostSetup(GameContext& game, const ConnectWiring&) {
    beginFrame(game);
    if (hostPointerFrame(game)) {
        return;
    }

    ConnectState& ui = game.connect;
    if (TextField* field = enteredField(game)) {
        switch (textFieldFrame(game, *field)) {
            case TextFieldResult::EDITING:
                return;
            case TextFieldResult::FINISHED:
                openGameRules(game);
                return;
            case TextFieldResult::NEXT_FIELD:
                ui.fieldEntered = false;
                nextHostRow(game);
                return;
            case TextFieldResult::BACKED_OUT:
                leaveField(game, *field);
                return;
        }
    }
    if (NumberEntry* entry = enteredEntry(game)) {
        const bool start = pressed(game, Action::Start);
        switch (entryFrame(game, *entry)) {
            case NumberEntryResult::KEPT:
                if (start) openGameRules(game);  // Start still goes on from a number
                return;
            case NumberEntryResult::NEXT_FIELD:
                nextHostRow(game);
                return;
            case NumberEntryResult::EDITING:
            case NumberEntryResult::RESTORED:
                return;
        }
    }
    if (pressed(game, Action::Start)) {
        openGameRules(game);
    } else if (pressed(game, Action::NextField)) {
        nextHostRow(game);
    } else if (pressed(game, Action::MenuUp)) {
        walkHostRow(game, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkHostRow(game, +1);
    } else if (ui.hostRow == HostSetupRow::MODE && pressed(game, Action::MenuLeft)) {
        setHostKeyed(game, false);
    } else if (ui.hostRow == HostSetupRow::MODE && pressed(game, Action::MenuRight)) {
        setHostKeyed(game, true);
    } else if (pressed(game, Action::Confirm) && rowField(ui, game.flow.gameState)) {
        enterField(game);
    } else if (NumberEntry* entry = rowEntry(ui, game.flow.gameState); entry && pressed(game, Action::Confirm)) {
        enterEntryRow(game, ui.fieldEntered, *entry);
    } else if (ui.hostRow == HostSetupRow::RULES && pressed(game, Action::Confirm)) {
        openGameRules(game);
    } else if (pressed(game, Action::Back)) {
        leaveHostSetup(game);
    }
}

void hostWaiting(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;

    if (ui.joinerKnocking) {
        raiseHostApproval(game, GameState::HOST_WAITING);
        return;
    }
    if (goesBack(game)) {
        stopHostingToGameRules(game, wiring);
        return;
    }

    if (game.link.linked) {
        // Start hosting was the first press, so the host clocks the handshake: once, the tick it holds
        // the joiner's own yes. The answer elects this copy the master, and both copies go on.
        if (!ui.handshakeClocked) {
            ui.status = ConnectStatus::LINKED;
            if (ui.joinerConfirmed) {
                startHandshake(game);
                ui.handshakeClocked = true;
            }
            return;
        }
        if (game.multiplayer.transferCompleted != 0) {
            if (game.multiplayer.role == SerialRole::MASTER) {
                launchMultiplayer(game);
                return;
            }
            // The wait ran out with no answer: the joiner is clocked afresh.
            game.multiplayer.transferCompleted = 0;
            ui.handshakeClocked                = false;
            ui.status                          = ConnectStatus::DROPPED;
        }
        return;
    }

    // The joiner this copy accepted has gone before the handshake finished, by its player's B or on its
    // own: say so, and wait for the next.
    if (ui.handshakeClocked || ui.status == ConnectStatus::LINKED) {
        ui.handshakeClocked = false;
        ui.status           = ConnectStatus::DROPPED;
    }
    if ((ui.tick - 1) % kAnnounceEveryTicks == 0 && wiring.announce) {
        wiring.announce();
    }
}

void gameRules(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;
    if (rulesPointerFrame(game, wiring)) {
        // the mouse took the frame
    } else if (NumberEntry* entry = enteredEntry(game)) {
        const bool start = pressed(game, Action::Start);
        switch (entryFrame(game, *entry)) {
            case NumberEntryResult::KEPT:
                if (start) {
                    if (!ui.hostingRoom) {
                        ui.rules.wins = static_cast<std::uint8_t>(ui.wins.value);
                    }
                    startHosting(game, wiring);  // Start still hosts from the wins or the games
                }
                break;
            case NumberEntryResult::NEXT_FIELD:
                nextRowWhere(game, ui.rulesRow, kGameRulesRows, rulesRowsOf(ui));
                break;
            case NumberEntryResult::EDITING:
            case NumberEntryResult::RESTORED:
                break;
        }
    } else if (pressed(game, Action::Start)) {
        startHosting(game, wiring);
    } else if (pressed(game, Action::MenuUp)) {
        walkRowWhere(game, ui.rulesRow, kGameRulesRows, -1, rulesRowsOf(ui));
    } else if (pressed(game, Action::MenuDown)) {
        walkRowWhere(game, ui.rulesRow, kGameRulesRows, +1, rulesRowsOf(ui));
    } else if (pressed(game, Action::NextField)) {
        nextRowWhere(game, ui.rulesRow, kGameRulesRows, rulesRowsOf(ui));
    } else if (ui.rulesRow == GameRulesRow::GHOST && pressed(game, Action::MenuLeft)) {
        setGhostRule(game, false);
    } else if (ui.rulesRow == GameRulesRow::GHOST && pressed(game, Action::MenuRight)) {
        setGhostRule(game, true);
    } else if (ui.rulesRow == GameRulesRow::MODE && pressed(game, Action::MenuLeft)) {
        stepRoomKind(game, -1);
    } else if (ui.rulesRow == GameRulesRow::MODE && pressed(game, Action::MenuRight)) {
        stepRoomKind(game, +1);
    } else if (ui.rulesRow == GameRulesRow::WINS && pressed(game, Action::Confirm)) {
        enterEntryRow(game, ui.fieldEntered, ui.wins);
    } else if (ui.rulesRow == GameRulesRow::GAMES && pressed(game, Action::Confirm)) {
        enterEntryRow(game, ui.fieldEntered, ui.games);
    } else if (ui.rulesRow == GameRulesRow::START && pressed(game, Action::Confirm)) {
        startHosting(game, wiring);
    } else if (pressed(game, Action::Back)) {
        leaveGameRules(game);
    }
    if (!ui.hostingRoom) {
        ui.rules.wins = static_cast<std::uint8_t>(ui.wins.value);
    }
}

void hostApproval(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;

    // The joiner went while the host was deciding.
    if (!ui.joinerKnocking) {
        ui.status = ConnectStatus::DROPPED;
        cue(game, SquareSfxId::CHANGE_SCREEN);
        enter(game, ui.approvalReturn);
        return;
    }

    const auto answer = [&](const std::function<void()>& send, ConnectStatus status) {
        if (send) send();
        ui.joinerKnocking = false;
        ui.status         = status;
        cue(game, SquareSfxId::CHANGE_SCREEN);
        enter(game, ui.approvalReturn);
    };
    const std::optional<bool> clicked = clickedAnswer(game);
    if (pressed(game, Action::Confirm) || clicked == true) {
        ui.joinerConfirmed = false;  // an earlier joiner's yes is not this one's
        answer(wiring.approveJoiner, ConnectStatus::LINKED);
    } else if (goesBack(game) || clicked == false) {
        answer(wiring.declineJoiner, ConnectStatus::WAITING);
    }
}

void joinWaiting(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;

    if (dialEnded(ui.status)) {
        if (ui.status == ConnectStatus::DECLINED) {
            passOverFound(ui);
        }
        backToDialer(game, ui.status);
        return;
    }
    if (game.link.linked) {
        ui.status  = ConnectStatus::LINKED;
        ui.attempt = 0;
        cue(game, SquareSfxId::CHANGE_SCREEN);
        moveTo(game, GameState::JOIN_CONFIRM);
        return;
    }
    if (goesBack(game)) {
        giveUpHost(game, wiring);
    }
}

void joinConfirm(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;

    if (!game.link.linked) {
        backToDialer(game, ConnectStatus::DROPPED);
        return;
    }
    if (!ui.joinConfirmed) {
        const std::optional<bool> clicked = clickedAnswer(game);
        if (pressed(game, Action::Confirm) || clicked == true) {
            if (wiring.confirmJoin) wiring.confirmJoin();
            // Nothing the cable completed before this is the host's handshake.
            game.multiplayer.transferCompleted = 0;
            ui.joinConfirmed                   = true;
            cue(game, SquareSfxId::TINK);
        } else if (goesBack(game) || clicked == false) {
            giveUpHost(game, wiring);
        }
        return;
    }

    // A room seats this copy once its yes has reached the host, and its lobby takes over from here.
    if (game.room.inRoom) {
        if (ui.joinedFrom == GameState::CONNECT_SEARCH && wiring.stopSearch) {
            wiring.stopSearch();
        }
        cue(game, SquareSfxId::CHANGE_SCREEN);
        moveTo(game, GameState::ROOM_LOBBY);
        return;
    }

    // Both have said yes: the host's handshake elects this copy the slave, and both copies go on.
    if (game.multiplayer.transferCompleted == 0) {
        return;
    }
    if (game.multiplayer.role != SerialRole::SLAVE) {
        game.multiplayer.transferCompleted = 0;
        return;
    }
    if (ui.joinedFrom == GameState::CONNECT_SEARCH && wiring.stopSearch) {
        wiring.stopSearch();
    }
    launchMultiplayer(game);
}

void raiseHostApproval(GameContext& game, GameState returnTo) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    game.connect.approvalReturn = returnTo;
    enter(game, GameState::HOST_APPROVAL);
}

void stopHostingToGameRules(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    if (wiring.stopHosting) wiring.stopHosting();
    ui.hostPort = 0;
    ui.status   = ConnectStatus::IDLE;
    ui.rulesRow = GameRulesRow::START;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    enter(game, GameState::GAME_RULES);
}

void hangUpOnHost(GameContext& game, const ConnectWiring& wiring) {
    if (wiring.cancelDial) wiring.cancelDial();
    cue(game, SquareSfxId::CHANGE_SCREEN);
    passOverFound(game.connect);
    backToDialer(game, statusAfterBack(game.connect));
}

void installConnectScreens(GameStateDispatcher& dispatcher, ConnectWiring wiring) {
    const auto install = [&dispatcher, &wiring](GameState state,
                                                void (*handler)(GameContext&, const ConnectWiring&)) {
        dispatcher.setHandler(state, [wiring, handler](GameContext& g) { handler(g, wiring); });
    };
    install(GameState::CONNECT_MENU, connectMenu);
    install(GameState::CONNECT_DIRECT, connectDirect);
    install(GameState::CONNECT_SEARCH, connectSearch);
    install(GameState::HOST_SETUP, hostSetup);
    install(GameState::HOST_ROOM_SETUP, hostSetup);
    install(GameState::HOST_WAITING, hostWaiting);
    install(GameState::GAME_RULES, gameRules);
    install(GameState::HOST_APPROVAL, hostApproval);
    install(GameState::JOIN_WAITING, joinWaiting);
    install(GameState::JOIN_CONFIRM, joinConfirm);
}

}  // namespace kirpich::systems
