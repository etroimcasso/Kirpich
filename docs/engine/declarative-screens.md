# Declarative screens

How a screen the port writes itself puts a picture together: as components, each a function that returns what it is, assembled into layers the engine reconciles. This page covers the return types, the three layer aggregates and the options they forward, the lifetime rule that makes a span safe, the components any screen can use, and how a screen reaches the frame.

Screens carried over from the cartridge work the other way — they write into a background map and an object buffer, and [rendering.md](rendering.md) covers that path. Every one of the port's own screens is built from components. The two are separate: a screen is built one way or the other, never half of each.

## The shape

A component is a function of what it is given, and it returns the primitives it is. Nothing is remembered between frames, and nothing is drawn — the whole picture is a value, computed from state each frame, and the engine compares it against last frame's to decide what to upload.

Three kinds, and what each returns (`src/render/types.h`):

| Kind | Returns |
|---|---|
| A leaf, or a group of them — a badge, a run of text, a grid, a panel | its primitives: `Sprites` or `Cells` |
| An aggregate — one that gathers components onto a layer | a `DrawLayer` |
| A screen | its layers: `Layers` |

```cpp
using Sprites = std::vector<retropp::Sprite>;
using Cells   = std::vector<retropp::TileCell>;
using Regions = std::vector<retropp::Region>;
using Layers  = std::vector<retropp::DrawLayer>;
```

A component is named for the component it is — `AchievementBadge`, `BadgeGrid`, `Glyphs` — not for the act of producing one. The call is the declaration.

## The three aggregates

```cpp
DrawLayer BackgroundLayer(std::string_view key, std::int32_t z, Cells cells,
                          LayerOptions options = {});
DrawLayer SpriteLayer(std::string_view key, std::int32_t z,
                      std::initializer_list<Sprites> children, LayerOptions options = {});
DrawLayer TileLayer(std::string_view key, std::int32_t z, Cells cells,
                    int widthInTiles, int heightInTiles, LayerOptions options = {});
```

`BackgroundLayer` takes the 20 × 18 cells a background component returned. `SpriteLayer` takes its children declared as a list and concatenates them in order. `TileLayer` takes cells that are not a whole screen, with the size of their grid, and `options.scroll` places it: screen pixel `(x, y)` shows grid pixel `(x + scroll.x, y + scroll.y)`, so a scroll of `{-160, 0}` puts the grid's top left corner at `(160, 0)`. Both tile layers wrap with `TileWrap::Blank`, so a layer ends where its cells do and what is beneath shows past them.

All three size the layer to the Game Boy's picture. The host sizes it again to the picture it draws into, and moves it when the screen is centered there ([rendering.md](rendering.md#the-picture--srcsystemspictureh-srcrenderpictureh)), so a component places everything on the Game Boy's 160 × 144 and never asks which picture is up.

An aggregate owns a layer's name, its depth and what is on it. Everything else passes through:

```cpp
struct LayerOptions {
    retropp::LayerScroll                    scroll{};
    float                                   alpha = 1.0f;
    retropp::BlendMode                      blend = retropp::BlendMode::Normal;
    std::vector<retropp::ScreenSpaceEffect> effects{};
    std::vector<retropp::Region>            regions{};
    retropp::Transform                      transform{};
    retropp::DisplacementEdge               transformEdge = retropp::DisplacementEdge::Blank;
};
```

The defaults are the engine's own, so leaving `options` out draws exactly as the layer would have. A caller fades, tints, transforms or confines an effect to a shape without the aggregate knowing what any of it means.

### Lifetime — why an aggregate keeps what it is handed

`TileContent::cells` and `SpriteContent::sprites` are spans the renderer reads while it draws the frame, so the storage behind them has to outlive the submission. Each aggregate keeps what it was handed under its own key and replaces it the next time that key is drawn. Nothing is appended, and a component never takes storage as an out-parameter.

The consequence for a caller: **a layer key is an identity, not a label.** Two layers submitted under one key in the same frame would have the second overwrite the first's content while both still point at it.

## The components any screen can use

These live in `src/render/components/`, one to a file, because more than one screen can use them. A screen's own components live in its folder under `src/render/screens/`.

```cpp
Sprites Glyphs(std::string_view text, int x, int y, int pitch,
               const TileAtlas& atlas, std::uint8_t ramp,
               std::optional<GlyphUnderline> underline = std::nullopt);
Sprites DimGlyphs(std::string_view text, int x, int y, int pitch,
                  const TileAtlas& atlas, std::uint8_t ramp,
                  std::optional<GlyphUnderline> underline = std::nullopt);
Sprites SelectedGlyphs(std::string_view text, int x, int y, int pitch,
                       const TileAtlas& atlas, std::uint8_t ramp,
                       std::optional<GlyphUnderline> underline = std::nullopt);
std::vector<std::string_view> wrapText(std::string_view text, std::size_t width);
Sprites NoticeLines(std::span<const std::string_view> passages, int y, int step, int width,
                    int dots, const TileAtlas& atlas, std::uint8_t ramp);
int     noticeLineCount(std::span<const std::string_view> passages, int width);
Cells   Backdrop(const TileAtlas& atlas, std::uint8_t ramp);
Sprites QuestionMark(std::string_view keyStem, int x, int y,
                     const TileAtlas& atlas, std::uint8_t ramp);
Sprites ProfileIcon(std::string_view key, int x, int y, const IconSheet& sheet,
                    const TileAtlas& atlas, std::uint8_t ramp);
Sprites RoleFace(std::string_view keyStem, kirpich::SerialRole role, int x, int y,
                 const TileAtlas& atlas, std::uint8_t ramp);
Sprites PlayerCard(std::string_view keyStem, const kirpich::LinkedProfile& profile,
                   kirpich::SerialRole role, const IconSheet& sheet, const PlayerCardLayout& at,
                   const TileAtlas& atlas, std::uint8_t ramp);
Regions BoxBorder(std::string_view keyStem, float x, float y, float w, float h,
                  float thickness, retropp::Rgba8 color);
Regions SelectionCorners(std::string_view key, float x, float y, float w, float h,
                         retropp::Rgba8 colour);
Sprites Arrow(std::string key, int x, int y, ArrowDirection direction, std::int32_t z,
              const TileAtlas& atlas, std::uint8_t ramp);
Sprites PageArrows(std::string_view keyStem, bool up, bool down,
                   const TileAtlas& atlas, std::uint8_t ramp);
Sprites PiecePreview(std::string_view keyStem, const TileAtlas& atlas, std::uint8_t ramp);
Sprites SlidingPiece(std::string_view keyStem, kirpich::PieceKind kind, int trackX, int y,
                     int offset, std::int32_t z, const TileAtlas& atlas, std::uint8_t ramp);
Sprites PalettePreview(const TileAtlas& atlas, std::uint8_t ramp,
                       std::optional<std::uint8_t> level = std::nullopt);
Cells   PreviewBackdrop(const TileAtlas& atlas, std::uint8_t ramp);
Regions ColorSwatch(std::string_view keyStem, const std::array<retropp::Rgba8, 4>& colors,
                    int x, int y, int square);
Sprites BackButton(bool mouseHere, const TileAtlas& atlas, std::uint8_t ramp);
DrawLayer YesNoQuestion(std::string_view key, std::string_view title, std::string_view firstLine,
                        std::string_view secondLine, bool yes, bool blinkOn,
                        const TileAtlas& atlas, std::uint8_t ramp);
DrawLayer TwoChoiceQuestion(std::string_view key, std::string_view title, std::string_view firstLine,
                            std::string_view secondLine, std::string_view left, std::string_view right,
                            bool onRight, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);
DrawLayer StackedChoiceQuestion(std::string_view key, std::string_view title, std::string_view firstLine,
                                std::string_view secondLine, std::string_view upper, std::string_view lower,
                                bool onLower, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);
Sprites TextField(std::string_view key, const kirpich::systems::TextField& field,
                  const TextFieldLayout& layout, TextFieldLook look, bool blinkOn,
                  const TileAtlas& atlas, std::uint8_t ramp);
Sprites NumberEntry(std::string_view key, const kirpich::systems::NumberEntry& entry,
                    NumberEntryLayout layout, NumberEntryLook look,
                    const TileAtlas& atlas, std::uint8_t ramp);
Sprites Selector(const SelectorLayout& layout, std::string_view label, std::string_view option,
                 int index, int count, const SelectorLook& look, const TileAtlas& atlas, std::uint8_t ramp);
Sprites WarningIcon(int x, int y, const TileAtlas& atlas, std::uint8_t ramp);
Sprites WarningNotice(std::span<const std::string_view> lines, const TileAtlas& atlas, std::uint8_t ramp);
```

Six more are each described with the screens that use them: `PieceShape`, one piece at its spawn orientation ([settings.md](settings.md)), `BodyLines`, a carousel's description ([settings.md](settings.md#the-screens-the-opener-rows-lead-to)), `DmgNote`, `DmgTintNote` and `RotationNote`, the settings screen's notes ([settings.md](settings.md), [dmg-mode.md](dmg-mode.md)), and `HeartGlyph`, the statistics pages' heart ([statistics.md](statistics.md)).

`Glyphs` is a run of text as one sprite per character, placed by pixel rather than on the eight-pixel cell grid, drawn through an object palette so only the ink lands. **The font has the letters, the digits, a period and a hyphen; an asterisk, a colon, the two parentheses, an underscore, a vertical bar, a question mark and an exclamation mark draw from the port's own extras sheet** (`src/render/glyph_extras.h`) through the same palettes. A character neither can spell keeps its place in the run and draws nothing. Each glyph is named for where it sits, so a run holds its identity between frames without the caller naming it.

`DimGlyphs` and `SelectedGlyphs` are the same run through the ramp's other two font object palettes, under the same names: dim is inked in the light shade, for text present but with nothing to do; selected is inked in the dark shade, for text being edited. A run that changes between the three keeps its identity.

Any of the three can be underlined. `GlyphUnderline{}` is the title screen's line, one pixel high in the ramp's light shade, under every place of the run, spaces included. It stands `kUnderlineDrop` (7) pixels below the top of the run, where it touches the letters; an offset of `{.y = 1}` leaves the blank row the title's own items have. It is unbroken at a pitch of eight or less, and each of its tiles is named `glyph-line-<x>-<y>` after its place.

```cpp
struct PaletteColor { retropp::PaletteId palette{}; std::uint16_t index = 0; };   // one entry of any uploaded palette
struct PixelOffset  { int x = 0, y = 0; };                                        // right and down positive, left and up negative
struct GlyphUnderline {
    std::optional<PaletteColor> color{};    // the ramp's light shade when unset
    PixelOffset                 offset{};   // from where the line stands with none
};

// `all-time` on the Profile screen: a pixel clear of the letters, as on the title screen
Glyphs("all-time", x, y, 8, atlas, ramp, GlyphUnderline{.offset = {.y = 1}});

// in the ramp's darkest shade, and in the sixth color of a palette the game uploaded itself
Glyphs("new", x, y, 8, atlas, ramp, GlyphUnderline{.color = PaletteColor{palettesFor(atlas, ramp).content, 0}});
Glyphs("new", x, y, 8, atlas, ramp, GlyphUnderline{.color = PaletteColor{mine, 5}});
```

`color` takes any entry of any palette the renderer holds, not only the game's ramps, and it follows that palette when its colors change (`Renderer::updatePalette`). The index must be inside the palette: a `PaletteId` does not carry its length, so one past the end names a color of some other palette. `paletteFrom(color)` is the palette that reads a `PaletteColor` at index 0, for any art that inks one index. A line moved up into the run is drawn over the letters.

`Arrow` is one sprite: the game's selector tile (`kSelectorTile`, `src/state/display_state.h`) from the copyright-and-title art, pointing `RIGHT` as drawn, `LEFT` flipped, `UP` and `DOWN` turned a quarter. Every arrow the render layer draws is one. `PageArrows` is a screen's pair of page arrows built from it: `<keyStem>-up` above the heading and `<keyStem>-down` below the body, on the center column, each only while its flag is set, at `kPageArrowZ` (100). Their places are public, for a screen that hit-tests them or stands a lone arrow in the same column: `kPageArrowX` (80), `kPageUpArrowY` (8) and `kPageDownArrowY` (128).

`PiecePreview` is the seven pieces at their spawn orientation in two centered rows, L J I O over S Z T, at a fixed place every screen shares (`kPiecePreviewFirstRowY`, `kPiecePreviewSecondRowY`), each part named `<keyStem>-<kind>-<part>`.

`SlidingPiece` is one piece sliding along a track: the shape of `kind` at `(trackX + offset, y)`, each part named `<keyStem>-<part>`, so it keeps its identity as it moves. The caller owns the offset and moves it in its logic on the tick; the component only places the piece where the offset says. The DMG screen slides the square along the foot of its preview so the ghosting has something to trail behind.

`PalettePreview` is what a palette looks like in use: the words `selected`, `unselected` and `dimmed`, each through the ink it names and centered, then `PiecePreview("preview-piece", …)`, and under the pieces, when `level` holds one, the `level` item: a `Selector` laid out by `kPalettePreviewLevelLayout`, reading the word `level` and the level's number with its arrows named `preview-level-…`, an up and a down arrow beside the left and right ones (`Selector`, below). `PreviewBackdrop` is the backdrop it stands on, with the playfield's brick wall down each edge of the screen — the walls are background cells, at `kPreviewWallLeftColumn` and `kPreviewWallRightColumn`. A screen shows the two while Select is held, drawn through the palette being judged (see [settings.md](settings.md)).

`ColorSwatch` is a palette's four colors as four opaque `ColorFill` squares of `square` pixels, abutting from (x, y), named `<keyStem>-<i>`; it goes in a layer's `regions`.

`YesNoQuestion` is the question that guards an action that cannot be taken back, as the layer it takes the screen with (key `key`, depth `kQuestionZ`, 10): the title on the heading row, the question on two centered lines, and `no` and `yes` with a hyphen cursor before the answer `yes` names, drawn only while `blinkOn`. `TwoChoiceQuestion` is the same with answers of the caller's own, `onRight` saying which the cursor is on, and `StackedChoiceQuestion` the same with the two answers one above the other; the second line of any of them may be empty. What their buttons and the mouse do is shared too ([A question](#a-question)).

`BackButton` is the arrow a mouse clicks to go back: one sprite, `back-button`, at the top left of the screen, and nothing while `mouseHere` is false. Its place, when it is there and what a click on it is are shared too ([A back arrow](#a-back-arrow)). `ForwardButton` is its mirror for going on: one sprite, `forward-button`, the back arrow's glyph flipped at the bottom right, growing and shrinking about its middle with the simulation's tick, and nothing while `mouseHere` is false ([A forward arrow](#a-forward-arrow)).

`TextField` is the picture of a text field, `systems::TextField` ([input.md](input.md#a-text-field)), whichever screen holds it: its places a glyph apart from the layout's (x, y), `placesPerLine` to a line, each line `lineGap` below the last. A place nothing is written in draws `emptyPlace`, or nothing where the layout leaves it out.

```cpp
struct TextFieldLayout {
    int x = 0, y = 0;
    int placesPerLine = 40;              // kTextFieldCapacity: one line
    int lineGap = 16;                    // two glyphs, which leaves the arrows room between lines
    std::string_view emptyPlace = " ";
};
enum class TextFieldLook : std::uint8_t { PLAIN, FOCUSED, DIMMED };

constexpr std::optional<int> textFieldPlaceAt(const TextFieldLayout&, int limit, int x, int y) noexcept;
constexpr int textFieldArrowAt(const TextFieldLayout&, int place, int x, int y) noexcept;   // 1 up, -1 down, 0 neither
```

The last two say what of a field the mouse is over, for a screen whose fields take a click. `clickTextField` acts on a left click with them: on a picked place's arrow it turns the place, and on a place it picks it ([input.md](input.md#a-text-field)). A place is its line's whole gap high, so there is no dead space between two lines.

A `FOCUSED` field, the one the cursor is on, draws through `SelectedGlyphs`; its picked place is drawn only while `blinkOn`, and an up and a down arrow, `<key>-up` and `<key>-down`, stand `kTextFieldArrowRise` above and below it. A `PLAIN` one draws through `Glyphs` and a `DIMMED` one, which takes no press, through `DimGlyphs`, neither with arrows. The component returns sprites and draws no words of its own, so a field sits among a screen's rows, as the connect screens' address and passwords do, or on a name screen ([below](#a-name-screen)), as the rotation editor's name and the profile's username do. Every field shows an underscore in each empty place (`kTextFieldUnderscore`).

`NumberEntry` is the picture of a number entry, `systems::NumberEntry` ([input.md](input.md#a-number-entry)), whichever screen holds it: every place of it a glyph apart from the layout's (x, y), zeros before the value.

```cpp
struct NumberEntryLayout { int x = 0, y = 0; };   // the first digit's top-left corner
enum class NumberEntryLook : std::uint8_t { PLAIN, FOCUSED, DIMMED };

enum class NumberEntryPart : std::uint8_t { DIGIT, UP_ARROW, DOWN_ARROW, LEFT_ARROW, RIGHT_ARROW };
struct NumberEntryHit { NumberEntryPart part; int digit; };   // digit: the place, for DIGIT
std::optional<NumberEntryHit> numberEntryHit(const NumberEntryLayout&, const kirpich::systems::NumberEntry&,
                                             int x, int y) noexcept;
```

A `FOCUSED` entry, one being entered, draws its digits through `SelectedGlyphs`, with up to four arrows, each only where it acts: `<key>-left` a glyph before the digits while the pick can move left, `<key>-right` just after them while it can move right, and `<key>-up` and `<key>-down` `kNumberEntryArrowRise` (8) over and under the picked digit while a step that way changes the value. No place blinks: the selected ink says the value is entered and the arrows say which place is picked. A `PLAIN` entry draws through `Glyphs` and a `DIMMED` one through `DimGlyphs`, neither with arrows. `numberEntryHit` says which digit or arrow of a focused entry is under a pixel, reading the same arrows the picture draws; `clickNumberEntry` acts on a left click with it. The palette editor's channels are entries.

`Selector` is a row reading one of a list of options, any number of them: the label, the option, and an arrow either side of the option while there is an option that way - `<key>-left` while `index` is past the first, `<key>-right` while it is before the last, both on the option's line. A layout can add an up arrow, `<key>-up`, drawn exactly when the right arrow is, and a down arrow, `<key>-down`, drawn exactly when the left arrow is, for a selector a player also steps with Up and Down. The label and the option are named by position, as `Glyphs` names them, so a row keeps its identity as its look changes.

```cpp
struct SelectorArrowSpot { int x = 0, y = 0; };                          // an up or down arrow's top-left

struct SelectorLayout {
    int labelX = 0, leftArrowX = 0, valueX = 0, rightArrowX = 0, y = 0;   // the option and its arrows on the line at y
    std::int32_t arrowZ = 30;
    int labelY = y;                                                      // the label's line; the option's unless given
    std::optional<SelectorArrowSpot> upArrow{};                          // a step forward, with the right arrow
    std::optional<SelectorArrowSpot> downArrow{};                        // a step back, with the left arrow
};

enum class SelectorInk : std::uint8_t { INK, DIM, SELECTED };   // the option through Glyphs, DimGlyphs or SelectedGlyphs

struct SelectorLook {
    bool                          locked = false;              // the whole row dimmed, no arrows
    SelectorInk                   option = SelectorInk::INK;   // the option's ink while not locked
    std::optional<GlyphUnderline> underline{};                 // under the option
    std::string_view              key{};                       // the arrows' names; the label's when empty
};

constexpr int selectorClickStep(const SelectorLayout&, int x) noexcept;      // -1, +1 on an arrow's column, 0 elsewhere
constexpr int selectorArrowAt(const SelectorLayout&, int x, int y) noexcept;  // +1 on the up arrow's square, -1 the down's

// src/systems/selector.h
struct SelectorInput { int step = 0; };                    // a step of that many options, negative back, or a cycle (0)
constexpr SelectorInput selectorPress(int step) noexcept;  // -1 Left, +1 Right, or as many as the press moves
constexpr SelectorInput selectorClick(const SelectorLayout&, int x) noexcept;
constexpr SelectorInput selectorClick(const SelectorLayout&, int x, int y, int verticalStep) noexcept;
bool changeSelector(GameContext&, int& index, int count, SelectorInput);    // true when it changed
```

`SelectorLook{}` draws the label and the option in ink with nothing underlined and names the arrows after the label. A `locked` row takes no change: label and option draw through `DimGlyphs` with no arrows, whatever `option` names. `option` dims the option alone - a slot that holds nothing yet, which the selector still steps onto - or draws it through `SelectedGlyphs`, for an option being edited; the label stays in ink. `underline` draws a `GlyphUnderline` under the option, as `Glyphs` draws one. `key` names the arrows where the label would make a poor name or there is no label: an empty label draws nothing, so a row that is only its option - the Profile screen's page word - is a selector with no label and a key of its own. A layout with a `labelY` of its own stands the label on that line and the option and the arrows on `y`: Hide My 1P Stats has its word on the edit profile menu's row and its value on the line under it.

```cpp
// the Profile screen's page word: no label, underlined, the arrows `profile-page-left` and `-right`
Selector(pageSelectorLayout(page), {}, pageWord(page), place.index, place.count,
         {.underline = GlyphUnderline{.offset = {.y = 1}}, .key = "profile-page"}, atlas, ramp)

// the palette editor's preset row: an empty slot's number dimmed, the label and the arrows as they are
Selector(kPresetLayout, "preset", padded(preset, 2), static_cast<int>(preset) - 1,
         static_cast<int>(kirpich::kCustomPaletteSlotCount),
         {.option = empty ? SelectorInk::DIM : SelectorInk::INK}, atlas, ramp)

// the `level` item under a held preview: four arrows, named `preview-level-left`, `-right`, `-up` and `-down`
Selector(kPalettePreviewLevelLayout, "level", std::to_string(level), level,
         static_cast<int>(kirpich::kRotationLevelCount), {.key = "preview-level"}, atlas, ramp)

// the rotation editor's entered number: in the selected ink, its place on the palette walk
Selector(cellSelectorLayout(level), digit + ":", number, place.index, place.count,
         {.option = SelectorInk::SELECTED, .key = "rotation-editor-number"}, atlas, ramp)
```

Its input is beside it (`src/systems/selector.h`), one function every selector changes through: `changeSelector`, handed a press or a click. Left and Right (`selectorPress(-1)` and `selectorPress(+1)`) step through the options in their order with an end stop at each end that does nothing and says nothing. A press can step more than one option - the rotation editor's Up and Down step ten - and goes as far as there are options that way: it stops on the first or the last, and is an end stop only when the index already stands there. A left click (`selectorClick`, at the layout the row is drawn with) on one of its arrows' columns steps that way, and does nothing at the end that arrow names; a left click anywhere else on the row - the label, the option - cycles to the next option, from the last back to the first, so a click on the words of a selector of two gives it its other option. On a layout with an up and a down arrow, `selectorClick(layout, x, y, verticalStep)` reads their squares first, a step of `verticalStep` on or back, and otherwise the column. Each change cues TINK. The screen holds the index - or a value it maps to one - finds which row a press or a click is for, hands it to `changeSelector`, and writes back the option it lands on. The screen also decides when a press fires - once, or again on the key repeat while it is held - and hands each one over as it fires. Every option row in the game is one: the connect screens' mode, the Game Rules page's ghost piece and room mode, every row of the settings, Display, Palette and DMG screens, the enable row of the carousels and the new-modes screen, the statistics pages' picker rows, the Profile screen's page word, the edit profile menu's Hide My 1P Stats, the `level` item under every held preview, and the rotation editor's entered number. A row whose label has a line of its own carries its arrows on the option's line, and the screen answers a click on the label's line as a cycle. A row with nothing to read is a selector with an empty option: a settings row that opens a screen is one at the first of two places, so it carries a right arrow alone. The settings family lays its selectors on the cell grid through `optionRowLayout(line)` and `wideOptionRowLayout(line)` (`src/render/components/cell_grid.h`):

```cpp
int index = ui.rules.ghost ? 1 : 0;
if (changeSelector(game, index, 2, selectorPress(+1))) ui.rules.ghost = index == 1;                        // Right
if (changeSelector(game, index, 2, selectorClick(selectorAt(y), mouse.cursor.x))) ui.rules.ghost = index == 1;  // a click

Selector(selectorAt(y), "ghost", ui.rules.ghost ? "on" : "off", ui.rules.ghost ? 1 : 0, 2, {}, atlas, ramp)
```

`wrapText` breaks a passage into lines of at most `width` characters on word boundaries, for a caller that then draws each line with `Glyphs`. A word longer than the width is cut into pieces of it. The lines point into the text it was given, so that text has to outlive them.

`NoticeLines` is a notice's words: each passage starts a line of its own, wraps to at most `width` characters and is centered across the screen a line at a time, the first line at `y` and each `step` below the last. `dots` periods follow the last line, which is centered without them, so the words stay put while a wait's dots grow; 0 draws none. `noticeLineCount` is how many lines the passages take, for a layout to check. The host's approval screen, the joiner's waiting and confirm screens ([two-player.md](two-player.md#the-pictures)) and the notice that a username is required ([player-profile.md](player-profile.md#a-username-is-required)) draw through it.

`WarningNotice` is a notice with the warning icon: `WarningIcon` at (16, 56) - four sprites keyed `link-warn-tl`, `-tr`, `-bl` and `-br`, a 16 × 16 picture in the extras sheet (`kWarningIconArt`) inked through the font's object palette, at sprite depth `kWarningIconSpriteZ` (10) - and each of `lines` a `Glyphs` run from `kWarningNoticeTextX` (40), `kWarningNoticeLineStep` (12) apart. The block of lines is centered on the icon's middle (`warningNoticeFirstY`): two lines start at the icon's top, three half a line above it. The dropped-link notice, the notice a removed player sees ([two-player.md](two-player.md#a-dropped-link)) and the icon editor's notice that a file could not be read ([player-profile.md](player-profile.md#import-and-export)) draw through it.

`QuestionMark` is a 16 × 16 question mark, the size of a player's icon, for a player who has set no username ([player-profile.md](player-profile.md#the-pictures)): four sprites, `<keyStem>-tl`, `-tr`, `-bl` and `-br`. `ProfileIcon` is the icon of one who has their own, drawn or taken from the library: one sprite, named `key`, over the icon's own uploaded sheet, and nothing while the sheet holds no upload. `RoleFace` stands for one who has a username and no icon of their own: Mario's face for the master, Luigi's for the slave, as four sprites named as the question mark's are. `PlayerCard` puts whichever of the three applies beside the player's name, all-time score and won-lost record, where its `PlayerCardLayout` says ([player-profile.md](player-profile.md#the-player-card)).

`Backdrop` is the plain field of cells behind everything else — the one part of such a screen that is tiles rather than sprites.

`BoxBorder` is a rectangle's outline: four filled bars `thickness` pixels wide inside the box, named `<keyStem>-top`, `-bottom`, `-left` and `-right`. Like `ColorSwatch` and `SelectionCorners` it is regions, so it goes in a layer's `regions` and needs no tile.

`SelectionCorners` is four corner brackets marking out a box: two bars to a corner, eight regions in all, each a rectangle filled through a `ColorFill`. It marks what is selected without touching it, so what is inside the box keeps its own colors. `kSelectorThickness` and `kSelectorArm` set how heavy the brackets are and how far they run from each corner.

## Declaring a screen

A screen returns its layers as a list, and a gate is a ternary inside the declaration (`src/render/screens/achievements/screen.cpp`):

```cpp
Layers AchievementsScreen(const AchievementScreenState& ui, const AchievementState& earned,
                          bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    // ...
    return {
        BackgroundLayer("ach-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("ach-content", kAchBadgeZ,
                    {
                        Glyphs(achievementSectionTitle(section), kAchHeadingX, kAchHeadingY,
                               kAchGlyphPitch, atlas, ramp),
                        ui.open ? BadgePanel(ui.openId, earned, atlas, ramp)
                                : BadgeGrid(section, earned, atlas, ramp),
                    },
                    LayerOptions{.regions = std::move(cursor)}),
    };
}
```

Nothing is added by one path and cleared by another. A gate going false stops the component being asked for, and the engine's reconciliation takes what it drew off the screen. There is no hide call, and no cleanup.

## Logic is a separate module

The picture is a pure function of state, so the state and the law that moves it live apart from anything that draws, in a module with no drawing type in it (`src/systems/achievements_screen.h`). Input is a dispatch table — one table per mode, mapping an action to what it does — rather than a chain of tests:

```cpp
using Effect = void (*)(GameContext&);
struct Bind { Action action; Effect effect; };

constexpr std::array kGridBinds{
    Bind{Action::MenuLeft,  [](GameContext& g) { moveCursor(g, -1, 0); }},
    // ...
    Bind{Action::Confirm,   [](GameContext& g) { openBadge(g); }},
};
```

The frame handler blinks the cursor and runs whichever table the current mode selects. It mutates state and nothing else.

A screen's own state — which page, where the cursor is, what is open — is a `GameContext` member of its own, separate from what the game *is*. It does not persist: a cold boot and the reset chord both return it to its defaults.

A screen that reaches something outside the game — the settings on disk, the network — reaches it through a wiring of seams the host fills: the logic calls a seam, and what the seam does is the host's. The connect screens are the example: they listen, dial, announce and hear only through `ConnectWiring` (`src/render/screens/connect/connect.h`), where an unset seam reads as nothing having happened.

### A question

An action that cannot be taken back asks first, and every screen asks the same way: the picture is `YesNoQuestion`, and the input is three calls beside it (`src/systems/yes_no_question.h`). Every two-answer dialog in the game goes through here, so one change to its presses or its mouse is a change to all of them.

```cpp
enum class QuestionResult : std::uint8_t { ASKING, YES, NO };
void           openYesNoQuestion(GameContext&, bool& yes);     // on "no", the cursor shown, the screen-change cue
QuestionResult yesNoQuestionFrame(GameContext&, bool& yes);    // one frame while it is up
void           closeYesNoQuestion(GameContext&, bool& yes);    // back on "no", the cursor shown, the same cue
```

The screen keeps which question is up and the answer its cursor is on as fields of its own state. While one is up it gives the question the frame, does what the answer calls for, and closes it:

```cpp
const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
if (result == QuestionResult::ASKING) return;
if (result == QuestionResult::YES) { /* the action it guards */ }
ui.question = Question::NONE;
closeYesNoQuestion(game, ui.answerYes);
```

Left is `no` and Right is `yes`, with TINK when the cursor moves; A and Start answer with where it is; B is `no`. The mouse answers too: moving it onto an answer puts the cursor there, the left button gives it, and the right button is `no`. `questionAnswerAt` says which answer is under a pixel: the two halve the screen's width on their line. Act before closing, so the closing cue is the one heard. The palette editor, the rotation editor, the edit profile menu, the icon editor, the icon library and the Controls screen ask through it. 

A dialog whose answers are both actions asks `twoChoiceFrame` instead, and draws `TwoChoiceQuestion`. Going back is then neither answer:

```cpp
enum class TwoChoiceResult : std::uint8_t { ASKING, LEFT, RIGHT, BACK };
TwoChoiceResult twoChoiceFrame(GameContext&, bool& right);     // yesNoQuestionFrame is this, with LEFT and BACK both a no
```

The settings screen's confirm is the one that does: from a paused round its answers are `title` and `desktop`, and B returns to the settings screen ([settings.md](settings.md)).

Answers too long to stand side by side stand one above the other: the input is `stackedChoiceFrame` and the picture `StackedChoiceQuestion`. Up and Down move the cursor in place of Left and Right; the rest is `twoChoiceFrame`'s.

```cpp
enum class StackedChoiceResult : std::uint8_t { ASKING, UPPER, LOWER, BACK };
StackedChoiceResult stackedChoiceFrame(GameContext&, bool& lower);
constexpr std::optional<bool> stackedAnswerAt(int x, int y) noexcept;   // true for the lower answer
DrawLayer StackedChoiceQuestion(std::string_view key, std::string_view title, std::string_view firstLine,
                                std::string_view secondLine, std::string_view upper, std::string_view lower,
                                bool onLower, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);
```

The upper answer stands on the answers' row (`kConfirmChoiceRow`, y 88) and the lower two rows under it (`kStackedLowerChoiceRow`, y 104), both from one column, with the cursor two cells before the one it is on; the block of cursor and longer answer is centered. To the mouse each answer is the screen's whole width, the upper from a cell over its line to the middle of the row between the two, the lower from there to a cell under its line. The icon editor's `import where?` asks it ([player-profile.md](player-profile.md#import-and-export)).

### A back arrow

A screen that takes the mouse can give it what B does: an arrow at the top left, drawn while the mouse is over the picture. The picture is `BackButton`, and the input is beside it (`src/systems/back_button.h`).

```cpp
inline constexpr int kBackButtonX = 4, kBackButtonY = 4;                    // the same spot on every screen
constexpr bool backButtonAt(int x, int y) noexcept;                         // the corner it has: 20 x 16 pixels
constexpr bool mouseHereOnOpening(const PointerState&, bool fingerIsThePointer = kFingerIsThePointer) noexcept;         // as a screen opens
constexpr bool mouseHereNow(bool wasHere, const PointerState&, bool fingerIsThePointer = kFingerIsThePointer) noexcept; // every frame after
constexpr bool backButtonClicked(const PointerState&) noexcept;             // the left button, on the arrow
constexpr bool mouseGoesBack(const PointerState&) noexcept;                 // that, or the right button anywhere
```

The screen keeps one field for it, and hands the component that field:

```cpp
ui.mouseHere = mouseHereNow(ui.mouseHere, game.joypad.pointer);
if (mouseGoesBack(game.joypad.pointer)) leave(game);

BackButton(ui.mouseHere, atlas, ramp)                                       // in the screen's sprite layer
```

A mouse that has never moved is reported over the picture at the corner, (0, 0). It does not count as here until it moves, so the arrow does not stand on a screen nobody has brought a mouse to. Where the pointer is a finger (`kFingerIsThePointer`, `src/state/platform.h`, true on Android) both predicates answer true whatever the pointer reports: a touchscreen has no hover, so the arrow is drawn from the frame a screen opens and stays. Every screen's `mouseHere` goes through these two, so the touchscreen's reading reaches all of them from one place. Keep the top left 20 × 16 pixels clear of anything else the mouse can press. The right button is the same as the arrow on every screen that has one. Every port screen outside play that takes the mouse and has a way back draws one, the DMG screen excepted, and so do the cartridge's one-player selection screens, from the game type to the level, height and rise ([menu-screens.md](menu-screens.md#the-mouse)).

### A forward arrow

A screen can give the mouse what Start does: the back arrow's mirror at the bottom right, drawn while the mouse is over the picture and kept in the same `mouseHere` field, and always there to click. It grows and shrinks in place so the player sees it: one swell every `kForwardButtonPulseTicks` (64) ticks, from three quarters of its size to a quarter over, about its middle (`forwardButtonScale`). The period divides a 16-bit tick count's range, so a wrap of the count is no jump; the engine eases the scale between ticks. The picture is `ForwardButton`, and the input is beside it (`src/systems/forward_button.h`).

```cpp
inline constexpr int kForwardButtonX = 148, kForwardButtonY = 132;          // four pixels in from the bottom right
constexpr bool forwardButtonAt(int x, int y) noexcept;                      // the corner it has: 20 x 16 pixels
constexpr bool forwardButtonClicked(const PointerState&) noexcept;          // the left button, on the arrow
float forwardButtonScale(std::uint32_t tick) noexcept;                      // its size at a tick, 0.75 to 1.25

if (forwardButtonClicked(game.joypad.pointer)) {
    start(game);
    return;
}
ForwardButton(ui.mouseHere, tick, atlas, ramp)                              // in the screen's sprite layer
```

Keep the bottom right 20 × 16 pixels clear of anything else the mouse can press. The cartridge's one-player selection screens have one ([menu-screens.md](menu-screens.md#the-mouse)).

### A field among rows

A text field or a number entry that stands among a screen's rows is a row like any other until it is entered, on every screen that has one: the connect screens' address and passwords and the name screen's name are text fields, the host's port and the game's wins number entries. How such a row behaves is `src/systems/field_row.h`; the screen keeps whether its field is entered as a value of its own state and hands it in with the field.

```cpp
void enterFieldRow(GameContext&, bool& entered);                             // A or a click: in, with TINK
void leaveFieldRow(GameContext&, bool& entered, TextField&);                 // out, the cursor kept on the row
bool rightClickLeavesFieldRow(GameContext&, bool& entered, TextField* field); // the right button's step back
void clickFieldRow(GameContext&, bool& entered, TextField&, const render::TextFieldLayout&, bool sameRow);
template <typename Row>
bool pointAtRow(GameContext&, Row& row, std::optional<std::uint8_t>& pointed, std::optional<Row> over,
                bool entered);                                              // the mouse onto a row
template <typename Row>
Row drawnRow(Row row, std::optional<std::uint8_t> pointed, bool entered) noexcept;   // where the cursor is drawn
```

The cursor walks past a field's row. A, or a click on the field, enters it, and only then do the pad and the keyboard write in it; the host declares text input only while a field is entered. The field's ways out — Escape, B on the first place, Backspace in an empty field — and a right click leave it with the cursor kept on its row (`leaveFieldRow`, `rightClickLeavesFieldRow`). `pointAtRow` puts the cursor on the row the mouse moves onto. With a field entered, moving never leaves it: `row` stays the entered one, which the keys go on writing in, and `pointed` holds the row under the mouse, where the next click lands, which `drawnRow` draws the cursor on. A click moves `row` whatever is entered, and the screen then leaves what was entered unless the click was on it. A screen whose entered field's arrows reach onto a neighbor's line hands its own row as `over` while the mouse is on them. `clickFieldRow` enters the field and picks the place under the click, or turns the picked place by one of its arrows when the field was already entered and the cursor already on its row.

A number entry's row has calls of its own beside them:

```cpp
void enterEntryRow(GameContext&, bool& entered, NumberEntry&);    // A: in on its first digit, the value B puts back recorded
void leaveEntryRow(GameContext&, bool& entered);                  // out, the value standing, the cursor kept on the row
bool rightClickLeavesEntryRow(GameContext&, bool& entered, NumberEntry* entry);  // the value put back, and out
bool clickEnteredEntry(GameContext&, NumberEntry* entry, const render::NumberEntryLayout&);  // its arrows and digits
void clickEntryRow(GameContext&, bool& entered, NumberEntry&, const render::NumberEntryLayout&);  // in, on the clicked digit
```

An entered number stays entered as the mouse moves, as a field does. A screen asks `clickEnteredEntry` before it moves the cursor, because an arrow can stand on the line of the row beside it. The right button's step back out of an entered number puts its value back, as B does.

Every one of these that moves the cursor shows it at once, through `showRowCursor`, so it never lands mid-blink and unseen:

```cpp
void showRowCursor(GameContext&);   // cursorVisible on, the blink timer re-armed (kScreenBlinkFrames)
```

A screen that moves its cursor by a means of its own — the name screen stepping between its rows, the palette editor pointing at a row while a channel is entered — calls it too.

### A name screen

A screen that asks for a name is one text field with `confirm` and `cancel` under it. The picture is `NameEntryLayer` (`src/render/components/name_entry.h`), and the input is beside it (`src/systems/name_entry.h`). The profile's username and the rotation editor's save are this screen, each with its own title and field length.

```cpp
enum class NameEntryRow : std::uint8_t { FIELD, CONFIRM, CANCEL };
struct NameEntry {
    TextField    field;
    NameEntryRow row       = NameEntryRow::FIELD;
    bool         entered   = false;   // the cursor is in the field, not on its row
    bool         mouseHere = false;   // the back arrow's
};
enum class NameEntryResult : std::uint8_t { EDITING, CONFIRMED, CANCELLED };

void            openNameEntry(GameContext&, NameEntry&, std::uint8_t limit, std::string_view text);
NameEntryResult nameEntryFrame(GameContext&, NameEntry&);
constexpr bool  nameEntryTyping(const NameEntry&) noexcept;              // the field is entered

retropp::DrawLayer NameEntryLayer(std::string_view key, std::string_view title, const NameEntry&, bool blinkOn,
                                  const TileAtlas&, std::uint8_t ramp);
constexpr TextFieldLayout nameEntryFieldLayout(int limit) noexcept;     // centered on the field's line, underscores
constexpr std::optional<NameEntryRow> nameEntryRowAt(int x, int y) noexcept;
```

`openNameEntry` opens the field on `kNameWheel`, walked `IN_ORDER`, holding `text` cut to `limit` places, with the cursor on the field's row and the field not entered, shown and blinking; it cues nothing. The screen keeps the `NameEntry` in its own state, gives it every frame it is up, and acts on the answer:

```cpp
switch (nameEntryFrame(game, ui.name)) {
    case NameEntryResult::CONFIRMED: /* take the name out of ui.name.field */ return;
    case NameEntryResult::CANCELLED: /* leave it as it was */                  return;
    case NameEntryResult::EDITING:                                             return;
}
```

The field is a row among the two choices, as [above](#a-field-among-rows). On a row, Up and Down walk the field, `confirm` and `cancel`, stopping at either end; Tab or Select moves on, from `cancel` round to the field; A on the field enters it and on a choice takes it; Start confirms from any row; B and Escape cancel. In the entered field the field's own frame runs ([input.md](input.md#a-text-field)) — Up and Down turn the place, Left and Right step through the name — and finishing it confirms; its ways out leave it for its row, and Tab or Select leaves it for `confirm`. A move, entering and leaving cue TINK; confirming and cancelling cue nothing, so what follows is the screen's to cue.

The mouse: moving it onto a row puts the cursor there; with the field entered the field stays entered and the cursor is drawn on the row under the mouse, where the next click lands (`NameEntry::pointed`). Its left button on the field enters it and acts there; on a choice it takes it, from the field too. A right click in the entered field leaves it; anywhere else, and the back arrow, it cancels. `nameEntryRowAt` is the hit test: each row the screen's width, the field's from its up arrow's top to its down arrow's bottom. `NameEntry::mouseHere` is the back arrow's, kept current by the frame.

The picture is one sprite layer: the back arrow, the title centered on the headings' line (`kNameEntryTitleY`), the field — where `nameEntryFieldLayout` puts a field of its length, centered on `kNameEntryFieldY` with an underscore in each empty place, `FOCUSED` with its arrows while it is entered and `PLAIN` otherwise, its sprites named `<key>-field…` — and `confirm` and `cancel` left-aligned at `kNameEntryChoiceX`, from `kNameEntryChoiceY` and `kNameEntryChoicePitch` apart. The cursor `-` stands `kNameEntryCursorGap` to the left of the row it is on — the field's first place or a choice — while `blinkOn`, and not while the field is entered, where the field's own pick blinks. Every name screen is laid out the same way; a screen supplies only the title and the field's length.

A screen whose name screen is up declares text input only while `nameEntryTyping` holds, so the keyboard's keys act as buttons on the rows.

## Reaching the frame

A declarative screen is handed the whole frame while it is up (`src/main.cpp`):

```cpp
if (kirpich::render::achievementScreenShown(game.flow.gameState)) {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::AchievementsScreen(/* ... */);
    submit(screen);
    return;
}
```

`submit` is the host's one path to the renderer. It places the screen in the picture that is up and adds the DMG look when it is on, so both reach a declarative screen as they reach every other ([rendering.md](rendering.md#the-host--srcmaincpp), [dmg-mode.md](dmg-mode.md)). The background compose and the sprite compose below it do not run, and the screen writes neither the background map nor the object buffer. Whatever the screen it was opened over left in them is not drawn while it is up, and is still there, untouched, when that screen comes back.

## A screen with one state

A screen needs an init state only when something has to be set up before its first frame and nothing calls a function to do it. Every port screen is opened by a function call (`openSettings`, `openCarouselScreen`, `openListScreen`, `openAchievementsScreen` and the rest) that does that setup in the call — pushing the screen onto the navigation stack where it has one — so each has one state and is drawn from the frame it opens on. So does a screen whose state is already set when it is reached.

The end-of-round notice is the port's example (`src/systems/achievement_notice.h`). It is not opened from a menu: a finished round is routed to it by a seam that has already filled its queue, so an init would be a handler with nothing to do. Its frame is its own layers, so whatever the screen before it left in the object buffer is simply not drawn.

```cpp
GameState achievementNoticeExit(GameContext& game, GameState destination);
```

The pattern is worth naming: **a screen can be entered by returning its state from a seam**, rather than by a handler writing it. The caller passes where it was going, the seam holds that destination and returns the screen's state instead, and the screen writes the held destination back when it is done. Neither of the two handlers that call it knows the screen exists.

The dropped-link notice (`src/systems/link_notice.h`, `src/render/screens/link_notice/`) is the other one-state screen. Nothing in the game's own flow reaches it: the link transport calls `peerLeft` when the other copy leaves a two-player match, and `peerLeft` writes `LINK_DROPPED` itself. Its picture is the shared `WarningNotice` with two lines of text, `LinkNotice(atlas, ramp)` returns its two layers, and Confirm or Start goes to the title screen. Like the achievements notice it empties nothing on the way in.

## Adding a screen

The settings screen keeps its picture in `src/render/screens/settings/` — its layout, with the mouse's hit tests, and its screen function — beside its confirm, while its logic stays in `src/systems/settings_screen.{h,cpp}` with the cell grid the screens it opens share ([settings.md](settings.md#the-drawn-parts)). The four machines the settings and statistics screens are built on do the same: the carousel's and the mode screen's pictures are `src/render/screens/carousel/` and `src/render/screens/mode_screen/`, the list's `src/render/screens/list/`, and the paged readout's frame `src/render/screens/page/`, each with its logic in `src/systems/` ([settings.md](settings.md#the-screens-the-opener-rows-lead-to), [statistics.md](statistics.md#the-screens)). The statistics pages keep their content, its law and its components together in `src/render/screens/stats_pages/`, as the rotation editor keeps its logic beside its picture. The palette editor keeps every file it has in its own folder, `src/render/screens/palette_editor/`: its state (`palette_editor_state.h`), its logic (`palette_editor.{h,cpp}`), its layout and its screen function. The rotation screen does the same in `src/render/screens/palette_rotation/`, with its two grid components beside them, and the rotation editor in `src/render/screens/rotation_editor/`, with its two grid components; the DMG screen does the same in `src/render/screens/dmg_screen/`, with its row component. The About page has `src/render/screens/about/`: its logic and its screen function ([settings.md](settings.md#the-about-page)). The ten connect screens share one folder, `src/render/screens/connect/`: one state struct (`connect_state.h`), one logic module with a handler per state (`connect.{h,cpp}`), one layout, one screen function that picks the picture by state, and their menu and status-line components. The profile screens do the same in `src/render/screens/profile/`: three states, one state struct, one logic module, one layout and one screen function. The icon editor they open has `src/render/screens/icon_editor/`, with its canvas, its sidebar, the sidebar's icons and its controls page as components beside its state, logic, layout and screen function, and the icon library has `src/render/screens/icon_library/`, whose grid is its screen function's own. The first-launch question has `src/render/screens/first_launch/`: its state, its logic, its layout and its screen function ([settings.md](settings.md#the-first-launch-preset)). A room's seven screens share `src/render/screens/room/`: one state struct (`room_screen_state.h`), one logic module with a handler per state (`room_screens.{h,cpp}`), one layout, one screen function for all but the watched match and one for it (`spectate_screen.{h,cpp}`), and the roster, the tied players' rows and the Room menu's cards (`card_list.{h,cpp}`) as components beside them ([rooms.md](rooms.md#the-screens)); the watched match draws the master's relayed screen through `src/render/watched.{h,cpp}`. The countdown before a two-player round has `src/render/screens/get_ready/`: its state, its logic, its layout and its screen function ([two-player.md](two-player.md#the-countdown)). The held preview all three palette screens draw, the text field the connect screens, the rotation editor and the profile screens share, the lines the connect screens' notices and the profile screens' are written in, the warning notice the link's notices and the icon editor's import notice share, the player card on the connect screens' notices and a room's end-of-match screen, and the picture a player stands for themselves by (`PlayerPicture`), which the card and a room's roster draw, the piece the DMG screen slides and the notes the DMG look places on the settings screen are in `src/render/components/`.

1. Mint the game state — and an init state only if nothing calls a function to open the screen (see above) — and raise `kGameStateCount`.
2. Add the screen's state as a `GameContext` member, with `reset()` and a defaulted `operator==`.
3. Write the logic module: the opening, the cursor law, the input tables, the handler, the installer. No drawing type appears in it.
4. Write `layout.h` — every position the screen uses, in pixels of the Game Boy's 160 × 144 screen, shared by the components that draw them and the tests that read them back. Nothing a new screen draws is placed on the background's cell grid.
5. Write the components, one to a file. Anything a second screen could use goes in `src/render/components/` instead of under this screen's folder.
6. Write the screen function returning its layers, and a predicate naming the state it is shown in.
7. Give `main.cpp` the branch that hands it the frame.
8. Test against what the components return — call one with known parameters and read back its sprites or cells. Nothing reads a shared buffer, because there is not one.
