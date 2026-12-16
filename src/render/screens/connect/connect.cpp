#include "render/screens/connect/connect.h"

#include <array>
#include <chrono>
#include <cstdint>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "data/sfx.h"                 // SquareSfxId
#include "retropp/input.h"            // actionId
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"            // keyRepeatFire
#include "systems/link_discovery.h"   // kAnnounceEveryTicks
#include "systems/serial_link.h"      // startHandshake
#include "systems/settings_screen.h"  // blinkScreenCursor, kScreenBlinkFrames
#include "systems/text_field.h"
#include "systems/title_screens.h"    // launchMultiplayer

namespace kirpich::systems {

namespace {

namespace net = retropp::net;

// The rows the cursor walks on the menu: `room` is never the cursor's.
constexpr int kMenuWalkRows    = static_cast<int>(ConnectMenuRow::HOST_GAME) + 1;
constexpr int kDirectRows      = static_cast<int>(ConnectDirectRow::CONNECT) + 1;
constexpr int kSearchRows      = static_cast<int>(ConnectSearchRow::CONNECT) + 1;
constexpr int kHostSetupRows   = static_cast<int>(HostSetupRow::START) + 1;
constexpr int kGameOptionsRows = static_cast<int>(GameOptionsRow::GHOST) + 1;
constexpr int kTicksPerSecond  = 60;

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

bool held(const GameContext& game, Action action) {
    return game.joypad.held.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

std::string_view typedText(const GameContext& game) {
    return {game.joypad.typed.begin(), game.joypad.typed.size()};
}

// Into a screen: the cursor shown, the blink armed, and the screen's counts from zero.
void enter(GameContext& game, GameState state) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.connect.tick          = 0;
    game.connect.attempt       = 0;
    game.connect.notBeforeTick = 0;
    game.flow.gameState        = state;
}

// Back to the menu, the cursor on the row that opened the screen being left.
void backToMenu(GameContext& game, ConnectMenuRow row) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    openConnectMenu(game);
    game.connect.menuRow = row;
}

// What every screen does first each frame. A copy on a connect screen offers the SLAVE code to whoever
// clocks it, as a copy at its title does, so the host's handshake finds the joiner's answer staged.
void beginFrame(GameContext& game) {
    blinkScreenCursor(game);
    ++game.connect.tick;
    game.link.staged = static_cast<std::uint8_t>(SerialRole::SLAVE);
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

// A field row's buttons. Up and Down turn the picked place's wheel and Right and Left move the pick, all
// four on the key repeat - a press acts at once, a hold again after 23 frames and every 9 after that;
// A moves the pick forward and B back. Returns whether any of them took the frame.
bool fieldButtons(GameContext& game, TextField& field) {
    struct Repeated {
        Action action;
        int    turn;
        int    move;
    };
    constexpr std::array kRepeated{
        Repeated{Action::MenuUp, +1, 0},
        Repeated{Action::MenuDown, -1, 0},
        Repeated{Action::MenuRight, 0, +1},
        Repeated{Action::MenuLeft, 0, -1},
    };
    for (const Repeated& direction : kRepeated) {
        const bool isPressed = pressed(game, direction.action);
        const bool isHeld    = held(game, direction.action);
        if (!isPressed && !isHeld) {
            continue;
        }
        if (keyRepeatFire(game.flow.keyRepeatTimer, isPressed, isHeld)) {
            if (direction.turn != 0) {
                turnTextField(field, direction.turn);
                cue(game, SquareSfxId::TINK);
            } else {
                moveTextFieldPlace(field, direction.move);
            }
        }
        return true;
    }
    if (pressed(game, Action::Confirm)) {
        moveTextFieldPlace(field, +1);
        return true;
    }
    if (pressed(game, Action::Back)) {
        moveTextFieldPlace(field, -1);
        return true;
    }
    return false;
}

// Whether this frame backs out of the field the cursor is in, to the row above it: Escape, wherever the
// pick stands; B with nowhere further back to go, on the first place or in an empty field; or a
// Backspace with nothing to clear, which is what typeIntoTextField answered (`nothingToClear`).
bool backsOutOfField(const GameContext& game, const TextField& field, bool nothingToClear) {
    return nothingToClear || pressed(game, Action::LeaveField) ||
           (pressed(game, Action::Back) && (field.place == 0 || textFieldValue(field).empty()));
}

// A dial is out or answered: nothing new is dialed over it.
bool dialing(const ConnectState& ui) {
    return ui.status == ConnectStatus::DIALING || ui.status == ConnectStatus::LINKED;
}

// The joiner once it has dialed: accepted by the host, then the host's handshake, then the music
// screen. A joiner that was accepted and is not any more reads as dropped. Returns whether the frame
// left for the music screen.
bool followDial(GameContext& game) {
    ConnectState& ui = game.connect;
    if (game.link.linked) {
        ui.status  = ConnectStatus::LINKED;
        ui.attempt = 0;
        if (game.multiplayer.transferCompleted != 0) {
            if (game.multiplayer.role == SerialRole::SLAVE) {
                launchMultiplayer(game);
                return true;
            }
            game.multiplayer.transferCompleted = 0;
        }
        return false;
    }
    if (ui.status == ConnectStatus::LINKED) {
        ui.status = ConnectStatus::DROPPED;
    }
    return false;
}

net::Status dialThrough(const ConnectWiring& wiring, std::string_view host, std::uint16_t port,
                        std::string_view password) {
    return wiring.dial ? wiring.dial(host, port, password) : net::Status::Unreachable;
}

// ── The menu ──────────────────────────────────────────────────────────────────────────────────────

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
    ui.searchRow = ConnectSearchRow::PASSWORD;
    ui.status    = (wiring.startSearch && wiring.startSearch()) ? ConnectStatus::SEARCHING
                                                                : ConnectStatus::CANNOT_SEARCH;
    enter(game, GameState::CONNECT_SEARCH);
}

void openHostSetup(GameContext& game) {
    ConnectState& ui = game.connect;
    ui.hostKeyed     = false;
    openTextField(ui.password, kPasswordLimit);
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
        case ConnectMenuRow::HOST_ROOM:
            return;  // drawn, never the cursor's
    }
}

// ── Direct ────────────────────────────────────────────────────────────────────────────────────────

void dialAddress(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    if (dialing(ui)) {
        return;
    }
    cue(game, SquareSfxId::TINK);
    const std::optional<net::Endpoint> endpoint = net::parseEndpoint(textFieldValue(ui.address));
    if (!endpoint || endpoint->host.empty() || endpoint->port == 0) {
        ui.status = ConnectStatus::BAD_ADDRESS;
        return;
    }
    ui.status = ConnectStatus::DIALING;
    if (dialThrough(wiring, endpoint->host, endpoint->port, textFieldValue(ui.password)) !=
        net::Status::Ok) {
        ui.status = ConnectStatus::NO_ANSWER;
    }
}

TextField* directField(ConnectState& ui) {
    switch (ui.directRow) {
        case ConnectDirectRow::ADDRESS:  return &ui.address;
        case ConnectDirectRow::PASSWORD: return &ui.password;
        case ConnectDirectRow::CONNECT:  break;
    }
    return nullptr;
}

// ── Search ────────────────────────────────────────────────────────────────────────────────────────

// Dial the host the search heard. Each dial sets the earliest the next may go, growing with the dials
// made since the last link, so a host that does not answer is tried less and less often.
void dialFound(GameContext& game, const ConnectWiring& wiring, std::string_view password) {
    ConnectState& ui = game.connect;
    ui.status        = ConnectStatus::DIALING;
    ui.notBeforeTick = ui.tick + dialBackoffTicks(ui.attempt, wiring.backoffSeed);
    if (ui.attempt < UINT8_MAX) {
        ++ui.attempt;
    }
    if (dialThrough(wiring, foundHostName(*ui.found), ui.found->port, password) != net::Status::Ok) {
        ui.status = ConnectStatus::NO_ANSWER;
        // An open host is tried again only once it is heard again.
        if (!ui.found->keyed) {
            ui.found.reset();
        }
    }
}

bool keyedHostFound(const ConnectState& ui) { return ui.found && ui.found->keyed; }

// Listen, and dial an open host as soon as it is heard and the wait since the last dial has passed. A
// host that wants a password waits for the player.
void searchTick(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    if (ui.status == ConnectStatus::CANNOT_SEARCH || dialing(ui)) {
        return;
    }
    if (wiring.hear) {
        if (const std::optional<FoundHost> heard = wiring.hear()) {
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
    if (!keyedHostFound(ui) || dialing(ui)) {
        return;
    }
    cue(game, SquareSfxId::TINK);
    dialFound(game, wiring, textFieldValue(ui.password));
}

void leaveSearch(GameContext& game, const ConnectWiring& wiring) {
    if (wiring.stopSearch) wiring.stopSearch();
    if (wiring.cancelDial) wiring.cancelDial();
    backToMenu(game, ConnectMenuRow::SEARCH);
}

// ── Host ──────────────────────────────────────────────────────────────────────────────────────────

void startHosting(GameContext& game, const ConnectWiring& wiring) {
    ConnectState& ui = game.connect;
    const std::optional<HostStarted> started =
        wiring.host ? wiring.host(textFieldValue(ui.password)) : std::nullopt;
    if (!started) {
        ui.status = ConnectStatus::CANNOT_HOST;
        return;
    }
    game.flow.twoPlayerRules = ui.rules;

    ui.hostPort         = started->port;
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

bool hostFieldFocused(const ConnectState& ui) {
    return ui.hostRow == HostSetupRow::PASSWORD && ui.hostKeyed;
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

}  // namespace

std::uint32_t dialBackoffTicks(int attempt, std::uint32_t seed) {
    const std::chrono::milliseconds wait = net::backoffDelay(attempt, {.seed = seed});
    const auto ms = static_cast<std::uint32_t>(wait.count());
    return (ms * kTicksPerSecond + 999U) / 1000U;
}

void openConnectMenu(GameContext& game) {
    game.connect.reset();
    enter(game, GameState::CONNECT_MENU);
}

bool textFieldFocused(const GameContext& game) noexcept {
    const ConnectState& ui = game.connect;
    switch (game.flow.gameState) {
        case GameState::CONNECT_DIRECT:
            return ui.directRow != ConnectDirectRow::CONNECT;
        case GameState::CONNECT_SEARCH:
            return keyedHostFound(ui) && ui.searchRow == ConnectSearchRow::PASSWORD;
        case GameState::HOST_SETUP:
            return hostFieldFocused(ui);
        default:
            return false;
    }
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
    if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.menuRow, kMenuWalkRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.menuRow, kMenuWalkRows, +1);
    } else if (pressed(game, Action::Confirm) || pressed(game, Action::Start)) {
        openMenuRow(game, wiring);
    } else if (pressed(game, Action::Back)) {
        cue(game, SquareSfxId::CHANGE_SCREEN);
        game.flow.gameState = GameState::INIT_TITLE_SCREEN;
    }
}

void connectDirect(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    if (followDial(game)) {
        return;
    }
    ConnectState& ui    = game.connect;
    TextField*    field = directField(ui);
    const bool    nothingToClear =
        field != nullptr && typeIntoTextField(*field, typedText(game));

    if (pressed(game, Action::Start)) {
        dialAddress(game, wiring);
        return;
    }
    if (pressed(game, Action::NextField)) {
        nextRow(game, ui.directRow, kDirectRows);
        return;
    }
    const auto leave = [&] {
        if (wiring.cancelDial) wiring.cancelDial();
        backToMenu(game, ConnectMenuRow::DIRECT);
    };
    if (field != nullptr) {
        if (backsOutOfField(game, *field, nothingToClear)) {
            if (ui.directRow == ConnectDirectRow::ADDRESS) {
                leave();
                return;
            }
            // Into the address at its first place, so a Backspace still held clears none of it.
            ui.address.place = 0;
            walkRow(game, ui.directRow, kDirectRows, -1);
            return;
        }
        fieldButtons(game, *field);
        return;
    }
    if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.directRow, kDirectRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.directRow, kDirectRows, +1);
    } else if (pressed(game, Action::Confirm)) {
        dialAddress(game, wiring);
    } else if (pressed(game, Action::Back)) {
        leave();
    }
}

void connectSearch(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    if (followDial(game)) {
        if (wiring.stopSearch) wiring.stopSearch();
        return;
    }
    searchTick(game, wiring);

    ConnectState& ui = game.connect;
    if (!keyedHostFound(ui)) {
        // No rows to walk: B is the only press.
        if (pressed(game, Action::Back)) {
            leaveSearch(game, wiring);
        }
        return;
    }

    const bool onField        = ui.searchRow == ConnectSearchRow::PASSWORD;
    const bool nothingToClear = onField && typeIntoTextField(ui.password, typedText(game));
    if (pressed(game, Action::Start)) {
        dialKeyedHost(game, wiring);
        return;
    }
    if (pressed(game, Action::NextField)) {
        nextRow(game, ui.searchRow, kSearchRows);
        return;
    }
    if (onField) {
        if (backsOutOfField(game, ui.password, nothingToClear)) {
            leaveSearch(game, wiring);
            return;
        }
        fieldButtons(game, ui.password);
        return;
    }
    if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.searchRow, kSearchRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.searchRow, kSearchRows, +1);
    } else if (pressed(game, Action::Confirm)) {
        dialKeyedHost(game, wiring);
    } else if (pressed(game, Action::Back)) {
        leaveSearch(game, wiring);
    }
}

void hostSetup(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui             = game.connect;
    const bool    onField        = hostFieldFocused(ui);
    const bool    nothingToClear = onField && typeIntoTextField(ui.password, typedText(game));

    if (pressed(game, Action::Start)) {
        if (ui.hostRow == HostSetupRow::OPTIONS) {
            openGameOptions(game);
        } else {
            startHosting(game, wiring);
        }
        return;
    }
    if (pressed(game, Action::NextField)) {
        nextRow(game, ui.hostRow, kHostSetupRows);
        return;
    }
    if (onField) {
        if (backsOutOfField(game, ui.password, nothingToClear)) {
            walkRow(game, ui.hostRow, kHostSetupRows, -1);
            return;
        }
        fieldButtons(game, ui.password);
        return;
    }
    if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.hostRow, kHostSetupRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.hostRow, kHostSetupRows, +1);
    } else if (ui.hostRow == HostSetupRow::MODE && pressed(game, Action::MenuLeft)) {
        setHostKeyed(game, false);
    } else if (ui.hostRow == HostSetupRow::MODE && pressed(game, Action::MenuRight)) {
        setHostKeyed(game, true);
    } else if (ui.hostRow == HostSetupRow::OPTIONS && pressed(game, Action::Confirm)) {
        openGameOptions(game);
    } else if (ui.hostRow == HostSetupRow::START && pressed(game, Action::Confirm)) {
        startHosting(game, wiring);
    } else if (pressed(game, Action::Back)) {
        backToMenu(game, ConnectMenuRow::HOST_GAME);
    }
}

void hostWaiting(GameContext& game, const ConnectWiring& wiring) {
    beginFrame(game);
    ConnectState& ui = game.connect;

    if (pressed(game, Action::Back)) {
        if (wiring.stopHosting) wiring.stopHosting();
        ui.hostPort = 0;
        ui.status   = ConnectStatus::IDLE;
        cue(game, SquareSfxId::CHANGE_SCREEN);
        enter(game, GameState::HOST_SETUP);
        return;
    }

    if (game.link.linked) {
        // Start hosting was the first press, so the host clocks the handshake: the tick a joiner is
        // accepted, once. Its answer elects this copy the master, and both copies go on.
        if (!ui.handshakeClocked) {
            startHandshake(game);
            ui.handshakeClocked = true;
            ui.status           = ConnectStatus::LINKED;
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

    // A joiner that was accepted has gone before the handshake finished: say so, and wait for the next.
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
    ConnectState& ui = game.connect;
    if (pressed(game, Action::MenuUp)) {
        walkRow(game, ui.optionsRow, kGameOptionsRows, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walkRow(game, ui.optionsRow, kGameOptionsRows, +1);
    } else if (ui.optionsRow == GameOptionsRow::GHOST && pressed(game, Action::MenuLeft)) {
        setGhostRule(game, false);
    } else if (ui.optionsRow == GameOptionsRow::GHOST && pressed(game, Action::MenuRight)) {
        setGhostRule(game, true);
    } else if (pressed(game, Action::Back)) {
        cue(game, SquareSfxId::CHANGE_SCREEN);
        ui.hostRow = HostSetupRow::OPTIONS;
        enter(game, GameState::HOST_SETUP);
    }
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
}

}  // namespace kirpich::systems
