# Victory / defeat screens

**Date:** 2026-12-13
**Status:** Complete

## Concept

After every two-player round each copy shows who took it: the winner jumping, the loser crying, and each player's rounds won so far. When a player wins the match - four wins in the game's own match, or as many as the host set - the screen shows their name WINS!, the loser sinks into the ground in a cloud of smoke, and after a short while the end-of-match screen follows: **You Won!** or **You Lost!** over the other player's card, where the master's Start begins a new match from the height screen ([`rooms.md`](rooms.md)). Until then, the master presses Start to play the next round.

The screens are the game's own, drawn as it draws them. What is new on them is the player's own: their [username](player-profile.md) in place of MARIO or LUIGI, and their icon, where they have one, in place of the face on each stamp and on the jumping winner. Two-player play as a whole is [`multiplayer.md`](multiplayer.md).

## Design decisions

### Your own name is at the bottom

The two banners carry MARIO at the top and LUIGI at the bottom. The master — Mario — writes the two names the other way round, so on both copies the player's own name, and their own row of stamps, is at the bottom. The port keeps that arrangement on both copies, writing the same name bytes the game's win texts begin with rather than hand-typed tiles.

A player with a username has it there instead. The screens' art has no font, only the letters their own words need, so the name is drawn over a blank plate in the game's small font rather than written in the banner's letters.

### A long name takes two lines

A plate holds five letters and a username can have eight. *"when there's overflow, the first line is shifted updward into the dark space above the name and the second one appears where the current line without overflow appears"*. So the first five letters stand on a row above the rest. Leaving the plate as it was and the first line on the dark above it was tried first, and *"that dashed area needs to cover the other letters too"*: the plate grows a row, its dashed top edge moving up with it. The winner's line has room for a whole name, and is underlined to its own length.

### Your stamps show your own face

Each side's stamps are its own character's face: Mario's on the master's row, Luigi's on the slave's. A stamp marks a round its player won. A player with an icon of their own is stamped with that instead: *"the icon in those 4 squares there needs to be the user's"*.

### The winner wears the player's icon

*"if you could replace the *face* on the winning sprite with the user's icon as well, that'd be awesome"*. On the victory screen the big winner's head is the player's icon, when they have one, and jumps with the body. The head is sixteen pixels wide, the icon's own size, so it needs no scaling. The defeat screen is left alone: its big character is the loser, and its small winner is drawn from behind.

The head's art carries the shoulders, and the icon covered them, so the winner wears a picture of its shoulders under the icon's lower half: over the body while it stands, under it with the arms up, so the raised arms cross in front. Luigi wears a picture of his own with his arms up. Mario's icon stands two pixels lower than Luigi's in its head, so both meet their shoulders. A player whose icon is one of the game's own faces wears none, because the face carries them already. With his arms up, Mario's hands are drawn whole from a picture of their own, since the head's tiles carried their inner edge, and so is the lower part of Luigi's arms, which the head's tiles carried too. The design, and how the pictures are made from the player's own cartridge, are in [`player-profile.md`](player-profile.md#the-winner-keeps-its-shoulders-under-the-icon).

### Four wins are shown as five

The game's own match is first to four, but the screen promotes a tally of four to five before it draws, so a won match shows four stamps and the WINS! text and the tally reads five. The game's routine that does this has other branches, reading an advantage and a deuce that nothing in the game ever sets; those branches are not ported, and the promotion is. It happens only in a match to four wins: a match to any other number is won at that number.

### Past four wins, a face and the tally's digits

A host sets the wins that take a match, 1 to 255 ([`connecting.md`](connecting.md)), and the strip beside each plate has four boxes. To four wins or fewer each won round is a stamp, as the game draws them. Past four the strip could not count them, so it holds the player's face, or their icon, in the first box, and the tally in the boxes after it, a digit a box: *"form A is the better one, so we can have a max of [face][9][9][9]"*. A player who has not won a round yet has an empty strip. The digits are drawn in the font's ink, centered in each box.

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
| The names' places, and which side is whose | `src/systems/two_player_names.{h,cpp}` |
| A username on the screens, and an icon on the stamps and the winner | `ResultNames`, `ResultIcons`, `WinnerIcon` and `twoPlayerResultShown` (`src/render/two_player_names.{h,cpp}`) |
| The tally that wins, and the strip past four wins | `winningTally` and `matchWon` (`src/systems/two_player_round.h`); `resultStamps` (`src/systems/two_player_names.cpp`); `ResultTallies` and `kTallyInset` (`src/render/two_player_names.{h,cpp}`) |
| The winner's shoulders | `WinnerShoulders` and the depths beside it (`src/render/two_player_names.{h,cpp}`); the pictures, `src/render/shoulders_pixels.{h,cpp}` and `src/assets/winner_pictures.{h,cpp}` |
| Mario's raised hands | `WinnerRaisedHands` and `winnerHandObjects` (`src/render/two_player_names.{h,cpp}`); the picture, `src/render/raised_hand_pixels.{h,cpp}` |
| Luigi's raised arms | `WinnerRaisedArms` (`src/render/two_player_names.{h,cpp}`); the picture, `src/render/raised_arm_pixels.{h,cpp}` and `src/render/sheet_tile.{h,cpp}` |
| The characters | `marioVictorySprites()` and its three siblings (`src/data/scene_sprites.h`) |
| Tests | `tests/test_two_player_victory.cpp`, `tests/test_two_player_names.cpp`, `tests/test_winner_shoulders.cpp`, `tests/test_winner_hands.cpp`, `tests/test_winner_arms.cpp`, `tests/test_two_player_match.cpp` |

A beat is 25 frames and a cry frame 15. The screen is drawn 40 frames after both players meet, and a won match's screen runs 29 beats. The victory screen's small loser sinks two pixels a frame and leaves a small cloud of smoke; the defeat screen's big loser sinks four and leaves a large one. The guide is [`../engine/two-player.md`](../engine/two-player.md) § The round's end and the match.

## Open questions / future work

None.
