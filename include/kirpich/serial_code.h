#pragma once

// The codes the two-player link carries beyond the role codes (SerialRole) and the round-end codes
// (RoundOutcome): what each side writes into its transmit byte at a given point of the protocol, and
// what the other side compares its received byte against. One byte each, as the original moves them.
// The in-round status byte also carries a stack height 0-18 and an attack as kAttackFlag | rows;
// those are values, not codes. tetris.asm lines are in docs/contracts/serial-multiplayer-state.md.

#include <cstdint>

namespace kirpich {

inline constexpr std::uint8_t kSerialDemoExit     = 0x33;  // a copy leaving its demo on Start tells the other
inline constexpr std::uint8_t kSerialMusicAck     = 0x39;  // the slave's every reply on the music screen
inline constexpr std::uint8_t kSerialMusicChosen  = 0x50;  // the master confirmed the music
inline constexpr std::uint8_t kSerialStartGame    = 0x60;  // start the round; leave the victory or defeat screen
inline constexpr std::uint8_t kSerialPauseToggle  = 0x94;  // the master is paused
inline constexpr std::uint8_t kSerialBulkDone     = 0x30;  // the master: the piece list has been sent
inline constexpr std::uint8_t kSerialBulkDoneAck  = 0x56;  // the slave: the piece list has been received
inline constexpr std::uint8_t kSerialBarrierRetry = 0x02;  // the master, at a barrier it has not crossed
inline constexpr std::uint8_t kSerialConsumed     = 0xFF;  // the received byte once the round has read it
inline constexpr std::uint8_t kAttackFlag         = 0x80;  // bit 7 of the status byte: an attack of (byte & 0x7F) rows

// The three barriers (systems/serial_link.h, linkBarrier): the slave's code, then the master's.
inline constexpr std::uint8_t kBarrierRoundStartSlave = 0x44, kBarrierRoundStartMaster = 0x20;
inline constexpr std::uint8_t kBarrierRoundEndSlave   = 0x34, kBarrierRoundEndMaster   = 0x43;
inline constexpr std::uint8_t kBarrierRematchSlave    = 0x27, kBarrierRematchMaster    = 0x79;

}  // namespace kirpich
