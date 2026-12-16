# Victory / defeat screens

**Date:** 2026-12-13 **Status:** In progress — written as the game draws them; reachable only by the tests until two copies can connect

## Concept

After every two-player round each copy shows who took it: the winner jumping, the loser crying, and a stamp for every round each player has won so far. When a player reaches four wins the screen shows five stamps and their name WINS!, the loser sinks into the ground in a cloud of smoke, and after a short while a new match starts from the height screen. Below four, the master presses Start to play the next round.

The screens are the game's own, drawn as it draws them; nothing on them is new. Two-player play as a whole is [`multiplayer.md`](multiplayer.md).

## Design decisions

### Your own name is at the bottom

The two banners carry MARIO at the top and LUIGI at the bottom. The master — Mario — writes the two names the other way round, so on both copies the player's own name, and their own row of stamps, is at the bottom. The port keeps the swap, writing the same name bytes the game's win texts begin with rather than hand-typed tiles.

### Your stamps show your opponent's face

Each side's stamps are drawn from the other character's face tiles: the master's own row is Luigi's face, the slave's is Mario's. Read as the tiles say — a stamp marks a round taken from the opponent — the port draws them that way.

### Four wins are shown as five

The match is first to four, but the screen promotes a tally of four to five before it draws, so a won match shows four stamps and the WINS! text and the tally reads five. The game's routine that does this has other branches, reading an advantage and a deuce that nothing in the game ever sets; those branches are not ported, and the promotion is.

### PUSH START only on the master

Only the master's Start leaves the screen, so only the master's screen shows PUSH START, flashing on the high half of the winner's jump. The slave follows when it reads the master's start code. Once a match is won neither screen shows it: the screen leaves by itself after its beats run out.

### What was not ported

- **The advantage and deuce paths.** Dead in the game, as above.
- **A transfer-flag test at the top of each screen's frame.** It loads the flag without setting the condition it then tests, so the branch can never fire.

Both are recorded with their lines in [`../contracts/serial-multiplayer-state.md`](../contracts/serial-multiplayer-state.md).

### A round both players ended together

If both players topped out, or both finished their lines, in the same exchange, the round counts for nobody: neither tally rises, the round is not promoted, and the screen hides the crying loser — on the defeat screen, the small winner.

## Implementation details

| What | Where |
|---|---|
| The round-end barrier, the two inits, the two screens, the rematch | `src/systems/two_player_victory.{h,cpp}` |
| The banners | `kMultiplayerVictoryTopTilemap`, `kMultiplayerVictoryBottomTilemap` (`src/data/tilemaps.h`) |
| The win texts, PUSH START | `kMarioWinsText`, `kLuigiWinsText`, `kPushStartObjects` (`src/data/misc.h`) |
| The characters | `marioVictorySprites()` and its three siblings (`src/data/scene_sprites.h`) |
| Tests | `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp` |

A beat is 25 frames and a cry frame 15. The screen is drawn 40 frames after both players meet, and a won match's screen runs 29 beats. The victory screen's small loser sinks two pixels a frame and leaves a small cloud of smoke; the defeat screen's big loser sinks four and leaves a large one. The guide is [`../engine/two-player.md`](../engine/two-player.md) § The round's end and the match.

## Open questions / future work

None for the screens themselves. They are seen only once two copies can connect.
