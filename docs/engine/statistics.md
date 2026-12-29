# Statistics

What has been played, kept per difficulty combination and across launches. This page covers the table, the calls that fill it, the folds that read it back, the screens that show it, and where each call is wired.

## The shape of the record

One `StatSlice` per difficulty combination (`src/state/stats_state.h`):

```cpp
struct StatSlice {
    std::uint32_t rounds, seconds, longestRoundSeconds, drops,
                  score, lines, singles, doubles, triples, tetrises;
    std::array<std::uint32_t, kPieceKindCount> pieces;  // indexed by PieceKind
};
```

`seconds` is time actually played there, pauses excluded. `longestRoundSeconds` is the largest single round played there. `pieces` is how many of each shape have come to rest there, counted at the same moment as `drops`, so the seven sum to it exactly. Every count saturates at its ceiling rather than wrapping, and every one is 32 bits — a narrower per-shape count would stop climbing while `drops` kept going, and the two are shown on the same screen.

The slices sit in three tables, indexed the way the top-score tables are:

```cpp
std::array<StatSlice, kStatLevels>                           typeA;  // [level]
std::array<std::array<StatSlice, kStatVariants>, kStatLevels> typeB;  // [level][start height]
std::array<std::array<StatSlice, kStatVariants>, kStatLevels> typeC;  // [level][rise index]
```

`kStatLevels` is 10 and `kStatVariants` is 6, so there are 130 slices. Type A is picked by level alone and has no second axis.

Heart-mode rounds keep their own three tables in the same shapes — `typeAHeart`, `typeBHeart`, `typeCHeart` — because a heart round is the same difficulty played harder, and mixing its figures with a normal round's would misreport both. A round routes to one set or the other by `RoundCombination::heart`, read once at `beginRound`.

Two-player rounds keep a table of their own, indexed by the rules the round was played under and then by this side's own start height (0–5):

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

inline constexpr std::size_t kTwoPlayerRuleSets = 4;
constexpr std::size_t twoPlayerRuleSet(bool heart, const GameRules& rules) noexcept;

std::array<std::array<TwoPlayerSlice, kStatVariants>, kTwoPlayerRuleSets> twoPlayer;  // [rule set][own start height]
```

`twoPlayerRuleSet` gives a set of rules its index, one bit a rule: bit 0 is heart and bit 1 the ghost piece, so the sets run no rules, heart, ghost, heart and ghost. Name a slice through it rather than by number:

```cpp
const TwoPlayerSlice& slice = stats.twoPlayer[twoPlayerRuleSet(false, {.ghost = true})][3];  // the ghost piece on, from height 3
```

A two-player round routes by the rules of the game it belongs to ([`two-player.md`](two-player.md#the-rules)): the heart rule the master set (`GameFlowState::twoPlayerHeart`) and the rules the host set (`GameFlowState::twoPlayerRules`), not by this copy's own settings. A two-player round earns no score, so its `play.score` stays zero. A match is won, lost or abandoned, so `matchesWon + matchesLost + matchesAbandoned == matches`.

`StatsState` holds those seven tables, plus the three figures that are not folds over them: `applicationSeconds`, how long the program itself has run, which belongs to no round; `musicRounds`, how many rounds have been played under each music selection, indexed by `musicTypeIndex` — a song is not part of a combination, so there is nowhere in a slice for it to live; and `linkDrops`, how many times the other copy has left the link, which can happen before a start height is chosen. It also holds the round in progress, the match in progress (`TwoPlayerMatch`: whether one is open, its start height, its rules, this copy's side, and the rounds finished so far) and the session's own timing, which are working values and are not saved.

Which tables a fold reads is named by three small types in the same header:

```cpp
enum class StatScope   : std::uint8_t { NORMAL, HEART, ALL };         // the cartridge set, the heart set, both
enum class StatGhost   : std::uint8_t { OFF, ON, ALL };               // two-player without the ghost piece, with it, both
enum class StatPlayers : std::uint8_t { ONE, TWO, TWO_GHOST, ALL };   // the game types, two-player, its ghost rounds, everything

struct StatFilter {
    StatPlayers players = StatPlayers::ALL;
    StatScope   heart   = StatScope::ALL;
};
```

`StatFilter{}` is the whole game. The `players` choices are inclusive: `TWO` is every two-player round, and `TWO_GHOST` the ones among them played with the ghost piece on. The ghost axis reaches only the two-player table, because the rule exists only in a two-player game. All four types live in the stats data header rather than beside the folds, because `ScreenUiState` carries a `StatFilter` and a `StatGhost` and `stats.h` already includes the data header — the other placement would make the two headers include each other.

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

`beginRound` latches which combination the round is at, stamps the clock, and counts the round under the music it is being played to. `endRound` adds the round, its played time, and its score to the latched slice, and lets its length compete for that slice's longest. A round ended while it is paused (`GameFlowState::paused`) is as long as it was when the pause began. `recordDrop`, `recordPiece` and `recordLineClear` add to the latched slice as play happens; `recordPiece` is called from the same place and for the same event as `recordDrop`, which is what makes the seven per-shape counts sum to the drop count, and a kind outside the seven is ignored rather than written anywhere.

Three properties are worth knowing before wiring a new call site:

- **`beginRound` refuses while a demo is running.** It leaves the round closed, and every other call above does nothing while no round is open. That single gate is the whole of the attract-demo exclusion — a new recording call needs no gate of its own.
- **`endRound` is idempotent.** Calling it when no round is open does nothing, so several states may each call it without a round being counted twice. That is what lets a handler that runs every frame call it unconditionally on entry.
- **`beginRound` closes a round left open**, into the combination that round was started at. An abandonment costs a late close, never a leak into the next round.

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

`beginTwoPlayerRound` opens a two-player round in place of `beginRound`: it closes any round left open, latches this side's own start height (`marioStartHeight` on the master, `luigiStartHeight` on the slave), the heart rule and the host's rules, stamps the clock, counts the music, and opens the match block, under the same height and rules, if no match is open. A rule changing in the flow afterward leaves the round where it started. It does not arm an achievement round — the achievement set has nothing for two-player play — so a two-player top-out raises no round-end check. From there the round runs through `endRound`, `pauseRound`, `resumeRound`, `recordDrop`, `recordPiece` and `recordLineClear` like any other, into the `play` slice of its rules and start height.

The counts only two-player has arrive after `endRound` has closed the round block, so they find their slice through the match block instead, and each does nothing while no match is open:

- `recordTwoPlayerOutcome` counts the round's result — won, lost or drawn, a win or a loss split by whether it came from the lines or a top-out — and the side this copy played, and counts the round toward the match.
- `recordGarbageSent` and `recordGarbageReceived` add an attack's rows and count the attack.
- `recordMatchEnd` counts a match a side won (`ourWins` at `winningTally(twoPlayerRules)` is a win: five in a match to four, the rule's number otherwise), lets its round count compete for `longestMatchRounds`, and closes the match block. `recordMatchAbandoned` counts one that ended early and closes the block.

`recordLinkDropped` counts the other copy leaving a game both had accepted, whether or not a match is open. `foldTwoPlayerCounts` adds one set of two-player counts into another — every count adds, saturating, and `longestMatchRounds` takes the larger.

### The program's own time

```cpp
void beginSession(GameContext&, std::uint64_t nowNanos);
void bankApplicationTime(GameContext&, std::uint64_t nowNanos);
```

`beginSession` starts the session's clock; the host calls it once, after the saved totals are loaded. `bankApplicationTime` folds everything since the last call into `applicationSeconds` and keeps the part of a second that does not yet make a whole one, so a run of short banks adds up to what one long one would. Call it wherever the game already writes to disk.

## Reading it back

A rollup is a fold over slices: the running counts add and `longestRoundSeconds` takes the larger of the two. **Summing that field is the mistake to avoid** — it reports a length no round ever had.

Every argument that names tables is explicit, never defaulted, so every call site states which tables it means.

### The whole game

Four folds read the whole game, and each takes a `StatFilter`. Two-player play counts as a fourth mode beside the three game types: `players` decides whether the game types' tables, the two-player table, its ghost sets alone, or everything is read, and `heart` whether the cartridge set, the heart set, or both.

```cpp
StatSlice      lifetimeTotals(const StatsState&, StatFilter);
LongestRound   longestRound(const StatsState&, StatFilter);
FavoriteMode   favoriteMode(const StatsState&, StatFilter);
PreferredLevel preferredLevel(const StatsState&, StatFilter);   // one-player: see below
```

What a `players` choice reads is three calls, which the folds and the pages both ask:

```cpp
constexpr bool      statReadsOnePlayer(StatPlayers) noexcept;  // ONE and ALL
constexpr bool      statReadsTwoPlayer(StatPlayers) noexcept;  // TWO, TWO_GHOST and ALL
constexpr StatGhost statGhostOf(StatPlayers) noexcept;         // ON for TWO_GHOST, ALL for every other choice
```

`lifetimeTotals` folds the three game types' tables where the first holds, and the two-player table's `play` slices where the second does, in the ghost sets the third names, each under `heart`.

```cpp
struct LongestRound { std::uint32_t seconds; RoundCombination at; bool any; };
```

`longestRound` returns the longest single round and the slice it was found in. Within each table set it walks Type A by level, Type B and Type C by level and then by their second axis, and then the two-player rounds without the ghost piece and those with it, each by start height; it walks the cartridge set before the heart set. A tie goes to the first slice in that order, so a tie between a game type and two-player keeps the game type, one between a two-player round without the ghost piece and one with it keeps the round without it, and a cross-set tie keeps the cartridge slice. `at.heart` is the winning slice's own heart-ness, which is what lets an all-time record wear the heart.

`RoundCombination` (`src/state/game_flow_state.h`) carries `type`, `level`, `variant`, `hasVariant`, `heart` and `twoPlayer`. A two-player winner has `twoPlayer` set and its start height in `variant`, and `type` and `level` are not consulted; its label reads `2p-3`, whatever rules it was played under, because the ghost rule is not part of the combination. Type A leaves `hasVariant` false, which is what makes its label read `a-5` where Type B and Type C read `b-1-3`. `combinationOf` never sets `twoPlayer` — a two-player round is opened by `beginTwoPlayerRound` — so the top-score routing that reads it is unaffected.

```cpp
struct FavoriteMode   { GameType type; std::uint32_t rounds; bool any; bool twoPlayer; };
struct FavoriteMusic  { MusicType type; std::uint32_t rounds; bool any; };
struct PreferredLevel { std::uint8_t level; std::uint32_t rounds; bool any; bool heart; };

FavoriteMusic favoriteMusic(const StatsState&);                  // global: no filter
```

Each is an argmax over rounds played. `favoriteMode` weighs Type A, B and C where `statReadsOnePlayer(players)`, and two-player play where `statReadsTwoPlayer(players)`, counting the ghost rounds alone under `TWO_GHOST`; when two-player wins, `twoPlayer` is set and `type` is not consulted. `favoriteMusic` takes no filter: music is not part of a combination and is not split by heart, so it is always the whole game's.

`preferredLevel` is a one-player answer. A two-player round picks a start height rather than a level, so the two-player table is never a candidate, and under `TWO` and `TWO_GHOST` the result has `any == false`. Under a heart choice of `ALL` a normal level and the heart level of the same number are separate candidates, so a heart level can win in its own right — `PreferredLevel::heart` then says so, and a cross-set tie keeps the cartridge level.

Each result carries its own `any`, false when nothing the filter reads has been played, so a caller shows that rather than a first-slot default reading as a real answer. Ties go to the first in walk order — modes A, B, C, two-player; levels from 0 up; music selections from A up — which is the rule `longestRound` follows.

### One mode

```cpp
StatSlice     totalsFor(const StatsState&, GameType, StatScope);
std::uint32_t roundsFor(const StatsState&, GameType, StatScope);
std::uint32_t twoPlayerRounds(const StatsState&, StatScope heart, StatGhost ghost);
bool          heartEverRecorded(const StatsState&);
```

`totalsFor` and `roundsFor` read one game type, which is one-player by definition, so they take a `StatScope` alone. `twoPlayerRounds` is the same count for two-player play, in the heart sets and the ghost sets its arguments name. `heartEverRecorded` is a fold over the three game types' heart tables and the two-player table's heart sets, with the ghost piece and without it, for a single non-zero round count: it is the discovery gate the stats screens read (the heart half of a picker's axis stays hidden until a heart game has been played), and it needs no stored flag, because the heart tables themselves persist.

### A picker's selection

Two folds read what a picker names:

```cpp
struct StatSelection { GameType type; std::uint8_t level, variant; };
StatSlice totalsForSelection(const StatsState&, const StatSelection&);

struct TwoPlayerSelection { std::uint8_t height; StatGhost ghost; };  // both default to every one
TwoPlayerSlice twoPlayerTotals(const StatsState&, TwoPlayerSelection);
```

`totalsForSelection` carries heart on the **level axis** rather than in a field, because the level picker is where a game type's pages choose it: `level` 0-9 is a cartridge level, 10-19 the same number played in heart mode (heart level `level − 10`), and `kStatAxisAll` — or any value past the axis — folds every level of both sets. The variant axis is not overloaded; a heart Type B round is still `(level, height)`, and its heart-ness is the level half. Type A has no second axis, so its variant is not consulted whatever it holds. **Both axes folded returns exactly what `totalsFor` returns for that type under `ALL`.**

`twoPlayerTotals` carries heart on its height axis the same way: `height` 0-5 is a normal start height, 6-11 the same height under a heart rule, and `kStatAxisAll` or any value past the axis every height of both. `ghost` is an axis of its own: the rounds without the ghost piece, with it, or both. It folds `play` as every slice folds and `match` with `foldTwoPlayerCounts`. **With the height folded away, `play` is exactly what `lifetimeTotals` returns for `{.players = TWO}` with `ghost` at `ALL`, and for `{.players = TWO_GHOST}` with it at `ON`.**

Each pair is asserted against each other in the tests: two folds that could disagree would be two answers to one question. `kStatAxisAll` (`src/state/screen_ui_state.h`) sits outside the levels and variants rather than at index 0, because 0 is a level a player can pick.

### Showing a duration

```cpp
struct DurationText { std::array<char, 16> chars; std::uint8_t size;
                      std::string_view view() const; };
DurationText formatDuration(std::uint32_t seconds);
```

Carried by value, so it can be drawn straight away without outliving the call. The font has no colon: an hour and up reads `2h 05m`, below an hour reads `5m 03s`.

The font is the constraint on every string these screens draw. It has letters, digits, a period and a hyphen — no slash, no colon, no comma, no apostrophe — and `Glyphs` (`src/render/components/glyphs.h`) draws **nothing** for a character it cannot spell, so an unspellable character is a blank place rather than a compile error. That is why a combination reads `b-1-3`.

## The screens

Three machines and one content unit:

| Unit | What it is |
|---|---|
| `src/systems/list_screen.h` | A heading, a window of rows, a cursor that walks them, a row to act on; its picture `ListScreen`, `src/render/screens/list/` |
| `src/systems/page_screen.h` | A heading, a body the instance draws, up and down turning pages; its frame `PageFrame`, `src/render/screens/page/` |
| `src/systems/carousel_screen.h` | The toggle's own screen, as the enhancement rows' are ([settings.md](settings.md#the-screens-the-opener-rows-lead-to)) |
| `src/render/screens/stats_pages/` | Which pages each branch has, what is on them, and the picker (`stats_pages.h`); the lines and the pieces grid they are drawn with (`stat_line.h`, `pieces_grid.h`); the screen (`screen.h`) |

All of them are drawn as layers, from the frame each opens on, and none writes the background map or the object buffer. The title screen's picture is under them the whole time and is there, untouched, when B leaves the tree.

The statistics screen is a list instance, `STATS_MENU`, with six rows — `all time`, `mode a`, `mode b`, `mode c`, `2p`, `achievements` — whose order is `StatsBranch`'s. The title screen's stats item opens it through `openStatsMenu` (`src/systems/stats_screens.h`), which borrows the title screen's frame timer and demo gate (`enterPortScreen`, [settings.md](settings.md#what-the-screen-borrows)) and opens the list; its B gives them back and pops to the title screen. The achievements row carries how many achievements have been earned and opens the achievements screen (`openAchievementsScreen`, [achievements.md](achievements.md#the-screen)). Every other row opens **one** page-screen instance, `STATS_PAGE`, which forks on `ScreenUiState::statsBranch`; choosing a row starts that branch's picker on its aggregate and resets `ScreenUiState::statsFilter` to `StatFilter{}` and `ScreenUiState::statsGhost` to `StatGhost::ALL`.

```cpp
// src/systems/list_screen.h
struct ListWiring {
    std::function<std::string_view()>                                title;
    std::function<std::size_t()>                                     count;
    std::function<std::string(const GameContext&, std::size_t row)> rowText;
    std::function<void(GameContext&, std::size_t row)>              chose;
    std::function<void(GameContext&)>                               back;
};
void openListScreen(GameContext& game, GameState loop);
void installListHandlers(GameStateDispatcher& dispatcher, GameState loop, ListWiring wiring);
const ListWiring& listWiringFor(GameState loop);

// src/systems/page_screen.h
struct PageWiring {
    std::function<std::size_t(const GameContext&)>                        count;
    std::function<std::string_view(const GameContext&, std::size_t page)> title;
    std::function<void(GameContext&)>                                     back;
    std::function<bool(GameContext&, std::size_t page, int delta)>        walk;
    std::function<void(GameContext&, std::size_t page, int delta)>        adjust;
    std::function<bool(GameContext&)>                                     point;
};
void openPageScreen(GameContext& game, GameState loop);
void installPageHandlers(GameStateDispatcher& dispatcher, GameState loop, PageWiring wiring);
const PageWiring& pageWiringFor(GameState loop);
```

`openListScreen` starts the list on its first row with the window at the top, and `openPageScreen` on the first page; each shows the cursor, arms the blink, notes whether the mouse is over the picture, and enters `loop` through the navigation stack (`pushScreen`), so B comes back to the screen it was opened from. An installer installs the handler into `loop` and records the wiring, which the host's screen function reads; installing the same state again replaces it. An unset `back` pops the navigation stack.

**The list never holds a row.** `rowText` is asked for each row in the window as the screen is drawn, and for no row outside it, so a row whose words are a figure is formatted when it is asked for. The statistics screen's achievements row reads its word, a space and the count — `achievements 12`.

**The list's window** follows the cursor by as little as it can: one row when the cursor steps off an edge, so the rows a player was reading stay where they were. The handler settles it at the end of every frame, so a list that shortens brings the selection and the window inside it.

**The paged readout never holds a line either.** Its instance draws the page as the frame is built. `walk` is offered every vertical step **before** the page turns and returns true when it took it, which is what lets a page that owns rows make its own walk and the page turn one motion; `adjust` is left and right, which the machine has no meaning of its own for; `point` is the page's own mouse, offered after the arrows. The handler brings the page inside `count` at the start of every frame, so a branch with fewer pages than the last one visited shows its own last page.

**The buttons.** On the list, Up and Down walk the cursor with an end stop at each end and the menu move, A and Start report the row, and B goes back with the screen-change cue. On the paged readout, Up and Down are offered to `walk` and then turn the page, with an end stop at each end; Left and Right go to `adjust`; B goes back.

**The mouse.** On both, the right button anywhere and a click on the back arrow go back as B does, and the back arrow is drawn while the mouse is over the picture. On the list, moving onto a row puts the cursor there, shown at once, and a click on a row reports it as A does (`rowAt`, `src/render/screens/list/layout.h`: each visible row its own line, the screen's whole width); a click on an end indicator that is drawn walks the cursor one row that way. On the paged readout, a click on a page arrow that is drawn turns the page — the machine's own turn, so `walk` is not offered it and a page's rows are left where they are; then `point` is offered the frame. The statistics pages' `point` moves the picker's cursor onto the row the mouse is on, and a click there is also the row's selector's click (`selectorClick` at the row's layout): on an arrow it steps the value that way, nothing at the end it names, and on the words it changes the value to its next place, from `all`, the first place, to the axis's first value, and from its last value back round to `all`. The arrows are found where every screen's are (`pageUpArrowAt`, `pageDownArrowAt`, `src/systems/page_arrows.h`).

**The pictures.** `ListScreen` is a backdrop, the end indicators named `list-up` and `list-down` — up while there is list above the window, down while there is list below it — the heading centered on the heading row, each visible row's words from `kListTextCol` on its own line, the back arrow, and the cursor beside the selected row while the blink is on and the list is not empty. `PageFrame(keyStem, title, page, count, mouseHere, atlas, ramp)` is the paged readout's frame: the page arrows named `<keyStem>-up` and `<keyStem>-down` where there is a page that way, the heading, and the back arrow. The machine draws no cursor and no body; an instance's screen function draws the frame and then its page. `StatsPagesScreen` (`src/render/screens/stats_pages/screen.h`) is the statistics pages': a backdrop, then the frame (`stats-page`), the picker (`StatsPicker`) and the page (`StatsPage`). The host draws both in its run of declarative screens:

```cpp
// src/main.cpp, in the render callback
if (kirpich::render::statsPagesShown(game.flow.gameState)) {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::StatsPagesScreen(
        game.screens, game.stats, kirpich::systems::achievementsUnlocked(game),
        kirpich::systems::achievementsTotal(), game.screens.cursorVisible, tiles, paletteIndex);
    submit(screen);
    return;
}
```

Two things a new instance depends on:

- **The paged readout draws no cursor.** A readout has no selectable row. A page that does carry one draws it as part of its own body, where every other mark on the page comes from.
- **Up is not a way out.** B leaves a screen, here as everywhere else in the game.

### The pages

| Branch | Pages |
|---|---|
| All Time | `play time`, `rounds`, `score`, `clears`, `pieces`, `favorites` |
| Mode A, B, C | `figures`, `pieces` |
| 2p | `figures`, `rounds`, `matches`, `garbage`, `attacks`, `sides`, `pieces` |

`pieces` is the last page of every branch that has a picker and a `figures` page.

The All Time `rounds` page has a line per mode — `mode a`, `mode b`, `mode c` and `2p` — under the total. A mode the players row leaves out reads 0 on its own line rather than leaving it, so a figure is always found in the same place. Under the players row's `2p ghost` the `2p` line is the rounds played with the ghost piece. The `favorites` page names two-player play `2p` when it is the most played, and its `level` reads `none` under `two` and `2p ghost`.

The 2p pages show every count a two-player round or match keeps: `figures` is rounds, the time played, the longest round, lines and drops — no score, because a two-player round scores nothing; `rounds` is `won`, `lines`, `top out`, `lost`, `top out`, `lines`, `drawn`, each total followed by its two ways in `TwoPlayerCounts`' own order; `matches` is the match counts, the longest match in rounds, and `link lost`, which is `linkDrops` and is drawn whatever the picker reads, because a dropped link belongs to no start height; `garbage` and `attacks` are what was sent and received; `sides` is the rounds played as `mario` and as `luigi`.

### The picker

Every page carries its branch's picker at the top, and the figures under it are read for what it names, so they change as it moves:

| Branch | Rows | Values |
|---|---|---|
| All Time | `players`, `heart` | `all`, `one`, `two`, `2p ghost`; `all`, `normal`, `heart` |
| Mode A | `level` | `all`, then 0-9 |
| Mode B | `level`, `height` | `all`, then 0-9; `all`, then 0-5 |
| Mode C | `level`, `rise` | `all`, then 0-9; `all`, then 16, 14, 12, 10, 8, 6 |
| 2p | `height`, `ghost` | `all`, then 0-5; `all`, `off`, `on` |

`statsPickerRowCount(branch)` gives the row count. Every row opens on `all`, so a branch's aggregate, one value of an axis, and a single combination are one control scheme and none of them needs a page of its own. Left and right step the value on the cursor's row with an end stop at each end (`changeSelector` with `selectorPress`), and a click on a row is its selector's click ([above](#the-screens)); down walks the rows and then turns to the next page, and up does the same in reverse. A rise is shown as the interval the player picked, never as the 0-5 index it is stored at.

Each row is the shared `Selector` (`src/render/components/selector.h`) in the settings screen's own columns, one under the other from `kStatsPickerFirstRow`, the cursor on `kStatsCursorCol`. A row's places are `all` and then its axis's values, so it has one more place than `axisCount`. The All Time rows' values are words up to eight cells wide, wider than the three-cell field, so they take the wide layout the Display screen's `scaling` row uses (`wideOptionRowLayout`, `src/render/components/cell_grid.h`): the value from `kWideOptionValueCol`, at most `kWideOptionValueWidth` cells, the left arrow on `kWideOptionLeftArrowCol`. Every other row takes the narrow one (`optionRowLayout`). Each row's arrows are named `<label>-left` and `<label>-right`, after the row's label.

The All Time rows are the two halves of `ScreenUiState::statsFilter`. The 2p rows are `ScreenUiState::statsVariant`, the height, and `ScreenUiState::statsGhost`. The `program` and `achieved` lines on its `play time` page belong to the whole game rather than to any filter, so they show only while both rows read `all`.

### Heart on the screens

Once a heart game has been played (`heartEverRecorded`) — one-player or two-player — the heart half of each axis that carries heart opens:

- **A game type's `level` axis** reaches twice as far: positions 0-9 are the cartridge levels, 10-19 the same numbers in heart mode.
- **The 2p `height` axis** reaches twice as far the same way: 0-5, then 0-5 again under a heart rule.

Until then each stops at its last normal value. The All Time `heart` row is always there, with all three values, and so is the 2p `ghost` row, which never wears the heart: a heart height wears it on the `height` row.

While the All Time `heart` row reads `all`, a record that traces to a single heart round wears the heart: the longest round (its winning slice's heart-ness) and the preferred level (when its argmax is a heart level). The `players` row does not change that. Summed totals, the favorite mode and the favorite music never wear it.

The heart is `HeartGlyph(x, y, atlas, ramp)` (`src/render/components/heart_glyph.h`), in the cell after a heart position's value on a picker (a heart level, a heart height, or the `heart` value of the All Time row), and one cell past the shared value column on an all-time record. It is `CharTile::HEART` (`$27`), the glyph the round's own panel draws, drawn through the plain object palette whose lightest shade is see-through, so over the pages' backdrop it reads as the background tile does. It is its own component because the glyph has no letter for `Glyphs` to spell.

### Drawing a line

```cpp
// src/render/screens/stats_pages/stat_line.h
Sprites StatLine(std::string_view label, std::uint32_t value, std::uint8_t digitPairs, std::size_t line,
                 const TileAtlas& atlas, std::uint8_t ramp);
Sprites StatTextLine(std::string_view label, std::string_view value, std::size_t line, const TileAtlas& atlas,
                     std::uint8_t ramp);
Sprites StatNumber(std::uint32_t value, std::uint8_t digitPairs, std::size_t col, std::size_t line,
                   const TileAtlas& atlas, std::uint8_t ramp);
```

The label starts at `kStatsLabelCol` and the value ends at `kStatsValueEndCol`, so the numbers line up down the page. A number is drawn by the printer's law (`drawNumber`, `src/systems/readouts.h`) in a field of `2 × digitPairs` cells: right-aligned, its leading zeros left blank, zero drawn as `0`, and the digits above the field's width dropped. **So the width is per figure and has to be chosen for what it draws.** A lifetime score wants five pairs and leaves seven cells for its label; a clear count is happy with three and leaves eleven. `StatTextLine`'s value ends on the same column, or starts on the label's when it is wider than the room left. `StatNumber` is the field alone, which the pieces grid draws its counts with.

## Which combination a round is at

```cpp
RoundCombination combinationOf(const GameFlowState&);
```

One derivation, in `src/state/game_flow_state.h`, used by both the statistics and the top-score slice selection. A round's score and a round's counts have to reach the same slice; two readings of the same flow state could drift apart. A game type this does not recognize resolves to Type A, which is the fall-through the top-score selection takes.

## Persistence

`src/state/stats_persistence.h` — document `"stats"`, schema version 2, a fixed 8860-byte image: the Type B block, then Type A, then Type C (the top-score document's own order), then the application total, then the per-music round counts. A slice is its seventeen counts as little-endian 32-bit values in declaration order. Version 1 held ten counts a slice and no music block; its migration widens each slice in place and appends the block, so a document written before the per-shape counts existed loads with those counts at zero.

```cpp
bool saveStats(const StatsState&, retropp::SaveStore&);
bool loadStats(retropp::SaveStore&, StatsState&);
bool saveStatsHeart(const StatsState&, retropp::SaveStore&);
bool loadStatsHeart(retropp::SaveStore&, StatsState&);
bool saveStatsTwoPlayer(const StatsState&, retropp::SaveStore&);
bool loadStatsTwoPlayer(retropp::SaveStore&, StatsState&);
```

The heart tables save to their own `"stats-heart"` document, schema version 1, carrying the three heart slice tables alone — `applicationSeconds` and `musicRounds` are global and stay in `"stats"`.

The two-player table saves to `"stats-2p"`, schema version 2, a fixed 3364-byte image (`kStatsTwoPlayerImageBytes`): the four rule sets in `twoPlayerRuleSet` order, each its six start heights, each height its `play` slice's seventeen counts and then its eighteen two-player counts in declaration order, all little-endian 32-bit; then `linkDrops`. Version 1 (`kStatsTwoPlayerImageBytesV1`, 1684 bytes) holds the first two sets, no rules and heart, and `linkDrops`. Its migration, `migrateStatsTwoPlayerV1ToV2`, puts the two ghost sets at zero between them and the link drops, so every figure stays in the set it was recorded in.

The `"stats"` document carries none of the heart or two-player figures, so its image is the same whatever they hold. The three documents are read and written independently, each naming its own schema version before its own read.

An absent document is an ordinary first run and leaves the tables empty. A corrupt or wrong-length one is logged, leaves the tables empty, and leaves the damaged file where it is.

**Each loader declares its document's schema version on the store, and registers its document's migrations there, immediately before it reads.** The version and the migration chain belong to the store, not to the document, and this store also carries the settings and the top scores at versions of their own, so whichever loader is about to read has to be the one that last said which version it means. The store keeps one step for each version it migrates from, the last one registered: `loadStats` and `loadStatsTwoPlayer` both migrate from version 1, and each has its own step in place for its own read.

## Where each call is wired

| Call | Site |
|---|---|
| `beginRound` | `initGame` (`src/systems/gameplay.cpp`), before the score is cleared |
| `beginTwoPlayerRound` | the bulk transfer's end (`finishBulkTransfer`, `src/systems/two_player_setup.cpp`), on both copies |
| `endRound` | `initGameOver`; `typeBVictoryJingle` and `initBonusEnding` (`src/systems/type_b_ending.cpp`), the two states a won Type B round reaches; `twoPlayerGame`'s lines-done and top-out branches and `readRoundStatus`'s `$AA` (`src/systems/two_player_round.cpp`); `peerLeft` (`src/systems/link_notice.cpp`); `closePlay` in `src/main.cpp`, which the reset, the settings screen's quit to the title screen and the exit guard each call |
| `pauseRound` / `resumeRound` | `handleStartSelect` (`src/systems/gameplay.cpp`), the one-player path; `applyTwoPlayerPause` (the same file), on both copies of a two-player round |
| `recordTwoPlayerOutcome` | the round-end barrier in `twoPlayerRoundEnd` (`src/systems/two_player_victory.cpp`) |
| `recordGarbageSent` / `recordGarbageReceived` | the attack's compose and its apply in `src/systems/two_player_round.cpp` |
| `recordMatchEnd` | the rematch barrier in `twoPlayerRematch`, once a tally has won the match (`matchWon`) |
| `recordMatchAbandoned` | `peerLeft`; `closePlay` in `src/main.cpp` |
| `recordLinkDropped` | `peerLeft` |
| `recordDrop`, `recordPiece` | `lockPieceIntoBackground` (`src/systems/piece.cpp`), the same site |
| `recordLineClear` | the per-kind tally in `src/systems/line_clear.cpp` |
| the screens | `installStatsScreens` (`src/systems/stats_screens.cpp`), from `src/main.cpp` |
| `beginSession`, `bankApplicationTime` | `src/main.cpp` |
| `loadStats`, `loadStatsHeart`, `loadStatsTwoPlayer` | `bootGame` (`src/systems/boot.cpp`) |
| `saveStats`, `saveStatsHeart`, `saveStatsTwoPlayer` | `src/main.cpp`, on a submitted top score, in the exit guard, as the program leaves the screen, and from the settings screen's statistics reset |

The exit guard is a `RunLoop::exitAction`. Every way of ending the run routes through it — the settings screen's `desktop` and `yes` answers, the window's close button, and the platform's quit gesture — so it is the one place a round in progress is closed before the program tears down. The `title` answer ends the round and not the run: it closes the round through `SettingsWiring::leaveRound` ([settings.md](settings.md#the-screens)).

The statistics also go down as the program leaves the screen, through the platform's suspend action the host registers beside the exit guard: Android puts a program away and may end it without the exit guard ever running. On the desktop the action never runs.

`softReset` (`src/systems/boot.cpp`) carries `StatsState` across the reset chord, whole. The session's stamp is part of what survives: zeroing it would leave the next reading measuring from the clock's origin. The reset closure abandons an open match before it resets, so the match block that survives is closed.

## Adding a count

1. Add the field to `StatSlice` and to `putSlice` / `takeSlice` in `stats_persistence.cpp`, in the same order.
2. Raise `kStatSliceCounts`. `kStatSliceBytes` and `kStatsImageBytes` follow from it.
3. Raise `kStatsSchemaVersion` and register a migration in `loadStats` that grows an older image.
4. Add the field to `fold` in `stats.cpp` — `addSaturating` for a running count, `std::max` for anything that is a largest-so-far.
5. Record it wherever it happens, through a call that returns early while no round is open.
6. Show it: a line on the page it belongs to (`src/render/screens/stats_pages/stats_pages.cpp`, the page's `figure` call, which draws a `StatLine`), at a width wide enough for what it draws.

A two-player count goes in `TwoPlayerCounts` instead: add it to the struct, to `putTwoPlayerSlice` / `takeTwoPlayerSlice` in `stats_persistence.cpp` in the same order, to `kTwoPlayerCountsBytes`, and to `foldTwoPlayerCounts`; raise `kStatsTwoPlayerSchemaVersion` with a migration in `loadStatsTwoPlayer`; record it through a call that returns early while no match is open; and show it on a 2p page. A `static_assert` in `stats_persistence.cpp` holds the struct and the byte count together.

## Adding a rule

A rule a host can set ([`two-player.md`](two-player.md#where-to-change-things)) is also a way to tell its rounds apart:

1. Give it the next bit in `twoPlayerRuleSet` and double `kTwoPlayerRuleSets`. Keep the bits the other rules have, so the sets already on disk keep their places.
2. Raise `kStatsTwoPlayerSchemaVersion` and register a migration in `loadStatsTwoPlayer` that puts the new sets at zero behind the old ones, before `linkDrops`. `kStatsTwoPlayerImageBytes` follows from the count of sets.
3. Walk its bit in `forEachTwoPlayerSet` (`stats.cpp`), the one place a choice is turned into the sets it reads.
4. Show it: a row in the 2p picker and a value on the All Time `players` row (`src/render/screens/stats_pages/stats_pages.cpp`). A picker has room for two rows (`kStatsPickerMaxRows`); a third row does not fit over the pieces page.

## Adding a page

A page is a row in the branch's title table and a case in its page function (`allTimePage`, `modePage` or `twoPlayerPage` in `stats_pages.cpp`). Raise nothing else: the count comes from the table's own size, the frame's arrows follow the count, and the picker is unaffected. Every page sits under its branch's picker, in these rows of the cell grid:

| Rows | What |
|---|---|
| 2 | the heading |
| 4-5 | the picker, one row per axis |
| 7-15 | the pieces grid (`statsPieceLine`, `statsPieceCountLine`), on the page that has one |
| 9-15 | the figures, one to a row from `kStatsModeFirstLine` |
| 16 | the down arrow |

So a page holds seven figures at most, and a label beside a three-pair figure is at most nine cells. A pieces page is one `statsPageIsPieces` names, and draws the pieces grid (`PiecesGrid`, `src/render/screens/stats_pages/pieces_grid.h`): the seven shapes, each named `stats-piece-<kind>`, and their counts.
