#pragma once

// The link cable, as the two-player protocol sees it: one transfer at a time, the serial interrupt that
// ends each one, the handshake that elects master and slave, the master's once-a-frame send, and the
// barrier both sides cross before a round starts.
//
// A transfer here is two one-byte messages. The master shifts a byte out as a CLOCK; the other side
// answers with a SHIFT carrying whatever its shift register held (LinkState::staged), and each side's
// serial interrupt runs on the byte it received. The slave's interrupt loads the register for the NEXT
// transfer after the reply has gone, so the byte a master reads in one transfer is the slave's transmit
// byte as it stood when the previous transfer ended - the one-transfer lag the whole protocol is written
// around (docs/contracts/serial-multiplayer-state.md).
//
// Nothing here opens or reads the link. The host drains what arrived before the frame's dispatch and
// calls onClockArrived / onShiftArrived for each byte, in the order the bytes arrived; after the dispatch
// it calls linkBeat, then sends LinkState::outgoing (systems/link_transport.h). The state handlers read
// MultiplayerState::transferCompleted and rx exactly as the original's do, and never touch the link.

#include <cstdint>

#include "systems/game_context.h"

namespace kirpich::systems {

// How many ticks a master waits for the handshake's answer before it reads the transfer as having
// found nobody - about a second.
inline constexpr std::uint8_t kHandshakeWaitTicks = 60;

// A byte clocked by the master has arrived (the far side of a transfer, as the slave sees it). The
// shift register's byte goes back as the reply - it is what the master reads from this transfer - and
// then, if the serial interrupt is enabled, the interrupt runs: the phase named by protocolState latches
// the byte and, on the slave, loads the shift register from the transmit byte for the NEXT transfer.
//
// `thisCopyDialed` breaks the tie when both copies press Start on two players at once. A copy still
// waiting for its own handshake's answer that receives a clock yields if it was dialed - it answers
// SLAVE, becomes the slave and completes the transfer - and ignores the clock if it dialed, so the
// dialer stands as master.
void onClockArrived(GameContext& game, std::uint8_t byte, bool thisCopyDialed = false);

// The reply to this side's clock has arrived (the master's view of a transfer completing): the
// interrupt runs with it.
void onShiftArrived(GameContext& game, std::uint8_t byte);

// Start a transfer as a master does: `byte` goes into the shift register and out as a CLOCK.
void clockOut(GameContext& game, std::uint8_t byte);

// The handshake a master clocks (tetris.asm:678-682): the MASTER code goes into the shift register and,
// with a peer linked, out as a clock, and the wait for the answer starts. With no peer the transfer
// completes at once having read nothing, which is what the cable did with nobody on it: the role stays
// unset. The title screen's two-player Start calls it for two copies already linked, and the host's
// waiting screen calls it the tick a joiner is accepted (render/screens/connect/connect.h).
void startHandshake(GameContext& game);

// Call_113F (tetris.asm:2661-2692): hold this side until both have crossed, then let it continue.
// Returns false - the caller returns at once and tries again next frame - until it is through.
//
// With no completed transfer it returns false. On one, it clears the flag and: the master, having read
// `slaveCode`, answers `masterCode` and continues; having read anything else, it sends
// kSerialBarrierRetry and waits. The slave, having read `masterCode`, continues; having read anything
// else, it puts `slaveCode` in its transmit byte, which its interrupt stages on the master's next clock.
[[nodiscard]] bool linkBarrier(GameContext& game, std::uint8_t slaveCode, std::uint8_t masterCode);

// After the frame's dispatch: the serial interrupt turned back on if the two-player flag is set (the
// main loop's tail, tetris.asm:406-410); the master's VBlank send (:201-212) - sendPending set and role
// MASTER queue {CLOCK, tx} and clear the flag; then the handshake wait counts down and, reaching zero,
// completes the transfer with nothing read, as the cable did with nobody on it.
void linkBeat(GameContext& game);

}  // namespace kirpich::systems
