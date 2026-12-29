# Gameplay session

**Date:** 2026-08-16
**Status:** Complete

## Concept

A round of Tetris, as a set of game states: the init that sets one up, the frame that plays it, the pause that interrupts it, and the game-over chain that ends it. It is what makes a game of the piece, line-clear, and scoring systems.

## Design decisions

### The unit is the solo session, not "Type A gameplay"

This unit was first scoped as "Type A gameplay", covering states `$0A`–`$0D`. Reading the dispatch table showed both halves of that to be wrong, and the scope was widened before any code was written.

The state list omitted `GameState_00` — the per-frame gameplay loop, the single most important state in the game — along with the two states that bracket the game-over curtain. And nothing in the set is Type A specific: `GameState_0A` forks internally on the game type and initializes both, and it is entered from the Type A level picker, the Type B level picker, the Type B height picker, *and* the attract-demo launch. A Type A round, a Type B round, and a demo all share this init and this frame.

The alternative considered was keeping the unit narrow and having the Type B work re-open the same functions later. Rejected: `GameState_0A` is one routine, and splitting a routine's internal forks across two units means two units own the same function. The Type B work instead narrows to the parts that really are Type B specific — its screens, its height cursor, and its garbage fill.

### Garbage filling stayed a seam

`GameState_0A` fills the starting garbage for a Type B round, and the Type B work owns that fill. It could have been pulled forward into this unit instead. It was not, because the fill reads the hardware divider twice as a random source, which makes it work of a different character with its own verification needs — the same reason the piece randomizer is its own unit.

The seam takes the row count and whether the fixed demo table applies, so the Type B work can install the real fill without changing any signature here.

### The dead state is carried, not dropped

`GameState_0C` cannot be reached. Every write to the dispatch index loads an immediate value or zeroes the register; every read is a comparison or the dispatch itself, so the index is never modified in place; and the value `$0C` appears in executable code only as a loop count and an address comparison. No instruction can put the game in that state.

It is ported anyway. The precedent that was weighed against it — an over-copy in the title-screen init that was documented and dropped — is a different case: that was a read past the end of a table with no observable effect, whereas this is a whole handler occupying a real entry in the dispatch table. The port reproduces the table as the original built it.

### Start belongs to both kinds of round

**The pause's settings hint says to click when the mouse is here.** The owner, 2026-12-20: *"also "hit A for settings" can be "Click here for settings" when it's the mouse"*. The hint is two lines in the field's ten columns, `hit a` over `settings`; *"for settings"* is twelve letters and cannot stand on one line there, so the mouse's form keeps the hint's shape, `click here` over `settings`, as `hit a` over `settings` reads "hit A for settings". It shows while the mouse is over the picture, as the back arrow does elsewhere, and a click on the hint opens the settings screen, as A does - "click here" names what the click does. Then: *"the "Hit start to continue" should also say "Click here to continue""*. The message is the cartridge's five words, each over a dotted rule; with the mouse its first two become `click` and `here`, each over a rule of its own length and centered as the cartridge's are, so it reads "click here to continue game", and a click on it continues the round as Start does - in two-player play only on the copy that paused, since Start does nothing on the other. Nothing else in a round takes the mouse: a click while the round is playing does nothing.

**A left click leaves the game-over screen.** The owner, 2026-12-20: *"the game over screen / game end screen should be clickable with the mouse too, left click should move it forward, as it should on the achievement unlocked notifications that appear after a game"*. The game-over screen - a top-out's, and a Type B round's once its tally has run - waits for A or Start, and a left click anywhere over the picture does what they do; so does the notice of what the round earned, which follows it ([achievements.md](achievements.md)). The right button does nothing there: neither screen has a way back.

**Escape pauses too.** The owner, 2026-12-20: *"the escape key should toggle the pause in gameplay, 1P and 2P"*. Escape (`Action::LeaveField`) is the pause's press as Start is, in `handleStartSelect`, so everything Start does to the pause - including that only the copy that paused can unpause in two-player play - Escape does too. Nothing else in play reads Escape.

**Coming back to the screen pauses a one-player round.** On Android the program is put away and brought back rather than quit, and a player who looked away comes back to the pause rather than to a piece that fell while they were gone: `pauseOnePlayerRoundInPlay` enters the pause exactly as Start does, with the round's played time banked up to the moment the program left, and does nothing to anything that is not a one-player round in play. A two-player round is left alone, since its pause is a message to the other copy ([`android.md`](android.md)). On the desktop the program is never put away and nothing runs.

`handleStartSelect` serves the solo frame and the two-player round alike. In a two-player round either player can pause and only the player who paused can unpause, which is the port's own rule; on the cartridge the pause is Mario's alone. [`multiplayer.md`](multiplayer.md) has the reasons and how the two copies share one pause.

### The pause command joined the audio cues

Pausing and unpausing send the sound driver a command byte. It is a command rather than a cue — it names an action, not something to play — but it has exactly the cue lifecycle: the game writes it, the driver acts on it and clears it, and a stale value never re-fires. So it became a fifth field on the cue mailbox rather than a new home of its own. It is the only new type this unit introduces.

### The reset chord became a return value

The original reaches its reset from inside the pause routine with a jump, which abandons the rest of the frame. There is no way to express that directly, so `handleStartSelect` reports it and the caller returns when told to.

## Implementation details

Seven state handlers, the pause, and the helpers both round inits share, all free functions in `src/systems/gameplay.{h,cpp}`. The frame runs twelve steps in a fixed order, six of them the already built piece, line-clear, and scoring systems, four of them demo seams, one the pause, one an early-out.

`installGameplayHandlers` takes a `GameplayWiring` aggregate rather than a list of parameters: the piece randomizer is required, and the demo, garbage, and soft-reset seams default to inert.

No new state fields — every field the unit needs already existed. No data change: the game-over text it prints into the board comes from the static tilemaps, and the rocket ending tiers come from the scoring tables.

## Open questions / future work

- None.
