#pragma once

// The game-state dispatcher: the per-state handler table and the frame's shape. The engine's run loop
// calls tick() once per sim tick, and each call is one frame of the game. The heart of the frame is the
// dispatch - read the current game state, run its handler - wrapped by the fixed beats the original runs
// around it (MainLoop, tetris.asm:386-421): sample the joypad before, then tick the audio driver, check
// the four-button soft-reset chord, and count the two frame timers down after. Every gameplay, menu,
// demo and scene behavior is a handler in the table. Pacing and the loop back are the engine run
// loop's. See docs/contracts/dispatcher.md.

#include <array>
#include <cstddef>
#include <functional>
#include <string_view>

#include <kirpich/game_state.h>

#include "retropp/input.h"  // ActionSet
#include "systems/game_context.h"
#include "systems/input.h"  // InputSystem, PointerState

namespace kirpich::systems {

// The dispatch table covers every game state, indexed by the state byte itself: the 54 labeled
// cartridge states ($00-$35, contiguous) and the port's own screens from $40 up. The slots between
// them name nothing and keep the default handler, as does $36 - the original's pointer table has a
// 55th entry there holding a raw address rather than a handler, a dispatch over-read and not a state
// (see include/kirpich/game_state.h).
inline constexpr std::size_t kGameStateCount = 0x72;

// The frame dispatcher. Holds one handler per game state, the input mechanism (the previous-held set
// the edge relation needs is mechanism state, not game state, so it lives here rather than on
// GameContext), and the two hooks the host fills: the audio tick and the soft reset.
class GameStateDispatcher {
public:
    // A state's per-frame handler: it runs one frame of that state and may write a new value into
    // GameContext::flow.gameState to transition on the next tick.
    using Handler = std::function<void(GameContext&)>;

    // Fills every slot with a handler that logs the state at debug level and changes nothing, and
    // installs the default hooks: audioTick does nothing, softReset logs a warning and does nothing.
    GameStateDispatcher();

    // Install a state's handler, replacing the one in its slot.
    void setHandler(GameState state, Handler handler);

    // One frame: sample -> dispatch -> audio -> soft-reset chord -> timers.
    //
    // `held` is this tick's held-action set: live play passes heldActions(inputState), demo playback
    // the recorded timeline's held set. `typed` is the text the player typed since the last tick
    // (retropp::InputState::textEntered, UTF-8 with Backspace as '\b'); it goes into
    // GameContext::joypad.typed after the sample, its first kTypedPerTick bytes, so the handler reads
    // it with the buttons. It is empty when nothing was typed and on every tick the host has not
    // declared text input (textFieldFocused, systems/text_input.h). `pointer` is the mouse
    // (pointerState, systems/input.h) and goes into GameContext::joypad.pointer the same way. The demo
    // path passes neither, which reads as nothing typed and a mouse off the picture.
    void tick(GameContext& game, retropp::ActionSet held, std::string_view typed = {},
              PointerState pointer = {});

    // Return the input mechanism to boot (previous-held empty). The handler table and the hooks are
    // wiring, not per-run state, so they persist across a reset.
    void reset();

    // audioTick advances the sound driver once a frame; the host installs the sound system's tick.
    // softReset performs the reset the four-button chord asks for; the host installs its reset
    // closure.
    std::function<void()> audioTick;
    std::function<void()> softReset;

private:
    std::array<Handler, kGameStateCount> handlers_;
    InputSystem input_;
};

}  // namespace kirpich::systems
