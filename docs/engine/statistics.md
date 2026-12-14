# Statistics

What has been played, kept per difficulty combination and across launches. This page covers the
table, the calls that fill it, the folds that read it back, the screens that show it, and where each
call is wired.

## The shape of the record

One `StatSlice` per difficulty combination (`src/state/stats_state.h`):

```cpp
struct StatSlice {
    std::uint32_t rounds, seconds, longestRoundSeconds, drops,
                  score, lines, singles, doubles, triples, tetrises;
    std::array<std::uint32_t, kPieceKindCount> pieces;  // indexed by PieceKind
};
```

`seconds` is time actually played there, pauses excluded. `longestRoundSeconds` is the largest single
round played there. `pieces` is how many of each shape have come to rest there, counted at the same
moment as `drops`, so the seven sum to it exactly. Every count saturates at its ceiling rather than
wrapping, and every one is 32 bits — a narrower per-shape count would stop climbing while `drops`
kept going, and the two are shown on the same screen.

The slices sit in three tables, indexed the way the top-score tables are:

```cpp
std::array<StatSlice, kStatLevels>                           typeA;  // [level]
std::array<std::array<StatSlice, kStatVariants>, kStatLevels> typeB;  // [level][start height]
std::array<std::array<StatSlice, kStatVariants>, kStatLevels> typeC;  // [level][rise index]
```

`kStatLevels` is 10 and `kStatVariants` is 6, so there are 130 slices. Type A is picked by level
alone and has no second axis.

Heart-mode rounds keep their own three tables in the same shapes — `typeAHeart`, `typeBHeart`,
`typeCHeart` — because a heart round is the same difficulty played harder, and mixing its figures with
a normal round's would misreport both. A round routes to one set or the other by
`RoundCombination::heart`, read once at `beginRound`. Which set a rollup reads is a `StatScope`
(`src/state/stats_state.h`):

```cpp
enum class StatScope : std::uint8_t { NORMAL, HEART, ALL };  // the cartridge set, the heart set, both
```

`StatScope` lives in the stats data header rather than beside the folds, because `ScreenUiState`
carries a `StatScope` field and `stats.h` already includes the data header — the other placement would
make the two headers include each other.

Two-player rounds keep tables of their own, indexed by this side's own start height (0–5), one for normal gravity and one for heart gravity:

```cpp
struct TwoPlayerCounts {
    std::uint32_t roundsWon, wonByLines, wonByTopOut;     // wonByLines + wonByTopOut == roundsWon
    std::uint32_t roundsLost, lostByTopOut, lostByLines;  // the same, for losses
    std::uint32_t roundsDrawn;                            // both sides ended in the same exchange
    std::uint32_t matches, matchesWon, matchesLost, matchesAbandoned;
    std::uint32_t longestMatchRounds;                     // folds by taking the larger
    std::uint32_t garbageRowsSent, garbageRowsReceived, attacksSent, attacksReceived;
    std::uint32_t roundsAsMario, roundsAsLuigi;           // as the master, as the slave
};
struct TwoPlayerSlice {
    StatSlice       play;   // what every mode counts
    TwoPlayerCounts match;  // what only two-player counts
};

std::array<TwoPlayerSlice, kStatVariants> twoPlayer;       // [own start height]
std::array<TwoPlayerSlice, kStatVariants> twoPlayerHeart;  // [own start height], under a heart rule
```

A two-player round routes by the heart rule the master set for the match (`GameFlowState::twoPlayerHeart`, [`two-player.md`](two-player.md)), not by this copy's own heart setting. A two-player round earns no score, so its `play.score` stays zero. A match is won, lost or abandoned, so `matchesWon + matchesLost + matchesAbandoned == matches`.

`StatsState` holds those eight tables, plus the three figures that are not folds over them: `applicationSeconds`, how long the program itself has run, which belongs to no round; `musicRounds`, how many rounds have been played under each music selection, indexed by `musicTypeIndex` — a song is not part of a combination, so there is nowhere in a slice for it to live; and `linkDrops`, how many times the other copy has left the link, which can happen before a start height is chosen. It also holds the round in progress, the match in progress (`TwoPlayerMatch`: whether one is open, its start height, heart rule and side, and the rounds finished so far) and the session's own timing, which are working values and are not saved.

## Recording

Every call is in `kirpich::systems` (`src/systems/stats.h`).

```cpp
void beginRound(GameContext&, std::uint64_t nowNanos);
void endRound(GameContext&, std::uint64_t nowNanos);
void pauseRound(GameContext&, std::uint64_t nowNanos);
void resumeRound(GameContext&, std::uint64_t nowNanos);
void recordDrop(GameContext&);
void recordPiece(GameContext&, PieceKind kind);
void recordLineClear(GameContext&, std::uint8_t rows);
```

`beginRound` latches which combination the round is at, stamps the clock, and counts the round under
the music it is being played to. `endRound` adds the round, its played time, and its score to the
latched slice, and lets its length compete for that slice's longest. `recordDrop`, `recordPiece` and
`recordLineClear` add to the latched slice as play happens; `recordPiece` is called from the same
place and for the same event as `recordDrop`, which is what makes the seven per-shape counts sum to
the drop count, and a kind outside the seven is ignored rather than written anywhere.

Three properties are worth knowing before wiring a new call site:

- **`beginRound` refuses while a demo is running.** It leaves the round closed, and every other call
  above does nothing while no round is open. That single gate is the whole of the attract-demo
  exclusion — a new recording call needs no gate of its own.
- **`endRound` is idempotent.** Calling it when no round is open does nothing, so several states may
  each call it without a round being counted twice. That is what lets a handler that runs every frame
  call it unconditionally on entry.
- **`beginRound` closes a round left open**, into the combination that round was started at. An
  abandonment costs a late close, never a leak into the next round.

The clock reaches the handlers as a seam:

```cpp
using NowNanos = std::function<std::uint64_t()>;
```

Without one, rounds are still counted; they are simply zero seconds long.

### Two-player rounds

```cpp
void beginTwoPlayerRound(GameContext&, std::uint64_t nowNanos);
void recordTwoPlayerOutcome(GameContext&);
void recordGarbageSent(GameContext&, std::uint8_t rows);
void recordGarbageReceived(GameContext&, std::uint8_t rows);
void recordMatchEnd(GameContext&);
void recordMatchAbandoned(GameContext&);
void recordLinkDropped(GameContext&);
void foldTwoPlayerCounts(TwoPlayerCounts& into, const TwoPlayerCounts& from);
```

`beginTwoPlayerRound` opens a two-player round in place of `beginRound`: it closes any round left open, latches this side's own start height (`marioStartHeight` on the master, `luigiStartHeight` on the slave) and the match's heart rule, stamps the clock, counts the music, and opens the match block if no match is open. It does not arm an achievement round — the achievement set has nothing for two-player play — so a two-player top-out raises no round-end check. From there the round runs through `endRound`, `pauseRound`, `resumeRound`, `recordDrop`, `recordPiece` and `recordLineClear` like any other, into its start height's `play` slice.

The counts only two-player has arrive after `endRound` has closed the round block, so they find their slice through the match block instead, and each does nothing while no match is open:

- `recordTwoPlayerOutcome` counts the round's result — won, lost or drawn, a win or a loss split by whether it came from the lines or a top-out — and the side this copy played, and counts the round toward the match.
- `recordGarbageSent` and `recordGarbageReceived` add an attack's rows and count the attack.
- `recordMatchEnd` counts a match a side won (`ourWins` at five is a win), lets its round count compete for `longestMatchRounds`, and closes the match block. `recordMatchAbandoned` counts one that ended early and closes the block.

`recordLinkDropped` counts the other copy leaving, whether or not a match is open. `foldTwoPlayerCounts` adds one set of two-player counts into another — every count adds, saturating, and `longestMatchRounds` takes the larger.

### The program's own time

```cpp
void beginSession(GameContext&, std::uint64_t nowNanos);
void bankApplicationTime(GameContext&, std::uint64_t nowNanos);
```

`beginSession` starts the session's clock; the host calls it once, after the saved totals are loaded.
`bankApplicationTime` folds everything since the last call into `applicationSeconds` and keeps the
part of a second that does not yet make a whole one, so a run of short banks adds up to what one long
one would. Call it wherever the game already writes to disk.

## Reading it back

Every rollup takes a `StatScope`: `NORMAL` reads the cartridge tables, `HEART` the heart tables, `ALL`
folds both. The scope is an explicit argument, not a default, so every call site states which tables
it means.

```cpp
StatSlice totalsFor(const StatsState&, GameType, StatScope);
StatSlice lifetimeTotals(const StatsState&, StatScope);

struct LongestRound { std::uint32_t seconds; RoundCombination at; bool any; };
LongestRound longestRound(const StatsState&, StatScope);
```

A rollup is a fold over slices: the running counts add and `longestRoundSeconds` takes the larger of
the two. **Summing that field is the mistake to avoid** — it reports a length no round ever had.

`lifetimeTotals` folds the two-player tables' `play` slices in beside the three game types', under the same scope; `totalsFor` does not, because two-player is not one of the three game types. `longestRound` walks the one-player tables only: a `RoundCombination` has no way to name a two-player round. The statistics screen does not show the two-player tables yet.

`longestRound` walks Type A by level, then Type B and Type C by level and then by their second axis,
and returns the largest with the slice it was found in. Under `ALL` it walks the cartridge tables
before the heart ones, so a cross-set tie keeps the cartridge slice, and `at.heart` is the winning
slice's own heart-ness — which is what lets an all-time record wear the heart. `any` is false when
nothing has been played.

`RoundCombination` (`src/state/game_flow_state.h`) carries `type`, `level`, `variant`, `hasVariant`
and `heart`; Type A leaves `hasVariant` false, which is what makes its label read `a-5` where the
other two read `b-1-3`.

The whole-game folds answer the all-time page, and each is an argmax over rounds played:

```cpp
std::uint32_t  roundsFor(const StatsState&, GameType, StatScope);
FavoriteMode  favoriteMode(const StatsState&, StatScope);
FavoriteMusic favoriteMusic(const StatsState&);                 // global: no scope
PreferredLevel preferredLevel(const StatsState&, StatScope);      // across all three game types
bool           heartEverRecorded(const StatsState&);
```

`favoriteMusic` takes no scope: music is not part of a combination and is not split by heart, so it
is always the whole game's. `preferredLevel` under `ALL` counts a normal level and the heart level of
the same number as separate candidates, so a heart level can win in its own right —
`PreferredLevel::heart` then says so, and a cross-set tie keeps the cartridge level. `heartEverRecorded`
is a fold over the three heart tables for a single non-zero round count: it is the discovery gate the
stats screens read (heart content stays hidden until a heart game has been played), and it needs no
stored flag, because the heart tables themselves persist.

Each result carries its own `any`, false when nothing has been played, so a caller shows that rather
than a first-slot default reading as a real answer. Ties go to the first in walk order — game types
A, B, C; levels from 0 up; music selections from A up — which is the rule `longestRound` follows.

One more fold reads a picker's two axes:

```cpp
struct StatSelection { GameType type; std::uint8_t level, variant; };
StatSlice totalsForSelection(const StatsState&, const StatSelection&);
```

`totalsForSelection` carries its scope on the **level axis** rather than in a field, because the level
picker is where the per-mode pages choose it: `level` 0-9 is a cartridge level, 10-19 the same number
played in heart mode (heart level `level − 10`), and `kStatAxisAll` — or any value past the axis —
folds every level of both sets. The variant axis is not overloaded; a heart Type B round is still
`(level, height)`, and its heart-ness is the level half. `kStatAxisAll`
(`src/state/screen_ui_state.h`) sits outside the levels and variants rather than at index 0, because 0
is a level a player can pick. **Both axes folded returns exactly what `totalsFor` returns for that type
under `ALL`**, and a test asserts the two against each other: two folds that could disagree would be
two answers to one question. Type A has no second axis, so its variant is not consulted whatever it
holds.

### Showing a duration

```cpp
struct DurationText { std::array<char, 16> chars; std::uint8_t size;
                      std::string_view view() const; };
DurationText formatDuration(std::uint32_t seconds);
```

Carried by value, so it can go straight to a text write without outliving the call. The font has no
colon: an hour and up reads `2h 05m`, below an hour reads `5m 03s`.

The font is the constraint on every string these screens draw. Inside the range both tile sets share
it has letters, digits, a period and a hyphen — no slash, no colon, no comma, no apostrophe — and
`writeMapText` draws **nothing at all** for text it cannot spell, so an unspellable string is a blank
row rather than a compile error. That is why a combination reads `b-1-3`.

## The screens

Three machines and one content unit:

| Unit | What it is |
|---|---|
| `src/systems/list_screen.h` | A heading, a window of rows, a cursor that walks them, a row to act on |
| `src/systems/page_screen.h` | A heading, a body the caller fills, up and down turning pages |
| `src/systems/stats_pages.h` | Which pages each branch has, what is on them, and the picker |
| `src/render/stats_pages.h` | The seven shapes on a pieces page |

The statistics screen is a list instance with five rows; every one of them opens **one** page-screen
instance, which forks on `ScreenUiState::statsBranch`. The All-Time row is the exception: once heart
has been unlocked it opens a second list instance first — the scope sub-menu, `all | normal | heart`,
on `INIT_STATS_SCOPE` / `STATS_SCOPE` — which sets `ScreenUiState::statsScope` and then opens the
pages. Before heart is unlocked, and for the other four rows, the pages open directly. The paged screen
never holds a line: it clears the map, writes the heading, and asks the caller to fill the page, so a
figure is computed as it is drawn and nothing has to outlive the call.

```cpp
struct PageWiring {
    std::function<std::size_t(const GameContext&)>                        count;
    std::function<std::string_view(const GameContext&, std::size_t page)> title;
    std::function<void(GameContext&, std::size_t page)>                   paintPage;
    std::function<void(GameContext&)>                                     back;
    std::function<bool(GameContext&, std::size_t page, int delta)>        walk;
    std::function<void(GameContext&, std::size_t page, int delta)>        adjust;
};
```

`paintPage` writes into `game.display.displayedMap()` — the map the screen has just cleared. An unset
`back` pops the navigation stack. `walk` is offered every vertical step **before** the page turns and
returns true when it took it, which is what lets a page that owns rows make its own walk and the page
turn one motion; `adjust` is left and right, which the machine has no meaning of its own for.

Three things a new instance depends on:

- **The machine draws no cursor.** A readout has no selectable row. A page that does carry one draws
  it as part of its own body, where every other mark on the page comes from.
- **It empties the object buffer on the way in and on the way out.** A screen it was opened over is
  returned to at its *loop* slot rather than through its init, so nothing there would clear what this
  page placed — a picker's arrows would still be standing on a screen that has no picker.
- **Up is not a way out.** B leaves a screen, here as everywhere else in the game.

### The picker

A game type's two pages share one selection, which is what makes the display change under it. Its
rows are scrollers in the settings screen's own columns; each axis opens on `kStatAxisAll`, so the
mode's aggregate, one level across its variants, and a single combination are one control scheme and
none of them needs a page of its own. A rise is shown as the interval the player picked — 16, 14, 12,
10, 8, 6 — never as the 0-5 index it is stored at.

### Heart on the screens

Once a heart game has been played (`heartEverRecorded`), two things open up:

- **The All-Time scope sub-menu.** The All-Time row opens `all | normal | heart` and the chosen scope
  drives its folds. In the `all` view, a record that traces to a single heart round wears the heart:
  the longest round (its winning slice's heart-ness) and the preferred level (when its combined argmax
  is a heart level). Summed totals, favorite mode (a game type) and favorite music (global) never do.
- **The heart half of every per-mode level selector.** The `level` axis reaches twice as far —
  positions 0-9 are the cartridge levels, 10-19 the same numbers in heart mode — so a heart level's
  figures are read with the same picker. `axisCount(row 0)` is 10 below the gate and 20 above it; the
  rest of the picker already generalizes over the count.

The heart is drawn as a background tile — `CharTile::HEART` (`$27`) — in the cell after a heart level's
number on the picker, and one cell past the shared value column on an all-time record. It is a direct
tile write, not text, because the glyph has no letter for `writeMapText` to spell; and it is a
background tile, not the sprite the difficulty-screen indicator uses, because the stats screens draw
their own opaque background rather than sitting over borrowed gameplay art.

### Drawing a line

```cpp
void statLine(BackgroundMap&, std::size_t line, std::string_view label,
              std::uint32_t value, std::uint8_t digitPairs);
void statTextLine(BackgroundMap&, std::size_t line, std::string_view label,
                  std::string_view value);
```

The label starts at `kStatsLabelCol` and the value ends at `kStatsValueEndCol`, so the numbers line up
down the page. **The width is per figure and has to be chosen for what it draws**: `drawNumber` drops
digits above its width rather than widening the field. A lifetime score wants five pairs and leaves
seven cells for its label; a clear count is happy with three and leaves eleven.

## Which combination a round is at

```cpp
RoundCombination combinationOf(const GameFlowState&);
```

One derivation, in `src/state/game_flow_state.h`, used by both the statistics and the top-score slice
selection. A round's score and a round's counts have to reach the same slice; two readings of the
same flow state could drift apart. A game type this does not recognize resolves to Type A, which is
the fall-through the top-score selection takes.

## Persistence

`src/state/stats_persistence.h` — document `"stats"`, schema version 2, a fixed 8860-byte image: the
Type B block, then Type A, then Type C (the top-score document's own order), then the application
total, then the per-music round counts. A slice is its seventeen counts as little-endian 32-bit
values in declaration order. Version 1 held ten counts a slice and no music block; its migration
widens each slice in place and appends the block, so a document written before the per-shape counts
existed loads with those counts at zero.

```cpp
bool saveStats(const StatsState&, retropp::SaveStore&);
bool loadStats(retropp::SaveStore&, StatsState&);
bool saveStatsHeart(const StatsState&, retropp::SaveStore&);
bool loadStatsHeart(retropp::SaveStore&, StatsState&);
bool saveStatsTwoPlayer(const StatsState&, retropp::SaveStore&);
bool loadStatsTwoPlayer(retropp::SaveStore&, StatsState&);
```

The heart tables save to their own `"stats-heart"` document, schema version 1, carrying the three heart slice tables alone — `applicationSeconds` and `musicRounds` are global and stay in `"stats"`.

The two-player tables save to `"stats-2p"`, schema version 1, a fixed 1684-byte image (`kStatsTwoPlayerImageBytes`): the six normal start heights, then the six heart ones, each its `play` slice's seventeen counts and then its eighteen two-player counts in declaration order, all little-endian 32-bit; then `linkDrops`.

The `"stats"` document carries none of the heart or two-player figures, so its image is the same whatever they hold. The three documents are read and written independently, each naming its own schema version before its own read.

An absent document is an ordinary first run and leaves the tables empty. A corrupt or wrong-length
one is logged, leaves the tables empty, and leaves the damaged file where it is.

**`loadStats` declares the schema version on the store before reading, and a later version must
register its own migrations there too.** The version and the migration chain belong to the store, not
to the document, and this store also carries the settings and the top scores at versions of their
own — so whichever loader is about to read has to be the one that last said which version it means.

## Where each call is wired

| Call | Site |
|---|---|
| `beginRound` | `initGame` (`src/systems/gameplay.cpp`), before the score is cleared |
| `beginTwoPlayerRound` | the bulk transfer's end (`finishBulkTransfer`, `src/systems/two_player_setup.cpp`), on both copies |
| `endRound` | `initGameOver`; `typeBVictoryJingle` and `initBonusEnding` (`src/systems/type_b_ending.cpp`), the two states a won Type B round reaches; `twoPlayerGame`'s lines-done and top-out branches and `readRoundStatus`'s `$AA` (`src/systems/two_player_round.cpp`); `peerLeft` (`src/systems/link_notice.cpp`); the reset closure and the exit guard in `src/main.cpp` |
| `pauseRound` / `resumeRound` | `handleStartSelect` (`src/systems/gameplay.cpp`), both the solo and the master paths; the slave's pause (`pauseFromLink`) and its unpause in `handlePausedMultiplayer` |
| `recordTwoPlayerOutcome` | the round-end barrier in `twoPlayerRoundEnd` (`src/systems/two_player_victory.cpp`) |
| `recordGarbageSent` / `recordGarbageReceived` | the attack's compose and its apply in `src/systems/two_player_round.cpp` |
| `recordMatchEnd` | the rematch barrier in `twoPlayerRematch`, at a tally of five |
| `recordMatchAbandoned` | `peerLeft`; the reset closure and the exit guard in `src/main.cpp` |
| `recordLinkDropped` | `peerLeft` |
| `recordDrop`, `recordPiece` | `lockPieceIntoBackground` (`src/systems/piece.cpp`), the same site |
| `recordLineClear` | the per-kind tally in `src/systems/line_clear.cpp` |
| the screens | `installStatsScreens` (`src/systems/stats_screens.cpp`), from `src/main.cpp` |
| `beginSession`, `bankApplicationTime` | `src/main.cpp` |
| `loadStats`, `loadStatsHeart`, `loadStatsTwoPlayer` | `bootGame` (`src/systems/boot.cpp`) |
| `saveStats`, `saveStatsHeart`, `saveStatsTwoPlayer` | `src/main.cpp`, on a submitted top score, in the exit guard, and from the settings screen's statistics reset |

The exit guard is a `RunLoop::exitAction`. Every exit source routes through it — the settings
screen's exit row, the window's close button, and the platform's quit gesture — so it is the one
place a round in progress is closed before the program tears down.

`softReset` (`src/systems/boot.cpp`) carries `StatsState` across the reset chord, whole. The session's
stamp is part of what survives: zeroing it would leave the next reading measuring from the clock's
origin. The reset closure abandons an open match before it resets, so the match block that survives is
closed.

## Adding a count

1. Add the field to `StatSlice` and to `putSlice` / `takeSlice` in `stats_persistence.cpp`, in the
   same order.
2. Raise `kStatSliceCounts`. `kStatSliceBytes` and `kStatsImageBytes` follow from it.
3. Raise `kStatsSchemaVersion` and register a migration in `loadStats` that grows an older image.
4. Add the field to `fold` in `stats.cpp` — `addSaturating` for a running count, `std::max` for
   anything that is a largest-so-far.
5. Record it wherever it happens, through a call that returns early while no round is open.
6. Show it: a `statLine` on the page it belongs to (`stats_pages.cpp`), at a width wide enough for
   what it draws.

A two-player count goes in `TwoPlayerCounts` instead: add it to the struct, to `putTwoPlayerSlice` / `takeTwoPlayerSlice` in `stats_persistence.cpp` in the same order, to `kTwoPlayerCountsBytes`, and to `foldTwoPlayerCounts`; raise `kStatsTwoPlayerSchemaVersion` with a migration in `loadStatsTwoPlayer`; and record it through a call that returns early while no match is open. A `static_assert` in `stats_persistence.cpp` holds the struct and the byte count together.

## Adding a page

A page is a row in the branch's title table and a case in its paint. Raise nothing else: the count
comes from the table's own size, the screen records it for the arrows, and the picker is unaffected.
A page that carries the picker starts its own lines at `kStatsModeFirstLine`; one that does not
starts at `kStatsFirstLine`.
