# Statistics

**Date:** 2026-09-05
**Status:** Recording, the screens that show it, and the heart-mode filter are complete, and so is the achievements row ([`achievements.md`](achievements.md)). Two-player rounds are recorded and shown: the `2p` row's pages, and the All Time pages' `players` and `heart` rows.

## Concept

The game keeps a record of what has been played: how many rounds, how long, how many pieces dropped,
what was scored, how many lines went and in what sizes, and the longest single round. It keeps that
record per difficulty combination — a Type A level, a Type B level and starting height, a Type C
level and rise — so a player can look at one particular way of playing rather than at one number for
everything. It also keeps how long the program itself has run.

Recording is always on. Whether a player can *see* any of it is a setting; the point of separating the
two is that a player who switches the display on a year from now finds their whole history there
rather than an empty table that starts counting from the day they asked.

## Design decisions

**One table, and every other figure is computed from it.** Only the 130 per-combination slices are
stored — Type A's ten levels, Type B's ten levels by six heights, Type C's ten levels by six rises.
A game type's totals are the sum of its slices; the whole game's are the sum of all of them. The
alternative was to store the rollups as well, which was rejected because three stored levels can
disagree with each other and each one would need its own migration when the format grows.

**The longest round folds the same way, and its label is not stored.** Taking the largest of two is
as much a fold as adding them, so the longest round for a type, and for the game, come out of the
same walk. The combination it was played at — shown as `a-1`, `b-1-3` for the two types picked
with a second value, or `2p-3` for a two-player round's start height — is the slice the walk found
it in, not a separate field. Storing the
label beside the length would let the two drift apart; deriving it makes that impossible. A tie goes
to the first slice in the walk, so the answer is stable.

**Whole-application play time is the one figure not derived from the table**, because it counts the
title screen and the menus, which belong to no round.

**Time is stamped, not counted.** A round takes the clock when it starts and again when it ends; the
difference is what it cost. Nothing counts frames, so the feature costs nothing while the game is
running. A pause banks the stretch just played and an unpause starts a new one, so time spent paused
— or on a screen opened from a pause — is never counted as play. That banking is in nanoseconds and
converted to seconds once, at the end: banking whole seconds would throw away a fraction at every
pause, and a round paused often would lose real time.

**A round belongs to the combination it started in.** The level a Type A round is played at rises as
it runs, so reading the selection at the end would file a finished round under a level it was never
started at. The combination is latched when the round begins, which is the same rule the top-score
tables already follow — and both go through one shared derivation, so a score and the round's
own counts cannot land on different slices.

**Quitting during a round records it.** Every ordinary way of leaving — the settings screen's exit
row, the window's close button, the platform's own quit gesture — ends the run through one close-out
the engine drives before it tears down, and that close-out finishes the round in progress first. A
round abandoned that way counts in full: the score, lines and drops it had earned, and its length.
Quitting is a way of finishing a round, not a way of discarding one. Quitting to the title screen
records the round the same way, without ending the run. Only a crash or a force-kill
skips it, and then only the play since the last save is lost.

**The attract demo records nothing.** A demo plays through the same round pipeline a player does, so
without a gate a title screen left running overnight would fill the tables. The gate is at the start
— a demo never opens a round, and every later call does nothing while no round is open — which is one
place rather than seven.

**The statistics outlive the reset chord**, as the top scores do. A player's history is not something
a button combination should be able to erase.

**Two-player rounds are recorded, in tables of their own.** The request was: *"stats for the two player need to be kept as well, with things like 'garbage dropped / received' 'Games won / lost / dropped / etc' and other relevant ones"*, and every count proposed for it was kept (*"I'm not removing any data"*). A two-player round has no level to pick — every one starts at level 1 — so its slice is this side's own start height, 0–5, in a normal table and a heart table. Each slice keeps what every mode counts (rounds, time, drops, pieces, lines, clears) and what only two-player has: rounds won and lost, each split by whether the lines or a top-out decided it; rounds drawn; matches won, lost and abandoned; the longest match in rounds; garbage rows sent and received and the attacks they went in; and the rounds played as Mario (the master) and as Luigi (the slave). A dropped link is counted on its own, because it can happen before a start height has been chosen. Both copies record the same match from their own side.

**Two-player is a fourth mode in the all-time figures.** *"All Time will include the pieces count of 2P, and whatever is separated from All Time in like mode a/b/c gets its own 2P row."* The all-time totals — rounds, time, drops, pieces, lines and clears — take two-player rounds in. Wherever the all-time figures are split by mode, two-player has a line of its own beside `mode a`, `mode b` and `mode c`. The all-time longest round can be a two-player one, and its `at` line then reads the start height, `2p-3`; the favorite mode can be `2p`. The preferred level stays a one-player answer, because a two-player round picks a start height rather than a level — under the players row's `two` it reads `none`.

**Heart counts in two-player too.** *"2P should get heart stats too."* A two-player round plays, and is recorded, at the master's heart setting, which crosses the link so both copies file the round under the same flag ([`serial-protocol.md`](serial-protocol.md)).

**A two-player round opens when its pieces have been dealt and closes where play stops.** It opens at the end of the round start's bulk transfer, on both copies — the first moment the start height and the heart rule are settled on both — and closes when this side's lines are done, when it tops out, or when it reads that the other side topped out. The counts that arrive after that, at the barrier and the rematch, find their slice through the match block, which stays open for the whole match.

**Rejected: gating the recording on the setting.** The setting was going to switch recording on and
off, which would have meant a player who enabled it later had a table that began the day they found
the option. Keeping the record regardless and letting the setting govern only what is shown gives the
untouched game to a player who never opens it and the full history to one who does.

**Rejected: a running round timer on the panel.** There is no counter to show — that is what stamping
instead of counting means — and displaying one would mean adding the per-frame work the design
avoids.

## The screens

The statistics item on the title screen opens the statistics themselves, not a menu on the way to them: six rows — `all time`, `mode a`, `mode b`, `mode c`, `2p` and `achievements` — so a player is one press from a number rather than three. The `2p` row was asked for as *"another line on the stats page ... that leads to another series of pages"*, in the order *"All Time | Mode A | B | C | 2P | Achievements"*. Each row but the achievements opens a branch whose screen is **paged**: related figures a page at a time, under a heading that names what the page holds. All time has six pages (play time, rounds, score, clears, pieces, favorites); a game type has two (figures, pieces); 2p has seven (figures, rounds, matches, garbage, attacks, sides, pieces) — pieces last, as on a game type's.

**Every two-player count is on a 2p page.** *"I'm not removing any data."* The figures page is a game type's without the score, which a two-player round never earns; the rounds page lists won and lost each followed by its two ways — by the lines, by a top-out — and the drawn rounds; the matches page has the match counts, the longest match in rounds, and the dropped links, which belong to no start height and so read the same whatever the picker says; garbage and attacks are each a page of sent and received, because `rows received` and `attacks sent` do not fit beside a six-digit figure and the words are not shortened to make them fit; sides is the rounds played as Mario and as Luigi.

**A combination is a position on a picker, not a page of its own.** An earlier design gave every
combination its own page, which is sixty-four page turns for Type B and the same again for Type C.
Rejected: *"64 pages is way too many."* Instead a game type's two pages share one picker — a `level`
row, and a `height` or `rise` row for the two types that have one — and the figures under it change
as it moves. Each axis opens on `all`, which folds that axis away, so the mode's own aggregate, one
level across its variants and a single combination are all the same control scheme and none of them
needs a page. A combination that has never been played shows zeros; nothing is hidden and nothing
moves, so a figure is always in the same place. The 2p pages carry the same picker with one row,
`height`, this side's start height.

The walk down the picker's rows and the turn to the next page are one motion, which is what the
settings screen's own walk across its pages does: down past the last picker row turns the page, and
up past the first row turns back. The top of the first page is an end stop. **B is what leaves a
screen**, here as everywhere else in the game — an early version backed out of a branch on up, which
is a thing nothing else in the game does.

**Every value names what the player picked.** A Type C rise reads as its interval — 16, 14, 12, 10,
8, 6 — and never as the 0-5 index it is stored at, which is a number that appears nowhere else in the
game. That binds the picker's own row, the longest round's label, and any figure naming a
combination.

**The longest round's label is spelled with hyphens** — `a-5`, `b-1-3`, `c-7-12` — because the font
has no slash. It has letters, digits, a period and a hyphen, and text the font cannot spell is not
drawn at all.

**Heart mode is a filter.** Heart rounds keep their own tables (a heart round is the same difficulty played harder), so the screens can read the cartridge figures, the heart figures, or both. On a game type's pages and the 2p pages the heart half of the picker's axis stays hidden until a heart game — one-player or two-player — has been recorded, so a player who never touches the easter egg sees the pickers they always had; once it has, a game type's level selector reaches the heart levels (`0-9`, then `0-9` again each wearing a heart), and the 2p height selector the heart heights the same way. While the All Time heart row reads `all`, a single record that traces to a heart round — the longest round, or a preferred level that turns out to be a heart level — wears the heart; a total summed across many rounds, or the favorite mode or music, does not.

**The All Time filter is two picker rows on its pages: `players` (all, one, two) and `heart` (all, normal, heart).** Two-player brought a second axis to the all-time figures — *"2P should get heart stats too, so we gotta maybe reorganize how the stats are displayed at the root menu, or maybe give the player more filters"* — and the choice was two rows, each stepped left and right as a settings row is (*"let's give this a shot"*). Two shapes were then shown: the earlier `all | normal | heart` sub-menu kept as a screen of its own with two stepping rows, or the two rows at the top of every All Time page, exactly as Type B's pages carry `level` and `height`. The second was chosen: *"Shape 2 fits what we have better, and allows free viewing of a matrix of results more than the others."* So the sub-menu went, and the All Time row opens its pages directly. No page had to be split for it: every All Time page fits the seven lines under a picker. The two rows are there whether or not heart or two-player has been played, as the mode pickers' rows are, and their values are words, so they take the wider scroller shape the rotation editor's selector uses. The program time and the achievements earned belong to the whole game rather than to any filter, so they show only while both rows read `all`. Rejected earlier, while the filter was still a sub-menu: naming its rows with a category noun, which would have collided with the `mode a / b / c` rows one screen up.

## Layout

A figure's label starts three cells in and its value ends two cells short of the last one, so the
numbers line up down the page and the page has a margin down both sides. The width is chosen per
figure, because the two ends share twenty cells: a lifetime score wants ten digits and leaves seven
cells for its label, where a clear count is happy with six and leaves eleven.

The pieces page draws the seven shapes three to a row, each over its own count, with a clear row
between one row of shapes and the next. A shape at its spawn orientation is two cells tall, so a
tighter grid runs them together and the page reads as one shape rather than seven — which is what a
first attempt at a two-column grid did. The shapes are sprites rather than map cells: they are the
game's own piece art, several tiles wide and see-through at their lightest shade, and each is placed
from its own smallest part offsets rather than from the composed origin a falling piece is drawn
from, so the seven line up with each other instead of hanging at different heights.

## Implementation details

| File | What it holds |
|---|---|
| `src/state/stats_state.h` | `StatSlice` (seventeen counts), the three cartridge tables and the three heart tables, the two two-player tables (`TwoPlayerSlice`: a `StatSlice` and eighteen `TwoPlayerCounts`), the application total, the per-music counts, the link-drop count, the round in progress and the match in progress; `StatScope`, `StatPlayers` and `StatFilter` |
| `src/state/stats_persistence.{h,cpp}` | The `stats` save document (schema version 2, an 8860-byte image), the `stats-heart` document (version 1, the three heart tables alone), and the `stats-2p` document (version 1, a 1684-byte image: the two-player tables and the link-drop count) |
| `src/systems/stats.{h,cpp}` | Recording, the two-player recorders, the folds that read the tables back under a filter or a scope, `heartEverRecorded`, and the duration text |
| `src/systems/stats_pages.{h,cpp}`, `src/systems/stats_screens.{h,cpp}` | The pages, the pickers, the statistics screen's six rows, and the install |
| `src/state/game_flow_state.h` | `combinationOf` — the one derivation of which combination a round is at, heart included |

A slice is seventeen 32-bit counts: rounds, seconds, longest round, drops, score, lines, the four
clear kinds, and the seven per-shape drop counts. Every count is 32 bits whether it needs to be or
not, which makes the image's size a multiplication and leaves no count as the one that overflows
first. Counts saturate rather than wrap.

Drops and clears are counted as they happen; the round, its time, its score and its longest-round
comparison resolve when the round ends. Score is taken at the end because it has a per-round ceiling
of 999,999, and adding each award as it landed would compound that ceiling across a lifetime. Lines
are counted at each clear rather than read from the flow at the end, because Type A counts its lines
up and Type B counts them down.

Time comes from the engine's monotonic clock, handed to the handlers as a seam. Without one every
round is still recorded, at a length of zero.

## Open questions / future work

- **The preferred level under two players.** It reads `none`, because a two-player round picks a start height rather than a level; it could instead count every two-player round at level 1, where each starts.
- **The two scroller shapes.** The All Time rows take the wide shape and the other pickers the narrow one, so their left arrows do not line up across branches.
- **Two-player achievements.** The achievement set has nothing for two-player play yet, so a two-player round raises no round-end check.
