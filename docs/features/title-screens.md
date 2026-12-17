# Title and copyright screens

**Date:** 2026-08-16 **Status:** Complete

## Concept

The pre-game states from power-on to the moment a player picks a mode: the copyright chain that shows the original owners' notices, and the title screen with its attract-demo countdown and its one/two-player cursor. Each screen is one game state, so each is a free function the frame dispatcher runs once per frame, matching the shape of the menu, piece, line-clear, and scoring systems. From the title screen, one-player Start enters the config screen that leads into a round, and two-player Start leads to two-player play ([`connecting.md`](connecting.md), [`serial-protocol.md`](serial-protocol.md)).

## Design decisions

**The copyright screens stay and are shown verbatim.** They display the original owners' copyright notices. Nothing renders without the player supplying their own ROM's tile graphics (the asset posture), the copyright screen tilemap already shipped with the static screen data, and the screens are observable behavior under the port's behavior-preservation premise — so preserving the notices is both faithful and the conservative choice. Stripping them was rejected.

**The piece-ring over-copy is dropped.** The copyright init seeds the piece ring from the 48-entry demo list, but the original's loop runs until the write pointer crosses a page boundary — copying 256 bytes and over-reading 208 bytes past the end of the 48-byte list (the disassembly itself flags it as copying "way, way too much"). The port copies the 48 real entries and leaves the rest of the ring untouched. The over-copied tail is never read: solo play draws through the randomizer, a multiplayer round refills the whole ring before use, and demo playback consumes only the low ring entries. So dropping it is behavior-identical.

**Heart mode is a canonical non-zero flag.** The original latches "heart mode" from Down held while Start is pressed, storing the raw held-joypad byte, and every reader tests it only for zero / non-zero. The port's input surface is action-based and has no joypad byte to store, so it writes a fixed non-zero value — faithful to the only property that is ever read. Select on the title screen turns heart mode on and off ([`heart-mode.md`](heart-mode.md)); the cartridge's Down-held latch is kept as its own line and cannot be reached, because Down moves the cursor to the bottom row first.

**The line-count clear is a whole-field clear.** The title init clears the high byte of the packed line count (the low byte is left, and the score/stats reset does not touch the count). The port models the line count as one decimal value, which cannot represent a partial clear of the packed byte, so it clears the whole field. This is unobservable: nothing between this init and the next game-start reads the count, and game-start rewrites it in full.

**The demo launch is a seam.** When the attract countdown expires the original launches an attract demo; the port fires a `StartDemoHook` there, which the demo system fills. Left unset, the title screen idles rather than launching anything.

**Two-player Start goes where the cable is.** On the cartridge, two-player Start clocks the MASTER code down the cable and the title screen's poll reads the answer; with nothing plugged in, the cursor goes back to one player. Over a network nothing is plugged in until two copies have found each other, and a press that only bounced the cursor back would look broken. So two-player Start with nobody linked opens the connection menu ([`connecting.md`](connecting.md)), after asking for a username from a player who has set none ([`player-profile.md`](player-profile.md#a-username-is-required-for-two-player-play)). With another copy already linked it clocks the handshake as the cartridge does, and the poll takes both copies to the music screen; every way from a game back to the title screen hangs up, so after one two-player Start opens the connection menu. A copy already elected master goes straight there.

**The one/two-player cursor is the multiplayer flag.** The title cursor position and the link-mode flag are the same byte in the original (it is reused as the cursor index), and the port keeps that: Right moves one-player → two-player only, Left moves two-player → one-player only, and the cursor's screen X follows. Returning from the connection menu leaves the cursor on two players.

**The mouse picks an item and starts it.** *"now make the title screen clickable too"*. The cursor goes to the item the mouse moves onto, and the left button does what Start does there, so a player who plays with a mouse in hand needs no key to get past the first screen. The right button goes back on the screens that take the mouse, and here there is nowhere to go back to, so it does nothing. Heart mode is still Select's.

**The screen is not blanked while it loads.** The original turns the display off while a screen's tiles load; the port draws through it. The simulation carries no effect from the blank frames.

## Implementation details

- `src/systems/title_screens.{h,cpp}` — five state handlers (`initCopyrightScreen`, `copyrightHold`, `copyrightSkippable`, `initTitleScreen`, `titleScreen`), `launchMultiplayer` (shared with the connect screens), and `installTitleScreenHandlers`. The object-buffer clear is the menu screens' `clearOamObjects`; the score and line-clear resets are the scoring and line-clear functions.
- The copyright chain is timer-driven: the init arms a 250-frame display timer, the hold re-arms it and advances, and the skippable screen advances on any newly-pressed input or the timer expiring. "Any input" is a non-empty pressed set — every physical button binds to at least one action.
- The title init resets leftover round state, paints the title board (a full page of the empty tile, then wall columns 1 and 12 and a floor at row 18), places the one/two-player cursor as OAM object 0, cues the title music, arms a 125-frame timer, and seeds the attract counter (4 between attract demos, 19 on a cold entry).
- The title loop runs the attract countdown (firing the demo seam at zero), the serial poll, the one/two-player cursor, one-player Start (which enters the config screen with its entry zeroing) and two-player Start (above).
- Tests: `tests/test_title_screens.cpp` — device-free cases covering the copyright flow, the ring fill, the title init, the cursor input, both Starts, when a username is asked for, the mouse, and the attract countdown. The timer laws are exercised through the frame dispatcher; the demo seam is confirmed with a probe.

## Open questions / future work

None.
