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
#include "systems/back_button.h"
#include "systems/game_state_dispatcher.h"
#include "systems/link_discovery.h"   // kAnnounceEveryTicks
#include "systems/serial_link.h"      // startHandshake
#include "systems/settings_screen.h"  // blinkScreenCursor, kScreenBlinkFrames
#include "systems/text_field.h"
#include "systems/title_screens.h"    // launchMultiplayer

namespace kirpich::systems {

namespace {

namespace net    = retropp::net;
namespace layout = render::connect;

constexpr int kMenuRows        = static_cast<int>(ConnectMenuRow::SETTINGS) + 1;
constexpr int kDirectRows      = static_cast<int>(ConnectDirectRow::CONNECT) + 1;
constexpr int kSearchRows      = static_cast<int>(ConnectSearchRow::CONNECT) + 1;
constexpr int kHostSetupRows   = static_cast<int>(HostSetupRow::START) + 1;
constexpr int kGameOptionsRows = static_cast<int>(GameOptionsRow::GHOST) + 1;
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

// Put the cursor on the row the mouse is over, shown at once: when it has moved onto it, or been clicked there. A field
// that has been entered keeps the cursor until a click, so a nudge of the mouse does not send what is being typed
// elsewhere. Returns whether the left button was pressed on a row.
template <typename Row>
bool mouseOnRow(GameContext& game, Row& row, std::optional<Row> over) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen || !over || !(mouse.clicked || (mouse.moved && !connectFieldFocused(game)))) {
        return false;
    }
    row                        = *over;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    return mouse.clicked;
}

// A click on a field that stands at `layout`. On one of the picked place's arrows, which are there while the cursor was
// already on the field, it turns that place; on a place, it puts the pick there.
void clickField(GameContext& game, TextField& field, const render::TextFieldLayout& layout, bool focused) {
    const retropp::Vec2i at = game.joypad.pointer.cursor;
    if (const int turn = focused ? render::textFieldArrowAt(layout, field.place, at.x, at.y) : 0; turn != 0) {
        turnTextField(field, turn);
        cue(game, SquareSfxId::TINK);
    } else if (const auto place = render::textFieldPlaceAt(layout, field.limit, at.x, at.y)) {
        pickTextFieldPlace(field, *place);
    }
}

bool keyedHostFound(const ConnectState& ui) { return ui.found && ui.found->keyed; }

// ── The fields ────────────────────────────────────────────────────────────────────────────────────

// The field on the row the cursor stands on, on the screen `state` is, or nothing: the direct screen's address
// and password, the search screen's password once a host that wants one is found, the setup screen's password
// while its mode is password, and its port.
const TextField* rowField(const ConnectState& ui, GameState state) {
    switch (state) {
        case GameState::CONNECT_DIRECT:
            return ui.directRow == ConnectDirectRow::ADDRESS    ? &ui.address
                   : ui.directRow == ConnectDirectRow::PASSWORD ? &ui.password
                                                                : nullptr;
        case GameState::CONNECT_SEARCH:
            return keyedHostFound(ui) && ui.searchRow == ConnectSearchRow::PASSWORD ? &ui.password : nullptr;
        case GameState::HOST_SETUP:
            return ui.hostRow == HostSetupRow::PORT                       ? &ui.port
                   : ui.hostRow == HostSetupRow::PASSWORD && ui.hostKeyed ? &ui.password
                                                                          : nullptr;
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

// A or a click enters the field on the cursor's row, its pick blinking where it was left.
void enterField(GameContext& game) {
    game.connect.fieldEntered  = true;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    cue(game, SquareSfxId::TINK);
}

// Out of the field, the cursor kept on its row. A Backspace still held from emptying it does nothing when the
// field is entered again until it is let go.
void leaveField(GameContext& game, TextField& field) {
    game.connect.fieldEntered = false;
    ignoreHeldBackspace(field);
    cue(game, SquareSfxId::TINK);
}

// The right button goes back one step, as B does, and in an entered field the step back is out of the field: a right
// click there leaves it, the cursor kept on its row. The back arrow is no step back but the way off the screen, and
// leaves it whatever is entered. Answers whether the right click left a field.
bool rightClickLeavesField(GameContext& game) {
    const PointerState& mouse = game.joypad.pointer;
    TextField*          field = enteredField(game);
    if (!field || !mouse.onScreen || !mouse.rightClicked) {
        return false;
    }
    leaveField(game, *field);
    return true;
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
    clickField(game, *field, layout, ui.fieldEntered && sameRow);
    ui.fieldEntered = true;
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
void giveUpHost(GameContext& game, const ConnectWiring& wiring) {
    if (wiring.cancelDial) wiring.cancelDial();
    cue(game, SquareSfxId::CHANGE_SCREEN);
    passOverFound(game.connect);
    backToDialer(game, statusAfterBack(game.connect));
}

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

void openHostSetup(GameContext& game) {
    ConnectState& ui = game.connect;
    ui.hostKeyed     = false;
    openTextField(ui.password, kPasswordLimit);
    openTextField(ui.port, kPortLimit, kPortWheel);
    ui.rules   = {};
    ui.hostRow = HostSetupRow::MODE;
    ui.status  = ConnectStatus::IDLE;
    enter(game, GameState::HOST_SETUP);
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
            openHostSetup(game);
            return;
        case ConnectMenuRow::PROFILE:
            openProfile(game);
            return;
        case ConnectMenuRow::JOIN_TOURNAMENT:
        case ConnectMenuRow::HOST_ROOM:
        case ConnectMenuRow::HOST_TOURNAMENT:
        case ConnectMenuRow::SETTINGS:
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

// The port the host's field asks for. Empty is 0, the operating system's pick, and so is a typed 0, which is what a
// listen does with it. A run of digits up to 65535 is that port. Anything else - a space between digits, a number
// past 65535 - is no port.
std::optional<std::uint16_t> hostPortValue(const TextField& port) {
    const std::string_view value = textFieldValue(port);
    std::uint32_t          number = 0;
    for (const char c : value) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        number = number * 10 + static_cast<std::uint32_t>(c - '0');
    }
    if (number > UINT16_MAX) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(number);
}

void startHosting(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    const std::optional<std::uint16_t> port = hostPortValue(ui.port);
    if (!port) {
        ui.status = ConnectStatus::BAD_PORT;
        return;
    }
    const std::optional<HostStarted> started =
        wiring.host ? wiring.host(textFieldValue(ui.password), *port) : std::nullopt;
    if (!started) {
        ui.status = ConnectStatus::CANNOT_HOST;
        return;
    }
    game.flow.twoPlayerRules = ui.rules;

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

// ── Game options ──────────────────────────────────────────────────────────────────────────────────

void openGameOptions(GameContext& game) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    game.connect.optionsRow = GameOptionsRow::GHOST;
    enter(game, GameState::GAME_OPTIONS);
}

// Left is off, Right is on. A press on the value already held is an end stop.
void setGhostRule(GameContext& game, bool on) {
    if (game.connect.rules.ghost == on) {
        return;
    }
    game.connect.rules.ghost = on;
    cue(game, SquareSfxId::TINK);
}

// The mouse on the host's setup screen, as directPointerFrame. A click on `mode` gives it its other value.
bool hostPointerFrame(GameContext& game, const ConnectWiring& wiring) {
    ConnectState&       ui    = game.connect;
    const PointerState& mouse = game.joypad.pointer;
    if (rightClickLeavesField(game)) {
        return true;
    }
    if (mouseGoesBack(mouse)) {
        returnToConnectMenu(game, ConnectMenuRow::HOST_GAME);
        return true;
    }
    const HostSetupRow was = ui.hostRow;
    if (!mouseOnRow(game, ui.hostRow, layout::hostSetupRowAt(mouse.cursor.x, mouse.cursor.y))) {
        return false;
    }
    const render::TextFieldLayout field = ui.hostRow == HostSetupRow::PORT
                                              ? layout::portField()
                                              : layout::fieldAt(layout::kHostPasswordFieldY);
    if (clickRow(game, was == ui.hostRow, field)) {
        return false;
    }
    switch (ui.hostRow) {
        case HostSetupRow::MODE:
            setHostKeyed(game, !ui.hostKeyed);
            return true;
        case HostSetupRow::PASSWORD:  // dimmed while the mode is open
        case HostSetupRow::PORT:
            return false;
        case HostSetupRow::OPTIONS:
            openGameOptions(game);
            return true;
        case HostSetupRow::START:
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
    return game.connect.fieldEntered && rowField(game.connect, game.flow.gameState) != nullptr;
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

void hostSetup(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    if (hostPointerFrame(game, wiring)) {
        return;
    }

    ConnectState& ui = game.connect;
    if (TextField* field = enteredField(game)) {
        switch (textFieldFrame(game, *field)) {
            case TextFieldResult::EDITING:
                return;
            case TextFieldResult::FINISHED:
                startHosting(game, wiring);
                return;
            case TextFieldResult::NEXT_FIELD:
                ui.fieldEntered = false;
                nextRow(game, ui.hostRow, kHostSetupRows);
                return;
            case TextFieldResult::BACKED_OUT:
                leaveField(game, *field);
                return;
        }
    }
    if (pressed(game, Action::Start)) {
        if (ui.hostRow == HostSetupRow::OPTIONS) {
            openGameOptions(game);
        } else {
            startHosting(game, wiring);
        }
    } else if (pressed(game, Action::NextField)) {
        nextRow(game, ui.hostRow, kHostSetupRows);
    } else if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.hostRow, kHostSetupRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.hostRow, kHostSetupRows, +1);
    } else if (ui.hostRow == HostSetupRow::MODE && pressed(game, Action::MenuLeft)) {
        setHostKeyed(game, false);
    } else if (ui.hostRow == HostSetupRow::MODE && pressed(game, Action::MenuRight)) {
        setHostKeyed(game, true);
    } else if (pressed(game, Action::Confirm) && rowField(ui, game.flow.gameState)) {
        enterField(game);
    } else if (ui.hostRow == HostSetupRow::OPTIONS && pressed(game, Action::Confirm)) {
        openGameOptions(game);
    } else if (ui.hostRow == HostSetupRow::START && pressed(game, Action::Confirm)) {
        startHosting(game, wiring);
    } else if (pressed(game, Action::Back)) {
        returnToConnectMenu(game, ConnectMenuRow::HOST_GAME);
    }
}

void hostWaiting(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;

    if (ui.joinerKnocking) {
        cue(game, SquareSfxId::CHANGE_SCREEN);
        enter(game, GameState::HOST_APPROVAL);
        return;
    }
    if (goesBack(game)) {
        if (wiring.stopHosting) wiring.stopHosting();
        ui.hostPort = 0;
        ui.status   = ConnectStatus::IDLE;
        cue(game, SquareSfxId::CHANGE_SCREEN);
        enter(game, GameState::HOST_SETUP);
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

void gameOptions(GameContext& game, const ConnectWiring&) {
    beginFrame(game);
    ConnectState&       ui    = game.connect;
    const PointerState& mouse = game.joypad.pointer;
    if (mouseOnRow(game, ui.optionsRow, layout::gameOptionsRowAt(mouse.cursor.x, mouse.cursor.y))) {
        setGhostRule(game, !ui.rules.ghost);  // a click gives the rule its other value
    } else if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.optionsRow, kGameOptionsRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.optionsRow, kGameOptionsRows, +1);
    } else if (ui.optionsRow == GameOptionsRow::GHOST && pressed(game, Action::MenuLeft)) {
        setGhostRule(game, false);
    } else if (ui.optionsRow == GameOptionsRow::GHOST && pressed(game, Action::MenuRight)) {
        setGhostRule(game, true);
    } else if (goesBack(game)) {
        cue(game, SquareSfxId::CHANGE_SCREEN);
        ui.hostRow = HostSetupRow::OPTIONS;
        enter(game, GameState::HOST_SETUP);
    }
}

void hostApproval(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;

    // The joiner went while the host was deciding.
    if (!ui.joinerKnocking) {
        ui.status = ConnectStatus::DROPPED;
        cue(game, SquareSfxId::CHANGE_SCREEN);
        enter(game, GameState::HOST_WAITING);
        return;
    }

    const auto answer = [&](const std::function<void()>& send, ConnectStatus status) {
        if (send) send();
        ui.joinerKnocking = false;
        ui.status         = status;
        cue(game, SquareSfxId::CHANGE_SCREEN);
        enter(game, GameState::HOST_WAITING);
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

void installConnectScreens(GameStateDispatcher& dispatcher, ConnectWiring wiring) {
    const auto install = [&dispatcher, &wiring](GameState state,
                                                void (*handler)(GameContext&, const ConnectWiring&)) {
        dispatcher.setHandler(state, [wiring, handler](GameContext& g) { handler(g, wiring); });
    };
    install(GameState::CONNECT_MENU, connectMenu);
    install(GameState::CONNECT_DIRECT, connectDirect);
    install(GameState::CONNECT_SEARCH, connectSearch);
    install(GameState::HOST_SETUP, hostSetup);
    install(GameState::HOST_WAITING, hostWaiting);
    install(GameState::GAME_OPTIONS, gameOptions);
    install(GameState::HOST_APPROVAL, hostApproval);
    install(GameState::JOIN_WAITING, joinWaiting);
    install(GameState::JOIN_CONFIRM, joinConfirm);
}

}  // namespace kirpich::systems
