# Settings

The player's display choices, the screens that edit them, and the color ramps the game is drawn in.

| Piece | Where |
|---|---|
| The values and their save document | `src/state/settings.h` / `.cpp` |
| The three presets a first launch offers | `src/state/settings_preset.h` / `.cpp` |
| The first-launch question | `src/render/screens/first_launch/` — its state, its logic, its layout and its screen function |
| How the picture fills the screen, from the settings and the picture that is up | `src/render/display_fill.h` |
| The DMG look, and the evaluation grid it needs, from the settings | `src/render/dmg_mode.h` — see [dmg-mode.md](dmg-mode.md) |
| The player's custom palettes and their document | `src/state/custom_palettes.h` / `.cpp` |
| The player's custom rotations and their document | `src/state/custom_rotations.h` / `.cpp` |
| The shipped rotation presets | `src/render/rotation_presets.h` |
| The palette a frame draws through, and the rotation set's reconcile | `src/systems/frame_palette.h` / `.cpp` |
| The palette walk the Palette screen steps | `src/systems/palette_walk.h` / `.cpp` |
| The rotation walk the rotation screen steps | `src/systems/rotation_walk.h` / `.cpp` |
| The settings screen and its confirm | `src/systems/settings_screen.h` / `.cpp`; the confirm's picture, `src/render/screens/settings/reset_confirm.h` / `.cpp` |
| The Display and Palette screens' logic | `src/systems/display_settings_screen.h`, `src/systems/palette_settings_screen.h` (and `.cpp`) |
| The Display and Palette screens' components | `src/render/screens/display_settings/`, `src/render/screens/palette_settings/`, and the shared `src/render/components/selector.h`, `cell_grid.h`, `piece_shape.h` |
| The Controls screen | `src/systems/controls_screen.h` / `.cpp`, `src/state/controls_screen_state.h`, `src/render/screens/controls/` |
| The DMG screen | `src/render/screens/dmg_screen/` — its state, its logic, its layout, its rows' options and its screen function; each row is the shared selector (`src/render/components/selector.h`, `src/systems/selector.h`), and the piece it slides is `src/render/components/sliding_piece.h` |
| The palette editor | `src/render/screens/palette_editor/` — its state, its logic, its layout and its screen function |
| The rotation screen | `src/render/screens/palette_rotation/` — its state, its logic, its layout, its grid components and its screen function |
| The rotation editor | `src/render/screens/rotation_editor/` — its state, its logic, its layout, its grid components and its screen function |
| The text field a saved rotation is named in | `src/systems/text_field.h`, `src/render/components/text_field.h` (and `.cpp`) — see [input.md](input.md#a-text-field) |
| The held palette preview all three screens draw | `src/render/components/palette_preview.h`, `preview_backdrop.h` (and `.cpp`) |
| The color ramps | `src/render/palettes.h` |
| The carousels and the mode screen the enhancement rows open | `src/systems/carousel_screen.h`, `src/systems/mode_screen.h` (and `.cpp`); their pictures, `src/render/screens/carousel/`, `src/render/screens/mode_screen/`; what they say, `src/systems/enhancement_screens.h` / `.cpp` |
| Where a click finds the page arrows, on every screen that has them | `src/systems/page_arrows.h` |

## The values

```cpp
struct Settings {
    bool         fullscreen  = false;
    std::uint8_t windowScale = kDefaultWindowScale;  // 4
    std::uint8_t shadeRamp   = 0;                    // the grayscale ramp
    bool         ghostPiece  = false;                // the falling piece's landing shadow, in a one-player round
    bool         newModes    = false;                // the game types the cartridge never had
    bool         fixAudio    = false;                // the title music returns after a demo
    bool         showStats   = false;                // the statistics are offered on the title screen
    bool         customPalette = false;              // the player's custom palette is in use
    PaletteRotation paletteRotation = PaletteRotation::OFF;  // a round's palette follows its level
    bool         nameDigits  = false;                // the top-score name wheel carries 0 to 9
    FullscreenScaling scaling = FullscreenScaling::FIT;      // how a fullscreen picture fills the screen
    FullscreenAspect  aspect  = FullscreenAspect::SQUARE;    // a Game Boy pixel's shape
    DmgMode           dmg;                                   // the original handheld's look
    bool         hideSinglePlayerStats = false;              // the one-player figures are kept from other players
};

enum class DmgEnabled : std::uint8_t { OFF = 0, ALL = 1, CUSTOM = 2 };
constexpr DmgEnabled dmgEnabledOf(std::uint8_t byte) noexcept;   // past CUSTOM reads as OFF

struct DmgParts {
    bool tint    = true;    // the handheld's green
    bool ghost   = true;    // the LCD's lag
    bool grid    = true;    // the dot matrix
    bool shadow  = true;    // each pixel's shadow, a pixel down and to the right
    bool texture = true;    // the room's light on the unlit panel, with the backing's grain
};

struct DmgMode {
    DmgEnabled   enabled  = DmgEnabled::OFF;  // which parts are drawn: none, every one, or custom
    DmgParts     custom;                      // the player's own parts, drawn at CUSTOM
    std::uint8_t contrast = 5;                // the wheel, 0-10 (kDmgContrastMin/Max/Neutral)
};

std::uint8_t paletteIndexOf(const Settings&);

enum class PaletteRotation : std::uint8_t { OFF = 0, HOTTER = 1, COLDER = 2, RAINBOW = 3, CUSTOM = 4 };
inline constexpr std::size_t kPaletteRotationCount =
    static_cast<std::size_t>(PaletteRotation::CUSTOM) + 1;   // 5
constexpr PaletteRotation paletteRotationOf(std::uint8_t byte) noexcept;

enum class FullscreenScaling : std::uint8_t { FIT = 0, INTEGER = 1 };
inline constexpr std::size_t kFullscreenScalingCount =
    static_cast<std::size_t>(FullscreenScaling::INTEGER) + 1;   // 2
constexpr FullscreenScaling fullscreenScalingOf(std::uint8_t byte) noexcept;

enum class FullscreenAspect : std::uint8_t { SQUARE = 0, WIDE = 1 };
inline constexpr std::size_t kFullscreenAspectCount =
    static_cast<std::size_t>(FullscreenAspect::WIDE) + 1;       // 2
constexpr FullscreenAspect fullscreenAspectOf(std::uint8_t byte) noexcept;
```

`paletteRotation` says whether a round is drawn through its level's palette and through which ten: one of the shipped presets, or `CUSTOM` for the player's own working rotation ([below](#the-custom-rotations)). It reaches only the round's own states; every menu and port screen keeps drawing through `paletteIndexOf`, and `shadeRamp` and `customPalette` keep their values underneath. `paletteRotationOf` turns a stored byte into a mode: 0 to 4 name the five, and any other value reads as `OFF`, so a file written by a build that offered more presets costs the player that one value.

`nameDigits` puts the digits `0` to `9` on the top-score name entry's letter wheel, after its symbols and ahead of the space ([high-score-state.md](high-score-state.md)). It is off by default, so the wheel is the cartridge's until the player turns it on.

`scaling` says how a fullscreen picture fills the screen: `FIT`, the default, is the largest scale that fits, whole or not; `INTEGER` is the largest whole multiple. `aspect` is the shape of a Game Boy pixel: `SQUARE`, the default, is the handheld's own pixel, and `WIDE` is the 8:5 pixel that makes the 160 × 144 picture 16:9. A window is sized to its picture — 160 × 144 or, wide, 256 × 144, times `windowScale` — so the scaling does not reach it and the aspect does. Two-player play has a picture of its own, 256 × 144 with square pixels, which is 16:9 already, so the aspect does not reach it ([rendering.md](rendering.md#the-picture--srcsystemspictureh-srcrenderpictureh)). `fullscreenScalingOf` and `fullscreenAspectOf` turn a stored byte into a value: 0 and 1 name the two, and any other value reads as the default (`FIT`, `SQUARE`).

`dmg` is the DMG look ([dmg-mode.md](dmg-mode.md)): `enabled` says whether it is drawn and which parts — none at `OFF`, every part at `ALL`, the parts in `custom` at `CUSTOM` — and `contrast` is the handheld's contrast wheel, 0 to 10, clamped on the way in by `clampDmgContrast`. `custom` is kept while the look is `OFF` or `ALL`, and `CUSTOM` is offered only while it differs from every part on (`dmgCustomOffered`). The look is `OFF` by default, with every custom part on and the contrast at 5. `DmgParts` and `DmgMode` have a defaulted `==`.

`hideSinglePlayerStats` keeps the player's one-player figures from other players: while it is set, the profile another copy receives carries them as zeros and says they are hidden ([player-profile.md](player-profile.md#hiding-the-one-player-figures)). It hides nothing on the player's own screens. It is set on the edit profile menu, `hide my 1p stats`, not on the settings screen, and it is off by default.

One law says what fullscreen means, and three settings lock while another makes them meaningless:

```cpp
constexpr bool fullscreenInForce(const Settings&, bool windowIsScreen = kWindowIsTheScreen) noexcept;  // asked for, or the window is the screen
constexpr bool windowScaleLocked(const Settings&, bool windowIsScreen = kWindowIsTheScreen) noexcept;   // fullscreen: there is no window
constexpr bool scalingLocked(const Settings&, bool windowIsScreen = kWindowIsTheScreen) noexcept;       // windowed: the window fits its picture
constexpr bool aspectLocked(const Settings&, bool twoPlayerPicture = false,
                            bool windowIsScreen = kWindowIsTheScreen) noexcept;                         // square pixels either way
```

A locked setting keeps its value, the Display screen draws its row dimmed and takes no change on it, and the picture ignores it. The aspect locks fullscreen at `INTEGER`, and while the two-player picture is up, which the Display screen reaches from a two-player pause. In a window the scaling is locked, so it never locks the aspect: a one-player window can be wide whatever the scaling holds. [How the host applies them](#applying-a-change) is below.

`fullscreenInForce` is what every display law means by fullscreen: the player's `fullscreen` setting, or a window that is the screen — `kWindowIsTheScreen` (`src/state/platform.h`), true on Android and false on the desktop. Where it holds, the picture is fullscreen whatever the stored setting says, the Fullscreen row reads `on` and is locked, the Window Size row is locked, and the Scaling and Aspect rows lock and unlock as they do fullscreen; the setting itself is left as it is. Each law takes the fact as a defaulted last parameter, so a test exercises either answer on any platform.

The DMG look's five parts and its contrast lock the same way while the look is `OFF`, and the palette locks while the look draws its tint:

```cpp
constexpr bool dmgPartsLocked(const Settings&) noexcept;      // dmg.enabled == OFF: nothing to say
constexpr bool paletteLocked(const Settings&) noexcept;       // the tint drawn: the handheld's green
```

A locked DMG setting keeps its value, the DMG screen draws its row dimmed and takes no change on it, and the frame carries no stage. While the palette is locked, `shadeRamp` and `customPalette` keep their values, the settings screen's palette row is dimmed and opens nothing, and the frame draws in the handheld's green ([dmg-mode.md](dmg-mode.md#the-palette-lock)).

`Settings` is not game state and is not on `GameContext`: it outlives a round and a reset, and it is saved to disk. The host owns one and hands the screen a pointer to it.

`paletteIndexOf` is the one derivation of which palette the frame draws through: `render::kDmgGreenRampIndex` while the palette is locked, `render::kCustomRamp` while `customPalette` is set, the clamped `shadeRamp` otherwise. `shadeRamp` keeps its value underneath, so a player stepping back off the custom palette lands on the ramp they left. Every frame read in the host goes through it rather than through `shadeRamp` directly.

```cpp
retropp::SaveStore saves = retropp::SaveStore::atPath(retropp::userDataDir(identity));
kirpich::Settings  settings;
kirpich::loadSettings(saves, settings);   // false when there is nothing saved yet
```

`loadSettings` returns `false` for an absent document (an ordinary first run) and for a damaged one, leaving `settings` at its defaults either way and leaving a damaged file on disk. `saveSettings` returns whatever the atomic write reports.

`clampWindowScale(int)` and `render::clampShadeRamp(int)` bring a value into the range this build offers. Both are applied on the way in from disk, so a stored value can never name nothing.

### The save document

`"settings"`, **version 12**, twenty bytes: the fullscreen flag as 0 or 1, the window scale, the ramp, then the ghost-piece, new-modes, audio-fix, show-stats and custom-palette flags, each as 0 or 1, then the palette-rotation mode as its `PaletteRotation` value, read back through `paletteRotationOf`, then the name-digits flag as 0 or 1, then the fullscreen scaling as its `FullscreenScaling` value and the fullscreen aspect as its `FullscreenAspect` value, read back through `fullscreenScalingOf` and `fullscreenAspectOf`, then the DMG look's `enabled` as its `DmgEnabled` value, read back through `dmgEnabledOf`, its custom `tint`, `ghost` and `grid` flags, each as 0 or 1, its contrast as itself, read back through `clampDmgContrast`, and its custom `shadow` and `texture` flags, each as 0 or 1, then the hide-1P-stats flag as 0 or 1. Every flag reads back as on for any non-zero byte.

Each earlier version is shorter: version 1 stops after the ramp, version 2 adds the ghost-piece flag, version 3 the new-modes flag, version 4 the audio-fix flag, version 5 the show-stats flag, version 6 the custom-palette flag, version 7 the palette-rotation mode, version 8 the name-digits flag, version 9 the scaling and the aspect, version 10 the DMG look's selection, its tint, ghost and grid parts and its contrast, version 11 its shadow and texture parts, and version 12 the hide-1P-stats flag. Each step's migration (`migrateSettingsV1ToV2` / `V2ToV3` / `V3ToV4` / `V4ToV5` / `V5ToV6` / `V6ToV7` / `V7ToV8` / `V8ToV9` / `V9ToV10` / `V10ToV11` / `V11ToV12`) appends what its version adds at its default: one 0 byte up to version 8, which is off for a flag and `OFF` for the mode; two bytes for version 9, `FIT` then `SQUARE` (both 0); five for version 10, `0, 1, 1, 1, 5` — the look `OFF`, its three custom parts on, the contrast at its middle; two for version 11, `1, 1` — the shadow and the texture on; and one 0 byte for version 12, the one-player figures shown. `loadSettings` registers all eleven on the store before reading, so a document written at any earlier version reaches the decoder at version 12's length. Each version's length is named: `kSettingsImageBytesV1` (3) to `kSettingsImageBytesV11` (19), and `kSettingsImageBytes` (20) for the current one.

`decodeSettings` accepts an image **shorter** than twenty bytes and leaves every value the image does not carry at its default, which keeps a truncated file costing one setting rather than all of them. It refuses an empty image and one longer than this build writes.

**To add a setting:**

1. Append a field to `Settings` and its byte to `encodeSettings`.
2. Read it in `decodeSettings` behind an `image.size() > n` guard.
3. Raise `kSettingsImageBytes`.
4. **Raise `kSettingsSchemaVersion` and register a migration** from the previous version that appends the new byte at its default.

Step 4 is not optional, and the short-image path is not a substitute for it. A build that writes a different number of bytes under an unchanged version number leaves two formats answering to one version, which is the situation a schema version exists to prevent; the short-image path is what keeps a *damaged* file cheap, not what carries a format change.

### One version and one migration chain per store, not per document

`SaveStore::setCurrentVersion` and `registerMigration` are properties of the **store**, and this port keeps every document it saves in the same store — the settings, the controls, the custom palettes and rotations, the player profile ([player-profile.md](player-profile.md#the-save-document)) and the icons a player keeps ([player-profile.md](player-profile.md#the-custom-library)), the top scores, the statistics and the achievements. Declaring one version therefore changes the terms every document in that store is read under.

What keeps them apart is that each loader names its own version immediately before its own read — `loadSettings` sets 12 and registers its chain, `loadControls` sets 1, `loadCustomPalettes` sets 1, `loadCustomRotations` sets 1, `loadProfile` sets 2 and registers its own, `loadCustomIcons` sets 2 and registers its own, `loadTopScores` sets 3 and registers its own — so a document is never read under another document's version. Any new document type in this store follows the same rule.

## The custom palettes

The player's own palettes: ninety-nine slots a palette can be saved into, and the **working palette**, the one being edited — which is also the one the game draws through while `Settings::customPalette` is set.

```cpp
inline constexpr std::size_t kCustomPaletteSlotCount = 99;

struct CustomPaletteSlot {
    bool              present = false;                       // something has been saved here
    render::ShadeRamp shades  = render::freshCustomPalette();
};

struct CustomPalettes {
    render::ShadeRamp                                      working = render::freshCustomPalette();
    std::array<CustomPaletteSlot, kCustomPaletteSlotCount> slots{};
};
```

A custom palette is a `render::ShadeRamp` whose `mayBottomOutAtBlack` is always off — that flag is the built-in table's note about how a ramp was authored, so a slot compares equal to the working palette color for color. `render::freshCustomPalette()` is what an empty slot holds and what the working palette starts as: the default grayscale's four colors.

A slot is **empty** until a palette is saved into it, and empty again once cleared. An empty slot is not offered on the Palette screen's selector. Slot numbers are one-based at every surface, as they are on screen: `C01` is `slots[0]`.

Like the settings and the controls, the palettes are the host's, outside `GameContext`, loaded before the window opens and untouched by a reset.

One value of a palette is read and written by its shade and channel:

```cpp
enum class ColorChannel : std::uint8_t { RED, GREEN, BLUE };
inline constexpr std::size_t kShadeCount = 4;

std::uint8_t channelValue(const render::ShadeRamp&, std::size_t shade, ColorChannel) noexcept;
void setChannelValue(render::ShadeRamp&, std::size_t shade, ColorChannel, std::uint8_t value) noexcept;
```

`shade` counts 0-3 from the darkest (`darkest`, `dark`, `light`, `lightest`); a larger value reads and writes the lightest. A value is one 8-bit number; nothing stores its digits.

### Saved is a comparison

```cpp
std::optional<std::uint8_t> savedSlotOf(const CustomPalettes&);
std::optional<std::uint8_t> nextPresentSlot(const CustomPalettes&, std::uint8_t after);
std::optional<std::uint8_t> previousPresentSlot(const CustomPalettes&, std::uint8_t before);
```

Nothing records which slot the working palette "came from". `savedSlotOf` returns the first present slot holding exactly the working palette's colors, or nothing — and nothing is what **unsaved** means. The Palette screen's `C<nn>` / `C` reads it. `hasUnsavedChanges(const CustomPalettes&)` is the narrower question the palette editor asks — saved in no slot **and** not the fresh grayscale — because a palette never edited has nothing to lose: its asterisk and its load question both read it. The two walk helpers give the present slots in order: `nextPresentSlot(p, 0)` is the first of all, `previousPresentSlot(p, kCustomPaletteSlotCount + 1)` the last of all.

### The palettes document

`"palettes"`, **version 1**, 1300 bytes: one hundred records of thirteen — a presence byte, then red, green and blue for the darkest, dark, light and lightest shades. Record 0 is the working palette (its presence byte written as 1 and not read); records 1 to 99 are the slots. Alpha is not stored, and a decoded color's alpha is 255.

```cpp
std::array<std::uint8_t, kCustomPalettesImageBytes> encodeCustomPalettes(const CustomPalettes&);
bool decodeCustomPalettes(std::span<const std::uint8_t> image, CustomPalettes&);
bool saveCustomPalettes(const CustomPalettes&, retropp::SaveStore&);
bool loadCustomPalettes(retropp::SaveStore&, CustomPalettes&);
```

`decodeCustomPalettes` refuses anything but exactly 1300 bytes and leaves the value untouched; any non-zero presence byte means present. `loadCustomPalettes` follows `loadControls`: it sets the store's version to 1 immediately before its read, returns `false` for an absent document (leaving the defaults), a corrupt one (logged, defaults, file left in place) and a wrong length (logged, defaults).

### The wiring

```cpp
struct CustomPaletteWiring {
    CustomPalettes*                               palettes = nullptr;
    std::function<void(const render::ShadeRamp&)> apply;   // the atlas's custom set takes these colors
    std::function<void(const CustomPalettes&)>    save;    // the document is written
};
```

Every seam is inert by default, and with no `palettes` behind it the Palette screen offers no custom slot. `apply` and `save` fire, in that order, whenever the working palette changes; the host's `apply` is `render::updateCustomPalette` (below, under the color ramps).

## The custom rotations

The player's own palette rotations, shaped as the custom palettes are: ninety-nine slots a rotation can be saved into, and the **working rotation**, the one being edited — which is also the one a round is drawn through while `Settings::paletteRotation` is `CUSTOM`. A rotation is ten palettes, one for each level a round can show modulo ten, level 0 first.

```cpp
inline constexpr std::size_t kRotationLevelCount      = 10;
inline constexpr std::size_t kCustomRotationSlotCount = 99;
inline constexpr std::size_t kRotationNameLength      = 7;

constexpr std::array<render::ShadeRamp, kRotationLevelCount> freshRotationLevels() noexcept;

using RotationName = std::array<char, kRotationNameLength>;
constexpr RotationName blankRotationName() noexcept;   // seven spaces
std::string rotationNameText(const RotationName&);     // trailing spaces dropped

struct RotationProgression {
    std::array<render::ShadeRamp, kRotationLevelCount> levels = freshRotationLevels();
};

struct CustomRotationSlot {
    bool                present = false;                     // something has been saved here
    RotationName        name    = blankRotationName();       // what it was saved under
    RotationProgression progression{};
};

struct CustomRotations {
    RotationProgression                                      working{};
    std::array<CustomRotationSlot, kCustomRotationSlotCount> slots{};
};
```

`freshRotationLevels()` is ten `render::freshCustomPalette()`s, so a fresh rotation — what the working rotation starts as and what an empty slot holds — draws exactly as no rotation at all. Every palette of a rotation is a `ShadeRamp` whose `mayBottomOutAtBlack` is off, as a custom palette's is, so a slot compares equal to the working rotation color for color. All three types have a defaulted `==`.

A slot is **empty** until a rotation is saved into it, and empty again once cleared, name and all. A slot's `name` is the one the rotation was saved under: seven characters, each a lowercase letter, a digit, a period, a hyphen or a space, padded on the right with spaces. `rotationNameText` is the name as a screen reads it, its trailing spaces dropped, so a blank name reads as nothing and a slot with no name reads as its number. The working rotation has no name. Slot numbers are one-based at every surface: slot 1 is `slots[0]`. The rotations are the host's, outside `GameContext`, loaded before the window opens and untouched by a reset. The shipped presets are not stored here ([below](#the-presets)).

### Saved is a comparison

```cpp
std::optional<std::uint8_t> savedSlotOf(const CustomRotations&) noexcept;
bool hasUnsavedChanges(const CustomRotations&) noexcept;
std::optional<std::uint8_t> nextPresentSlot(const CustomRotations&, std::uint8_t after) noexcept;
std::optional<std::uint8_t> previousPresentSlot(const CustomRotations&, std::uint8_t before) noexcept;
```

These are the custom palettes' four, over rotations — overloads, told apart by the type. Nothing records which slot the working rotation came from: `savedSlotOf` returns the first present slot holding exactly its colors, level for level, or nothing, which is what **unsaved** means. A slot's name takes no part in the comparison. `hasUnsavedChanges` is saved in no slot **and** not the fresh rotation, because a rotation never edited has nothing to lose. `nextPresentSlot(r, 0)` is the first present slot of all and `previousPresentSlot(r, kCustomRotationSlotCount + 1)` the last.

### The rotations document

`"rotations"`, **version 1**, 12,800 bytes: one hundred records of 128 — a presence byte, the seven bytes of the name, then level 0 to 9, each red, green and blue for the darkest, dark, light and lightest shades, twelve bytes a level (level `j` at offset `8 + 12j` within the record). Record 0 is the working rotation: its presence byte is written as 1 and not read, and its name is written as seven spaces and not read. Records 1 to 99 are the slots. A name byte is its character; on the way in an uppercase letter reads as its lowercase and any other byte outside the name's characters reads as a space. Alpha is not stored, and a decoded color's alpha is 255.

```cpp
std::array<std::uint8_t, kCustomRotationsImageBytes> encodeCustomRotations(const CustomRotations&);
bool decodeCustomRotations(std::span<const std::uint8_t> image, CustomRotations&);
bool saveCustomRotations(const CustomRotations&, retropp::SaveStore&);
bool loadCustomRotations(retropp::SaveStore&, CustomRotations&);
```

`decodeCustomRotations` refuses anything but exactly 12,800 bytes and leaves the value untouched; any non-zero presence byte means present. `loadCustomRotations` sets the store's version to 1 immediately before its read and returns `false` for an absent document (leaving the defaults), a corrupt one (logged, defaults, file left in place) and a wrong length (logged, defaults). The host loads it beside the custom palettes:

```cpp
kirpich::CustomRotations rotations;
kirpich::loadCustomRotations(saves, rotations);
```

## The presets

```cpp
using RotationPalettes = std::array<ShadeRamp, kRotationLevelCount>;
inline constexpr RotationPalettes kHotterRotation{ /* ... */ };
inline constexpr RotationPalettes kColderRotation{ /* ... */ };
inline constexpr RotationPalettes kRainbowRotation{ /* ... */ };

constexpr const RotationPalettes* presetRotation(PaletteRotation mode) noexcept;

inline constexpr int kRotationPresetNameMaxGlyphs = 7;
constexpr std::string_view presetRotationName(PaletteRotation mode) noexcept;
```

`src/render/rotation_presets.h` holds the rotations the game ships, ten palettes each, level 0 first: hotter runs from a warm cream to an intense red, colder from a cool slate to a deep blue, and rainbow steps the hue 36° a level from red. A preset's colors are its own, not picks from the ramp table. `presetRotation` returns the table a mode names, and null for `OFF` and `CUSTOM`. `presetRotationName` is the name a preset reads as on both selectors — `hotter`, `colder`, `rainbow` — and nothing for `OFF` and `CUSTOM`; a `static_assert` holds every name to `kRotationPresetNameMaxGlyphs`, the room a selector leaves for one.

Every entry runs dark to light by Rec.601 luminance, as every ramp does, with its lightest shade at least 100 above its darkest, and no two consecutive entries of a preset are equal. Hotter's darkest red rises and its dark green falls level over level; colder's darkest blue rises and its dark red falls; rainbow's ten dark shades are all different. `tests/test_rotation_presets.cpp` holds every preset to all of that.

**To add a preset:** add its table here, an enumerator to `PaletteRotation` before `CUSTOM`, a line to `presetRotation`, and its name to `presetRotationName`.

## The frame's palette

```cpp
bool roundPaletteShown(GameState state) noexcept;
constexpr std::size_t rotationLevelOf(std::uint8_t level) noexcept;   // level % 10

const render::RotationPalettes* rotationPalettes(const Settings&,
                                                 const RotationProgression&) noexcept;
std::optional<render::ShadeRamp> rotationPaletteFor(const Settings&, const RotationProgression&,
                                                    const GameContext&) noexcept;
std::uint8_t framePaletteIndex(const Settings&, const RotationProgression&,
                               const GameContext&) noexcept;
void reconcileRotationPalette(const Settings&, const RotationProgression&, const GameContext&,
                              const render::ShadeRamp& current,
                              const std::function<void(const render::ShadeRamp&)>& write);
```

`src/systems/frame_palette.h` says which palette a frame is drawn through. `roundPaletteShown` is true for exactly the round's own states, from its init until the game returns to a menu: `INIT_GAME`, `NORMAL_GAMEPLAY` (paused included), the game-over states (`INIT_GAME_OVER`, `GAME_OVER_CURTAIN`, `GAME_OVER_SCREEN`, `STATE_0C_UNKNOWN`), the Type B ending (`TYPE_B_VICTORY_JINGLE`, `INIT_TYPE_B_SCOREBOARD`, `INIT_TYPE_B_BONUS`, `DANCERS`), the Buran scene (`INIT_BURAN`, `PREPARE_BURAN_LAUNCH`, `BURAN_IGNITION`, `BURAN_IGNITION_2`, `BURAN_LIFTOFF`, `BURAN_RISING`, `PRINT_CONGRATULATIONS`, `CONGRATULATIONS`) and the rocket scene (`GAME_OVER_TO_BONUS`, `INIT_ROCKET_LAUNCH`, `ROCKET`, `ROCKET_IGNITION`, `ROCKET_LIFTOFF`, `ROCKET_MAIN_ENGINE_FIRE`, `END_OF_BONUS_SCENE`) — twenty-five states, listed by name in the `.cpp`. Every other state is out, the top-score entry and every port screen among them. The attract demo runs these same states, so it is drawn the same way.

`rotationPalettes` is the mode's ten palettes, level 0 first: the preset's table (`presetRotation`), the `RotationProgression`'s own `levels` for `CUSTOM`, and null for `OFF`. The pointer refers to the preset table or into the progression passed in.

`rotationPaletteFor` first yields, whatever the mode:

- in the rotation editor with its held preview up (`gameState == ROTATION_EDITOR` and `rotationEditor.previewing`), the `RotationProgression`'s palette at `game.rotationEditor.level` — `OFF` and the presets included, since the editor edits the working rotation whichever one is on ([below](#the-rotation-editor)).

Otherwise it yields nothing while the mode is `OFF`, and else one of the mode's ten:

- on the rotation screen with its held preview up (`gameState == PALETTE_ROTATION` and `rotationScreen.previewing`), the palette at `game.rotationScreen.previewLevel` ([below](#the-rotation-screen));
- in a round's state, the palette at `rotationLevelOf(game.flow.level)`. The level the round shows picks: a Type B round wears its starting level's palette all round, and heart mode, which shifts the gravity, does not shift the palette;
- in any other state, nothing.

The two held previews are the only places outside a round the rotation set is written for. It reads `game.flow.gameState`, `game.flow.level`, `game.rotationScreen` and `game.rotationEditor` and nothing else of the context. The host passes the player's working rotation as the `RotationProgression`.

`framePaletteIndex` is `render::kRotationRamp` while `rotationPaletteFor` yields a palette, and `paletteIndexOf(settings)` otherwise. The render callback reads it once per frame:

```cpp
const std::uint8_t paletteIndex =
    kirpich::systems::framePaletteIndex(settings, rotations.working, game);
```

The Display, Palette, palette editor, rotation screen and rotation editor call `paletteIndexOf(settings)` themselves: they are menus and show the player's own palette. The two held previews are the exception: the rotation screen's draws through `kRotationRamp` while a rotation is on, and the rotation editor's always does.

### Keeping the rotation set current

The atlas's rotation set ([below](#the-custom-set)) holds the colors the frame reads at `kRotationRamp`. `reconcileRotationPalette` keeps it equal to the palette a round wants: when `rotationPaletteFor` yields a palette that differs from `current`, `write` is called once with it, and otherwise nothing happens. The set keeps its colors while no palette is wanted, so returning to a round at the same level writes nothing. The host calls it once per simulation tick, after the frame's last beat, so a level-up during the field wipe is drawn on the tick it happens:

```cpp
kirpich::systems::reconcileRotationPalette(
    settings, rotations.working, game, tiles.rotationShades,
    [&renderer, &tiles](const kirpich::render::ShadeRamp& shades) {
        kirpich::render::updateRotationPalette(renderer, tiles, shades);
    });
```

No gameplay handler knows about palettes: the round init and the level-up change the level, and the next reconcile sees it. No screen writes the set either: a step of the rotation screen's preview level changes `previewLevel`, and a step of the rotation editor's changes `rotationEditor.level`; the reconcile on the same tick rewrites the set, so the preview's next frame draws through the new level.

## The screens

The settings screen and its confirm are two game states, `SETTINGS` and `RESET_CONFIRM`, installed together:

```cpp
kirpich::systems::installSettingsHandlers(
    dispatcher, kirpich::systems::SettingsWiring{
                    .settings   = &settings,
                    .apply      = [&](const Settings& s) { /* put s into effect */ },
                    .save       = [&](const Settings& s) { kirpich::saveSettings(s, saves); },
                    .saveScores = [&](const HighScoreState& h) { kirpich::saveTopScores(h, saves); },
                    .saveStats  = [&](const StatsState& s) { kirpich::saveStats(s, saves); },
                    .saveAchievements =
                        [&](const AchievementState& a) { kirpich::saveAchievements(a, saves); },
                    .leaveRound = [&] { /* close out the round being left */ },
                    .exit       = [&] { loop.exitRequest(); },
                    .padConnected = [&] { return !platform.connectedGamepads().empty(); },  // the Controls row, where the window is the screen
                });
```

The two screens the first page opens take the same wiring, one slot each; the Palette screen takes the custom palettes' wiring beside it, because stepping onto a saved slot changes the atlas's custom set and writes the palettes document:

```cpp
kirpich::systems::installDisplaySettingsScreen(dispatcher, settingsWiring);
kirpich::systems::installPaletteSettingsScreen(
    dispatcher, settingsWiring,
    kirpich::systems::CustomPaletteWiring{
        .palettes = &palettes,
        .apply    = [&](const kirpich::render::ShadeRamp& s) {
            kirpich::render::updateCustomPalette(renderer, tiles, s);
        },
        .save     = [&](const kirpich::CustomPalettes& p) { kirpich::saveCustomPalettes(p, saves); },
    });
```

Every seam defaults to inert. `apply` and `save` fire on each change. The three save seams each fire for their own reset row, and for the all-in row they all fire — a record and its documents go together, which is what lets one row clear one kind and leave the others alone.

`leaveRound` and `exit` belong to the `exit game` row, whose question depends on where the settings screen was opened:

| Opened from | Left answer | Right answer |
|---|---|---|
| the title screen | `no`: back to the settings screen | `yes`: calls `exit` |
| a paused round | `title`: calls `leaveRound`, then `softReset`, and goes to `INIT_TITLE_SCREEN` | `desktop`: calls `exit` |

`leaveRound` runs before the reset, while the round's state is still there to read. The host ends the round's recording in it and, in a two-player game, closes the link ([two-player.md](two-player.md#quitting-to-the-title-screen)). The confirm stays on screen after `exit`, until the run ends.

The confirm is the shared two-answer question ([declarative-screens.md](declarative-screens.md#a-question)), so its buttons and its mouse are every other dialog's: `resetConfirmScreen` asks `twoChoiceFrame` and acts on the answer. It writes nothing into the background map. `openResetConfirm(game, action)` opens it on its left answer, with the cursor shown, the blink armed and the screen change cued, and enters `RESET_CONFIRM`. `resetConfirmContent(ui)` is its words, and `ResetConfirm` (`src/render/screens/settings/reset_confirm.h`) its picture, a backdrop and the question, which the host draws while `resetConfirmShown` holds — from the frame it opens on.

`openSettings(GameContext&)` is how the settings screen is entered. It records the current state as the one to return to, sets `ScreenUiState::settingsOpen`, borrows the caller's frame timer and demo gate ([below](#what-the-screen-borrows)), puts the cursor on `DISPLAY`, shown with the blink armed, notes whether the mouse is over the picture, cues the screen change and enters `SETTINGS` — all in the one call, so the screen is drawn from the frame it opens on. The title screen's settings item, A in a paused round and Start while a room's match is watched call it.

`closeSettings(GameContext&)` takes the screen down with no press, whichever screen is up — the settings screen or any it has opened: it gives back the caller's timer and demo gate (`leavePortScreen`), clears `settingsOpen` and returns to the recorded state. B on the settings screen comes through it, a two-player round calls it when the other copy ends the pause, `peerLeft` calls it when the other copy leaves, and a watcher's copy calls it when the host starts a match it plays. Changes already made are kept, because each was written out as it was made. Call it only while `settingsOpen` is set.

### What the screen borrows

```cpp
// src/systems/settings_screen.h
void enterPortScreen(GameContext& game);
void leavePortScreen(GameContext& game);
```

The settings screen and every screen it opens are drawn as layers, and none of them writes the background map, the object buffer or the tile sheet. The caller's picture is under them, untouched, the whole time they are up, so leaving finds it exactly as it was — a paused round comes back with its paused screen, its hidden piece objects and its music as they were, with nothing to rebuild or put back.

What they do borrow is the frame timer and the sound driver's demo gate. `openSettings` calls `enterPortScreen`, which saves the timer and the gate into `ScreenUiState` (`src/state/screen_ui_state.h`) and lifts the gate; `closeSettings` calls `leavePortScreen`, which puts both back. The timer is the one every port screen's cursor blinks on, so it is given back rather than left wherever the blink stopped. The gate is lifted so the screen's cues sound after an attract demo has played: nothing clears it until a round starts, and while it is set the driver blanks every cue. The statistics screen calls the same pair around the statistics tree ([statistics.md](statistics.md#the-screens)). A screen opened from one of these does not call it again — the timer it would save is the screen below's.

**Returning to the title screen lays its objects down again.** The title's bottom row is a function of `Settings::showStats`, and that is one of the things this screen changes — so the objects in the buffer are the row the player arrived with. Leaving calls `refreshTitleScreenObjects` (`src/systems/title_screens.h`) for the settings as they now stand.

Doing that on the way out rather than leaving it to the title screen's own per-frame redraw matters because that redraw does not happen until the title's next tick, and frames are submitted before it. Those frames would carry the old row — and an object the game writes into the buffer itself is named for the entry it sits in (`src/render/sprites.cpp`), so the renderer matches the two rows and glides one word into the other's place.

### Rows and pages

`SettingsRow` is the walk order, and **the declaration order is the layout**: the rows are drawn in the order they are declared, and a page begins at the row `kSettingsFirstRowOfPage` names for it.

```cpp
enum class SettingsRow : std::uint8_t {
    DISPLAY, PALETTE, CONTROLS, EXIT_GAME,                                // settings 1
    GHOST_PIECE, NEW_MODES, FIXES, STATS,                                 // enhancements 1
    NAME_DIGITS,                                                          // enhancements 2
    RESET_SCORES, RESET_STATS, RESET_ACHIEVEMENTS, RESET_ALL              // enhancements 3
};

inline constexpr std::array kSettingsFirstRowOfPage{SettingsRow::DISPLAY, SettingsRow::GHOST_PIECE,
                                                    SettingsRow::NAME_DIGITS,
                                                    SettingsRow::RESET_SCORES};
inline constexpr std::uint8_t kSettingsPageCount   = kSettingsFirstRowOfPage.size();   // 4
inline constexpr std::uint8_t kSettingsRowsPerPage = 4;

constexpr std::uint8_t settingsPageOf(SettingsRow row) noexcept;
constexpr std::uint8_t settingsRowWithinPage(SettingsRow row) noexcept;
```

A page holds every row from its first row up to the next page's. `settingsPageOf` is the last page whose first row is at or before the row, and `settingsRowWithinPage` the row's place counted from that first row. `kSettingsRowsPerPage` is the most a page holds — every page lays its rows on the same four lines — and a `static_assert` holds the table to it: the pages begin at `DISPLAY`, ascend, and none holds more than four. The header names each page for what it holds: `settings 1` for the screens that hold the window's settings, the palette and the controls, then `enhancements 1`, `enhancements 2` and `enhancements 3` for the screens, switches and resets the cartridge never had, each family counting from one. `enhancements 2` holds the `name digits` row alone.

No row carries a value of its own. The first page's rows are `display`, `palette` and `controls`, which open their screens, and `exit game`, which opens the confirm.

```cpp
// src/systems/settings_screen.h
struct SettingsRowReach { bool left = false; bool right = false; };
SettingsRowReach settingsRowReach(SettingsRow row, const Settings& settings, bool overTwoPlayerRound) noexcept;
std::string_view settingsRowLabel(SettingsRow row);
std::string_view settingsPageTitle(std::uint8_t page);
```

`settingsRowReach` is which arrows a row carries: the right one on a row that opens a screen, unless the row is locked, and never a left one. `settingsRowLabel` is a row's label and `settingsPageTitle` a page's heading. The picture and the tests read all three; the screen holds no copy of them.

**To add a row:** add an enumerator in the position it should be walked and give it a label in `labelFor` in `settings_screen.cpp`, which `settingsRowLabel` reads. If it starts a page, or a page would hold more than four rows, add or move an entry in `kSettingsFirstRowOfPage` and a title in `pageTitle`, which `settingsPageTitle` reads. Then handle it as exactly one kind:

- **A screen opener** — a case in `openRowScreen`, the switch that opens a row's screen, and in `settingsRowReach`'s list of rows with a right arrow. Right, Confirm, Start and a click on the row all open it. A row that can have nothing to act on also gets a case in `settingsRowLocked`, and the dimmed label, the missing arrow and the dead press and click all follow from it. A value the player edits lives on the screen the row opens, the way fullscreen and the window size live on the Display screen.
- **An action** — a row in `confirmFor`, which maps a row to the `ConfirmAction` it raises, and a question for that action in `confirmContentFor`. Nothing else: the confirm itself is the shared question, and the branch that acts on the answer in `resetConfirmScreen` is the only other place an action is named.

The page a row lands on, the arrow that advertises the page beyond it, and the band the mouse finds it in all follow from the enumerator's position and the page table.

A label starts at `kLabelCol` (3). On a row that opens a screen it runs to the right arrow at `kOptionRightArrowCol` (19), so **sixteen cells is the most an opener's label can be**; an action row has no arrow and runs to the screen's edge, seventeen cells. The name-digits row reads `name digits` because `name entry digits` is seventeen, and the achievements reset reads `reset achvmnts` because `reset achievements` is eighteen.

**To change where a row sits**, edit `kSettingsFirstRow` and `kSettingsRowStride` in `src/systems/settings_screen.h`. Every screen in the family reads that geometry, along with `kLabelCol`, `kCursorCol`, `kScreenTitleRow` and the `kOption*` columns, so a row on one of them lines up with a row on any other and with its own arrows.

### Input and the mouse

`settingsScreen` runs once a frame: `blinkScreenCursor`, then the mouse, then a dispatch table of the buttons, the first of them pressed being the frame's.

| Input | Does |
|---|---|
| Up / Down | move the cursor one row, across a page break onto the next page; Up on the first row opens the About page ([below](#the-about-page)); an end stop at the last row moves nothing and cues nothing |
| Right | open the screen of a row that opens one; nothing on an action row |
| A / Start | open a row's screen, or ask an action row's question (`openResetConfirm`) |
| B | leave (`closeSettings`), the screen change cued |
| the mouse moving onto a row | put the cursor there, shown at once with the blink armed |
| a left click on a row | what A does on that row; on a locked row nothing, and no cue |
| a left click on a page arrow | turn to that page, the cursor on its first row, with the menu move; the first page's up arrow opens the About page; a click where no arrow is drawn does nothing |
| the right button, or a click on the back arrow | leave, as B does |

The mouse finds the rows through `src/render/screens/settings/layout.h` and the page arrows through `src/systems/page_arrows.h`, which every screen with page arrows shares:

```cpp
namespace kirpich::render::settings_screen {
constexpr std::optional<SettingsRow> rowAt(std::uint8_t page, int x, int y) noexcept;
}
namespace kirpich::systems {
constexpr bool pageUpArrowAt(int x, int y) noexcept;
constexpr bool pageDownArrowAt(int x, int y) noexcept;
}
```

`rowAt` is the row of `page` under a point. A row holds the screen's whole width and its whole pitch centered on its line — the line above it, its own and the one below — so the rows of a page touch one another and the mouse never falls between two of them; the notes under the display and palette rows fall in those rows. The arrows are their own eight-pixel squares, where `PageArrows` draws them (`kPageArrowX`, `kPageUpArrowY`, `kPageDownArrowY`, `src/render/components/page_arrows.h`). The back arrow is the shared one (`src/systems/back_button.h`), shown while `ScreenUiState::settingsMouseHere` is set: from the frame the mouse first moves over the picture, or from the opening frame when it is there already, until it leaves.

A locked row stays in the walk and under the mouse: the cursor goes onto it, and a press or a click on it opens nothing and cues nothing.

### The About page

Above the first page stands the About page: the heading `about`, and under it, centered one to a row from the line the enhancement screens' switch stands on, `kirpich`, `version` and the build's version, `(c) 2026` over `etroimcasso`, and `licensed under the` over `agpl-3.0`. Every page of the settings screen therefore draws an up arrow, the first page's pointing at it.

```cpp
// src/render/screens/about/about.h, namespace kirpich::systems
void openAboutScreen(GameContext& game);                          // ABOUT_SCREEN, with the screen-change cue
void aboutScreen(GameContext& game, const SettingsWiring& wiring); // one frame
void installAboutScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring);

// src/render/screens/about/screen.h, namespace kirpich::render
std::array<std::string, 9> aboutLines(std::string_view version);
Layers AboutScreen(std::string_view version, const TileAtlas& atlas, std::uint8_t ramp);
```

Down, B, the right button and a click on the down arrow return to the settings screen through `returnToSettings`, the cursor still on `display`; nothing else on the page acts. It has no back arrow: its down arrow is its way back, as the DMG screen's up arrow is its. The version is handed in because it is the build's: the host passes `KIRPICH_VERSION`, which CMake sets on the executable from the project's version.

```cpp
screen.layers = kirpich::render::AboutScreen(KIRPICH_VERSION, tiles, paletteIndex);
```

**To change what it says**, edit `aboutLines` in `src/render/screens/about/screen.cpp`; its lines run from the switch's line to the row above the down arrow, eleven rows, and an empty line is a row left blank.

### Text

The settings screen, its confirm, every screen its rows open and the statistics screens draw their text as sprites through `Glyphs` (`src/render/components/glyphs.h`), which spells letters, digits, a period and a hyphen from the font, an asterisk, a colon, parentheses, an underscore, a vertical bar, a question mark and an exclamation mark from the port's extras sheet, and leaves a cell empty for anything else. The font has one case and **no slash**, which is why a page heading reads `settings 1`. The carousels' and the mode screen's descriptions are written without commas or apostrophes, which neither sheet has.

## The color ramps

```cpp
struct ShadeRamp {
    retropp::Rgba8 darkest{}, dark{}, light{}, lightest{};
    bool mayBottomOutAtBlack = false;
};
inline constexpr std::array<ShadeRamp, 80> kShadeRamps{ /* ... */ };
```

Eighty of them: twenty-four built for this port, the eight color schemes Windows 3.1 shipped in its Control Panel, named as it named them, and three further sets of sixteen that keep a real color in their darkest shade.

`mayBottomOutAtBlack` says whether a ramp is meant to go black at the bottom, and the default is that it is not. The darkest shade is what the playing field's walls, the panel's rules and every locked block are drawn in, so it is most of what a player looks at — and a ramp whose darkest shade is within a rounding error of black looks like every other such ramp whatever its other three shades do. Twenty-nine of these ramps are designed that way deliberately and say so; a ramp that says nothing is held to keeping a color there, measured by both chroma and luminance, since either alone passes for the wrong reason: chroma alone accepts a bright color, luminance alone accepts a dark gray.

Adding a ramp therefore means choosing which kind it is. Say nothing and the check applies.

Darkest first, matching the order the extractor's decode produces. `uploadTileAtlas` builds nine palettes per ramp — the background font and content, the dim font, the two object palettes, the font as an object, the two dim object palettes, and the selected font object palette, inked in the dark shade (`fontSpriteSelected`); `rampPaletteColors(const ShadeRamp&)` is the one builder that arranges them — and uploads them all at startup, so choosing a ramp picks between handles and uploads nothing.

`resolveTile(index, sheet, atlas, ramp)` and `resolveSpriteTile(index, sheet, palette1, atlas, ramp)` take the ramp; `composeBackground` and `composeSprites` pass it through. A ramp decides which colors a sample resolves to and never which art a tile index names.

### The custom set

```cpp
inline constexpr std::uint8_t kCustomRamp         = kShadeRampCount;      // 80
inline constexpr std::uint8_t kRotationRamp       = kShadeRampCount + 1;  // 81
inline constexpr std::size_t  kPaletteChoiceCount = kShadeRampCount + 2;
constexpr ShadeRamp           freshCustomPalette() noexcept;

const RampPalettes&           palettesFor(const TileAtlas&, std::uint8_t index) noexcept;
std::array<retropp::Rgba8, 4> shadesOf(const TileAtlas&, std::uint8_t index) noexcept;
void updateCustomPalette(retropp::Renderer&, TileAtlas&, const ShadeRamp& shades);
void updateRotationPalette(retropp::Renderer&, TileAtlas&, const ShadeRamp& shades);
```

The two palette indices past the table are live sets. `kCustomRamp` is the player's custom palette: `TileAtlas` carries it as one more `RampPalettes`, `custom`, uploaded at startup from `freshCustomPalette()` and arranged exactly as a built-in's is, with `customShades` recording what it currently draws. `kRotationRamp` is the palette a round is drawn through while its palette follows the level: a second set, `rotation`, uploaded the same way, with `rotationShades` beside it, which only the host's reconcile writes ([above](#keeping-the-rotation-set-current)). Every component that takes a `ramp` accepts both; `palettesFor` returns the live set for either and the clamped built-in for any other index, so an index past `kRotationRamp` still clamps to the last ramp.

`updateCustomPalette` gives the set new colors: nine `Renderer::updatePalette` calls under the nine handles, which keep their ids and draw the new colors from the next frame on, then `customShades` updated. One call per change is the whole cost — the colors travel in the next frame's copy pass, and the palette store does not grow. The host calls it once at startup with the working palette and from `CustomPaletteWiring::apply` after that. `updateRotationPalette` is the same writer over the rotation set, so the two sets are always arranged alike; nothing uploads a palette after startup.

`shadesOf` is for anything that **shows** a palette's colors rather than draws through them — the swatch, the ghost piece's fill, the achievements screen's corner selector: a live set's current colors for `kCustomRamp` and `kRotationRamp`, `rampColours(index)` otherwise. `rampColours` itself is the table's, and is what the ramp invariants sweep.

Object palettes take the ramp with its **last** entry replaced by transparency, which is the hardware's rule: an object's lightest color is see-through. A ramp therefore contributes three visible colors to a sprite and four to the background.

**To add a ramp:** append a `ShadeRamp` to `kShadeRamps` and raise the array's size. Everything else follows — the upload, the screen's count, and the clamp. Past ninety-nine ramps the two cells the number is drawn in run out, which a `static_assert` says.

**A ramp must run dark to light** by Rec.601 luminance, strictly increasing across the four shades. The art stores a sample per pixel and the ramp says what that sample is worth, so a ramp out of order draws the game inverted or muddy. `ShadeRamps.EveryRampRunsDarkToLight` sweeps every ramp the build offers, so a new one authored out of order fails there rather than on screen.

## The drawn parts

```cpp
// src/render/screens/settings/screen.h
[[nodiscard]] bool   settingsScreenShown(kirpich::GameState state) noexcept;
[[nodiscard]] Layers SettingsScreen(const kirpich::ScreenUiState& ui, const kirpich::Settings& s,
                                    bool overTwoPlayerRound, bool blinkOn, const TileAtlas& atlas,
                                    std::uint8_t ramp);
```

`SettingsScreen` is the settings screen's picture: the page holding `ui.settingsRow`, read from its parameters each frame. `settingsScreenShown` holds for `SETTINGS`. It returns two layers, a backdrop and the content over it:

```cpp
return {
    BackgroundLayer("settings-backdrop", 0, Backdrop(atlas, ramp)),
    SpriteLayer("settings-content", kContentZ, {
        PageArrows("settings-page", page > 0, page + 1 < kSettingsPageCount, atlas, ramp),
        Glyphs(settingsPageTitle(page), titleX(page), kTitleY, kPitch, atlas, ramp),
        SettingsRows(page, s, overTwoPlayerRound, atlas, ramp),
        displayPage ? DmgNote(s, kDmgNoteX, kDmgNoteY, kPitch, atlas, ramp) : Sprites{},
        !palettePage        ? Sprites{}
        : paletteLocked(s)  ? DmgTintNote(s, kPaletteNoteX, kPaletteNoteY, kPitch, atlas, ramp)
                            : RotationNote(s, kPaletteNoteX, kPaletteNoteY, kPitch, atlas, ramp),
        BackButton(ui.settingsMouseHere, atlas, ramp),
        blinkOn ? Glyphs("-", kCursorX, rowY(ui.settingsRow), kPitch, atlas, ramp) : Sprites{},
    }),
};
```

| Part | Component | Shown | Where |
|---|---|---|---|
| the page arrows, `settings-page-up` and `settings-page-down` | `PageArrows` (`render/components/page_arrows.h`), the game's own selector given a quarter turn | up while a page comes before this one, down while one follows it | above the heading, below the body |
| the heading | `Glyphs` of `settingsPageTitle` | always | centered on the heading row |
| a row | `Selector` (`render/components/selector.h`) with an empty option, laid out by `optionRowLayout`: the label, and the right arrow `<label>-right` while `settingsRowReach` gives it one — the selector at the first of two places — or none on a row that asks a question, a selector of one place | the rows of the page shown | the label from `kLabelCol`, the arrow on `kOptionRightArrowCol` |
| a locked row | the same `Selector` locked: the label dimmed, no arrow | while `settingsRowLocked` | the label's place |
| `(dmg mode)` | `DmgNote` (`render/components/dmg_note.h`) | while the look is not `OFF` | under the display row |
| `(rotating)` | `RotationNote` (`render/components/rotation_note.h`) | while `Settings::paletteRotation` is not `OFF` and the palette is not locked | under the palette row |
| `(dmg tint)` | `DmgTintNote` (`render/components/dmg_tint_note.h`) | while the palette is locked (`paletteLocked`) | under the palette row, in the rotation note's place |
| the back arrow | `BackButton` (`render/components/back_button.h`) | while `settingsMouseHere` | the top left |
| the cursor | `Glyphs("-")` | while the blink is on | on the cursor's row, at `kOptionCursorX` |

The notes stand only while the page shown holds their row. A note takes ten cells, and the palette row's label and its arrow leave nine between them, so each stands on the line under its row rather than beside the label.

```cpp
// src/systems/settings_screen.h
[[nodiscard]] bool settingsRowLocked(SettingsRow row, const Settings& settings, bool overTwoPlayerRound,
                                     bool controlsLocked) noexcept;
[[nodiscard]] bool controlsRowLocked(const SettingsWiring& wiring, bool windowIsScreen = kWindowIsTheScreen);
```

Three rows lock, because what they open cannot act: `PALETTE` while the palette is locked, `GHOST_PIECE` while the screen is over a two-player round (`settingsOverTwoPlayerRound`, `src/systems/picture.h`), where the host's rule decides the shadow ([two-player.md](two-player.md#the-rules)), and `CONTROLS` while `controlsLocked` holds. `controlsRowLocked` answers it: the window is the screen (`kWindowIsTheScreen`, `src/state/platform.h` — Android) and no controller is connected (`SettingsWiring::padConnected`, which the host answers from `platform.connectedGamepads()`; unset, none is). There a player may have no keyboard and no controller, and the Controls screen binds only a key or a controller button, so it would wait for a press that cannot come. On the desktop it never locks. The screen's logic reads it through the wiring, and the host hands it to `SettingsScreen` as `controlsLocked`.

Every place comes from `src/render/screens/settings/layout.h`, which derives it from the cell grid in `src/systems/settings_screen.h` through `optionPixels`; the hit tests above read the same constants. The host draws the screen in its run of declarative screens, ahead of the background map and the object buffer, which it does not draw while the screen is up:

```cpp
if (kirpich::render::settingsScreenShown(game.flow.gameState)) {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::SettingsScreen(
        game.screens, settings, kirpich::systems::settingsOverTwoPlayerRound(game),
        game.screens.cursorVisible, tiles, paletteIndex);
    submit(screen);
    return;
}
```

Over a two-player pause the picture is the wide one, and the screen is centered in it as every 160-wide screen is.

## The Display and Palette screens

The first page's `display` and `palette` rows each open a screen of their own. Both are built from components rather than written into the background map: the screen is a function of the settings and of its own small state, called every frame, and returns its layers.

| Screen | Holds | Logic | Components |
|---|---|---|---|
| Display | fullscreen, the window size, and the fullscreen scaling and aspect; Down from its last row opens the [DMG screen](#the-dmg-screen) below it | `src/systems/display_settings_screen.h` | `src/render/screens/display_settings/` |
| Palette | the palette selector — the eighty ramps, then every saved custom palette — a swatch of the chosen one's four colors, and the seven pieces drawn in it | `src/systems/palette_settings_screen.h` | `src/render/screens/palette_settings/` |

### Opening and leaving

`openDisplaySettings(GameContext&, DisplaySettingsRow row = DisplaySettingsRow::FULLSCREEN)` puts the Display screen's cursor on `row`, shows the cursor, arms the shared blink, records whether the mouse is already over the picture (`mouseHereOnOpening`, `src/systems/back_button.h`) and enters `GameState::DISPLAY_SETTINGS`. `openPaletteSettings` does the same for `GameState::PALETTE_SETTINGS`, which has one row and so no cursor position to reset. The settings screen calls them from its rows, on Right, Confirm or Start, with the screen-change cue, and opens the Display screen on its first row. The DMG screen returns to it on `ASPECT`, the row that opened it.

Neither screen writes the background map or touches the object buffer, and neither borrows anything of its own: the settings screen borrowed the caller's timer and demo gate when it opened. B on either screen calls `returnToSettings`, which returns to the settings screen with its cursor on the row that opened the screen.

There is no initializing state. A screen drawn as layers has nothing to do on the frame it is entered, so opening it is a function call rather than a state of its own.

### Input

Each screen's logic is a dispatch table mapping an action to what it does, run after `blinkScreenCursor`:

| Screen | MenuUp / MenuDown | MenuLeft / MenuRight | Back |
|---|---|---|---|
| Display | move between the four rows, with an end stop at the top; Down on the last row opens the DMG screen with the screen-change cue | a press of the row's selector (`changeSelector`, `src/systems/selector.h`) | return |
| Palette | Up opens the rotation screen and Down the palette editor, each with the screen-change cue | a press of the palette row's selector, stepping the walk: the ramps, then the saved custom slots, repeating while held | return |

Ahead of the table each screen reads the mouse, which does what the pad does from the picture:

| Screen | Moving onto a row | A click on a row | A click on a page arrow | The back arrow, the right button |
|---|---|---|---|---|
| Display | puts the cursor there, shown at once | the row's selector's click: on one of its arrows a step that way, anywhere else on the row its next option, from the last back to the first; nothing on a locked row | the down arrow opens the DMG screen, as Down on the last row does | return |
| Palette | shows the cursor at once | the palette row's selector's click over the walk; the swatch under the row is the row's | the up arrow opens the rotation screen and the down arrow the palette editor | return |

A row's mouse band is the screen's whole width and the row's whole pitch, the line above its own to the line below (`optionRowAt`, `render/components/cell_grid.h`), so the rows touch. Each screen's `layout.h` holds its hit tests (`display_settings::rowAt` and `selectorLayout`, `palette_settings::paletteRowAt` and `kPaletteRowLayout`), and the page arrows are found by `pageUpArrowAt` / `pageDownArrowAt` (`src/systems/page_arrows.h`). A click goes through `changeSelector(game, index, count, selectorClick(layout, x))`, the same law as every option row's ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)). The back arrow is drawn at the top left while the mouse is over the picture, and each screen brings its `mouseHere` up to date every frame (`mouseHereNow`).

The Palette screen reads Left and Right held, after the mouse and ahead of its table, through `keyRepeatFire` on `GameFlowState::keyRepeatTimer` (`src/systems/input.h`): a press steps at once, a hold steps again 23 frames later and every 9 after that, Left read ahead of Right, and a held direction is the whole frame's input. `openPaletteSettings` zeroes the timer, so a direction still held from the screen before waits out the whole repeat rather than stepping at once.

A move cues TINK; an end stop moves nothing and makes no sound. Each row is a selector, and its options and lock come from one place both the picture and the logic read: `displayRowOptions(s, row, twoPlayerPicture, windowIsScreen)` gives the row's index, count and lock — `windowIsScreen` defaults to `kWindowIsTheScreen` —, and `withDisplayRowOption(s, row, index)` the settings reading another option (`src/render/screens/display_settings/row_options.h`). A value change goes through `changeSettings(game, wiring, next)` (`src/systems/settings_screen.h`), which stores the settings, cues TINK and fires `apply` then `save`. A change that lands on the value already held is an end stop: nothing is written, nothing is cued, and neither seam fires. Right turns fullscreen on, steps the size up, sets the scaling to `INTEGER` and sets the aspect to `WIDE`; Left does the opposite. The size runs from `kMinWindowScale` to `kMaxWindowScale`.

Every Display row stays in the walk. A locked row — the size fullscreen, the scaling in a window, the aspect fullscreen at `INTEGER` and over a two-player pause (`windowScaleLocked`, `scalingLocked`, `aspectLocked`), and where the window is the screen the fullscreen row itself, reading `on` — takes no change: Left and Right on it change nothing, cue nothing and fire neither seam. It unlocks the moment the row that locks it changes, at the value it held.

The Display screen's cursor position and whether the mouse is over it are `DisplaySettingsState` (`src/state/display_settings_state.h`), a `GameContext` member of its own: it is the screen's state, not the player's and not the game's. The Palette screen has one row, so its state is whether the mouse is over it alone: `PaletteSettingsState` (`src/render/screens/palette_settings/palette_settings_state.h`), `GameContext::paletteSettings`.

### The Palette screen's walk

The selector is one sequence: the eighty ramps in order, then every **present** slot of the custom palettes in slot order. With slots 1, 4 and 7 saved it runs `… 79, 80, C01, C04, C07`. Every present slot is a stop, two slots holding the same colors included.

- From a ramp, Right steps to the next ramp, and from the last ramp to the first present slot; Left steps to the previous ramp, and from the first it is an end stop.
- **Landing on a slot** copies the slot's palette into the working palette, fires the custom wiring's `apply` then `save`, and sets `customPalette` through `changeSettings` — `shadeRamp` is left as it was. A step from one slot to another changes no setting; the selector's own TINK is its cue.
- From a slot, Right steps to the next present slot, an end stop after the last; Left steps to the previous present slot, and from the first lands on the last ramp with `customPalette` cleared and the working palette left alone — so stepping forward again returns to the same slot.
- A working palette saved in no slot is **off the walk**: the row reads `C`, Left lands on the last ramp, Right on the first present slot.

The row is a selector over the walk's stops: an index, and the number of stops.

```cpp
struct WalkPlace { int index = 0; int count = 1; };          // src/systems/walk_place.h
using PaletteWalkPlace = WalkPlace;                           // src/systems/palette_walk.h
PaletteWalkPlace paletteWalkPlace(const Settings&, const CustomPalettes* palettes,
                                  std::optional<int> kept = std::nullopt) noexcept;
std::optional<PaletteChoice> paletteChoiceAtPlace(const Settings&, const CustomPalettes* palettes, int index) noexcept;
int palettePlaceOf(const PaletteChoice& stop, const CustomPalettes* palettes) noexcept;
```

`paletteWalkPlace` counts the places - each ramp, then each present slot in slot order, and colors on no stop, the `C` alone, a place of their own between the last ramp and the first slot - and gives the index: `kept` while it is one of them, and otherwise where the settings stand. The screen keeps the index (`PaletteSettingsState::place`): empty when the screen opens, so the first index is read from the settings, and after every step the place of the stop it landed on (`palettePlaceOf`), a slot by its number. So two slots holding the same colors are two places, and the selector stands on the one it stepped onto, where the colors alone would name the first. A press steps the index (`changeSelector`), and `paletteChoiceAtPlace` names the stop at the place it lands on, which the screen applies as described above; it answers nothing for the off-walk place and for a place past the last. The picture draws the row's arrows and its value from the same place, so an arrow stands exactly where a press would move and the value is the stop stood on. With `palettes` null the walk is the ramps alone, which is also what a null `CustomPaletteWiring::palettes` gives the screen.

The rotation walk lays out its places the same way (`rotationWalkPlace`, [below](#the-rotation-walk)). Both are `walkPlace` and `choiceAtPlace` in `src/systems/walk_place.h`, handed the walk's first stop, its step on and which stops are the player's slots: the off-walk position takes the place before the first slot, or after the last built-in stop when there is none.

The walk itself lives in `src/systems/palette_walk.h`, so anything else that picks one of the game's palettes steps the same sequence with the same end stops:

```cpp
struct PaletteChoice { bool custom = false; std::uint8_t value = 0; };   // a ramp 0-79, or a slot 1-99

std::optional<PaletteChoice> paletteChoiceOf(const Settings&, const CustomPalettes*) noexcept;
std::optional<PaletteChoice> nextPaletteChoice(std::optional<PaletteChoice> from,
                                               const CustomPalettes*, int delta) noexcept;
std::optional<PaletteChoice> paletteChoiceOfColors(const render::ShadeRamp&,
                                                   const CustomPalettes*) noexcept;
render::ShadeRamp colorsOf(PaletteChoice, const CustomPalettes&) noexcept;
std::string paletteChoiceText(std::optional<PaletteChoice>);
```

`paletteChoiceOf` is where the settings stand: the clamped ramp while the custom palette is not in use, the slot the working palette is saved in while it is, and nothing while it is in use and saved in no slot (the row's `C`) or in use with no palettes behind it. `nextPaletteChoice` is one step of the walk described above from any position, nothing included, and returns nothing at an end stop; the Palette screen steps with `nextPaletteChoice(paletteChoiceOf(s, p), p, delta)`. `paletteChoiceOfColors` names the stop holding exactly four colors — the first equal ramp, else the first equal present slot, else nothing; only the colors are compared, so a ramp's `mayBottomOutAtBlack` does not keep it from matching, and a ramp wins over a slot holding the same colors. `colorsOf` is a stop's four colors with the flag off: a ramp's from the table, clamped as a stored ramp is, and a slot's from the palettes, the fresh custom palette for a slot number outside 1-99. `paletteChoiceText` is how a stop reads on a screen: a ramp as its number counted from one (`1` to `80`), a slot as `C` and two digits (`C01` to `C99`), and nothing as `C` alone. The Palette screen's row reads `paletteChoiceText(paletteChoiceOf(s, &palettes))`, and the rotation editor's cells read it too.

### The components

```cpp
Layers DisplaySettingsScreen(const DisplaySettingsState& ui, const Settings& s, bool twoPlayerPicture,
                             bool blinkOn, const TileAtlas& atlas);
Layers PaletteSettingsScreen(const PaletteSettingsState& ui, const Settings& s, const CustomPalettes& palettes,
                             bool blinkOn, const TileAtlas& atlas);
```

`twoPlayerPicture` is whether the two-player picture is up, which locks the aspect row. Each returns two layers: a backdrop of tiles at depth 0, and a sprite layer of everything else. The Display screen's sprite layer holds the `display` heading, the `fullscreen`, `wndw size`, `scaling` and `aspect` rows on map rows 5, 8, 11 and 14, the cursor, the down page arrow — `PageArrows` named `display`, always shown, saying the DMG screen is below — and the back arrow while the mouse is over the picture (`BackButton`, `render/components/back_button.h`). Each row is the shared `Selector` over its options in the order Left and Right step them: `fullscreen` reads `off` then `on` (`on`, and locked, where the window is the screen), `wndw size` the sizes from `kMinWindowScale` to `kMaxWindowScale`, `scaling` `fit` then `integer`, and `aspect` `square` then `wide`. The first two are laid out by `optionRowLayout`; the scaling and aspect rows by `wideOptionRowLayout`, because `integer` and `square` are longer than the standard value field. A locked row is its selector locked. The Palette screen's holds the `palette` heading, the `palette` row, the cursor, the piece preview, both page arrows — `PageArrows` named `palette`, always shown, the up arrow saying the rotation screen is above and the down arrow that the palette editor is below — and the back arrow while the mouse is over the picture, and carries the swatch as its `regions`.

They are built from shared components, each returning the primitives it is:

| Component | Returns |
|---|---|
| `Selector(layout, label, option, index, count, look, atlas, ramp)` (`render/components/selector.h`) | the label and the option where `layout` puts them, the left arrow `<label>-left` while `index` is past the first of `count` and the right arrow `<label>-right` while it is before the last; with `look.locked`, the label and option through `DimGlyphs` (the ramp's dim object palette) and no arrows, the glyphs named as the bright row's, so a row that locks keeps its identity; with `look.option` set to `SelectorInk::DIM`, the option alone dimmed and the arrows kept ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)) |
| `optionRowLayout(line)`, `wideOptionRowLayout(line)` (`render/components/cell_grid.h`) | a selector's `SelectorLayout` on map row `line`: the label at `kLabelCol`, the option at `kOptionValueCol` and the arrows on `kOptionLeftArrowCol` and `kOptionRightArrowCol`; the wide form puts the option at `kWideOptionValueCol` and the left arrow on `kWideOptionLeftArrowCol`. The arrows stand at depth 0 |
| `PieceShape(kind, x, y, z, keyStem, atlas, ramp)` (`render/components/piece_shape.h`) | one piece at its spawn orientation, its top-left pixel at (x, y), each part named `keyStem` plus `-` and its index |
| `RampSwatch(atlas, ramp)` (`render/screens/palette_settings/ramp_swatch.h`) | `ColorSwatch("palette-swatch", shadesOf(atlas, ramp), …)`: four opaque squares, darkest to lightest, abutting, centered on the line under the palette row, in the colors `shadesOf` gives the index |
| `ColorSwatch(keyStem, colors, x, y, square)` (`render/components/color_swatch.h`) | four opaque `ColorFill` squares of `square` pixels, `colors[0]` leftmost, abutting from (x, y); square `i` is named `<keyStem>-<i>`, and each color is drawn with alpha 255 |
| `PiecePreview(keyStem, atlas, ramp)` (`render/components/piece_preview.h`) | the seven shapes in two rows, L J I O over S Z T, each row centered from the shapes' own widths, at a fixed place (`kPiecePreviewFirstRowY`, `kPiecePreviewSecondRowY`); each part is named `<keyStem>-<kind>-<part>`, and the Palette screen's stem is `palette-piece` |

An arrow is drawn only where the value can still move that way: no left arrow when fullscreen is off, at the smallest size, at `fit`, at `square` or at the first palette, no right arrow when fullscreen is on, at the largest size, at `integer`, at `wide` or at the end of the palette walk, and none on a locked row.

A wide row is the rotation editor's selector shape on the settings grid (`systems/settings_screen.h`):

| Constant | Value | |
|---|---|---|
| `kWideOptionLeftArrowCol` | 10 | the left arrow |
| `kWideOptionValueCol` | 11 | the value's first cell |
| `kWideOptionValueWidth` | 8 | the most cells a value takes, up to the right arrow's column; the statistics pages' `2p ghost` fills it, and the longest value here is `integer`, seven |
| `kWideOptionLabelWidth` | 7 | `kWideOptionLeftArrowCol - kLabelCol`: the longest label, `scaling` |

The right arrow stays on `kOptionRightArrowCol` (19), so it lines up with every other row's. The Display screen's `layout.h` names each wide row's words (`kScalingLabel`, `kFitValue`, `kIntegerValue`, `kAspectLabel`, `kSquareValue`, `kWideValue`) and checks each against these widths with a `static_assert`, so a word that does not fit fails the build. The palette number is counted from one and starts on the value column, one or two digits; a saved custom palette reads `C` and its slot as two digits (`C01`, `C47`), and a custom palette saved in no slot reads `C` — three cells at most, which is the value field's width. Every part of the Palette screen draws through `paletteIndexOf(s)`, the custom set included. While the DMG look holds the palette (`paletteLocked`) the row reads `dmg` (`kLockedValue`), its selector locked, and Left and Right change nothing and cue nothing; the settings screen's palette row does not open the screen then, so this is the screen's own guard rather than a state a player reaches.

`cell_grid.h` converts the shared cell grid to pixels — `optionPixels`, `optionHeadingX`, `kOptionHeadingY`, `kOptionCursorX`, the two selector layouts and a row's mouse band, `optionRowAt` — and each screen's `layout.h` names its own positions from those, so both screens sit on exactly the cells the settings screen writes into. `PieceShape` is what the statistics pages draw their shapes with too.

The swatch is a set of regions rather than cells or sprites because the art has no solid-color tile, and because a region is placed per pixel, which lets the four squares abut and read as one band.

### How the host draws them

The render callback picks the screen from the game state in one place, ahead of the screens drawn into the map, and renders the layers it returns:

```cpp
switch (game.flow.gameState) {
    case kirpich::GameState::DISPLAY_SETTINGS: {
        retropp::FrameDrawState screen;
        screen.layers = kirpich::render::DisplaySettingsScreen(
            game.displaySettings, settings,
            kirpich::systems::pictureFor(game) == kirpich::systems::Picture::TWO_PLAYER,
            game.screens.cursorVisible, tiles);
        submit(screen);
        return;
    }
    case kirpich::GameState::PALETTE_SETTINGS: {
        // PaletteSettingsScreen(game.paletteSettings, settings, palettes, game.screens.cursorVisible, tiles),
        // the same way
    }
    default:
        break;
}
```

`submit` places the frame in the picture that is up, adds the DMG look while it is not `OFF`, and renders it ([rendering.md](rendering.md#the-host--srcmaincpp)).

The palette each screen draws through is `paletteIndexOf(settings)`, read once per frame, so the whole Palette screen recolors the frame the palette steps — onto a saved custom palette as much as onto a ramp.

**To add a screen like these:** mint its game state, write its logic as an `openX` function, a frame handler with a mouse step ahead of a dispatch table, and an installer; write its screen function from the shared components with a `layout.h` derived from the shared grid; and add a case to the render callback's switch.

## The DMG screen

Down from the Display screen's last row opens the screen that sets the DMG look ([dmg-mode.md](dmg-mode.md)): its selection, its five parts and its contrast, over a preview of the pieces, with the look drawn over the whole screen. Everything it has lives in `src/render/screens/dmg_screen/`:

| File | Holds |
|---|---|
| `dmg_screen_state.h` | `DmgScreenState` — the row the cursor is on, and where the preview's sliding piece is on its track and which way it is going — with `DmgScreenRow`, `kDmgScreenRowCount` and `kDmgSlideSpan` |
| `dmg_screen.h` / `.cpp` | the logic: opening, the frame handler, the mouse and the input table, the installer |
| `row_options.h` | each row as a selector: `dmgRowOptions(settings, row)`, the option it reads, how many it has and whether it is locked; `withDmgRowOption(settings, row, index)`, the settings with the row reading another |
| `layout.h` | every position, in viewport pixels, where the mouse finds each row (`rowAt`), and the checks that keep the parts clear of the walls and of each other; the up arrow is found where every screen's is (`pageUpArrowAt`, `src/systems/page_arrows.h`) |
| `screen.h` / `.cpp` | `DmgScreen`, the layers |

Each row is the shared selector ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), and the piece the preview slides is the shared `SlidingPiece` (`src/render/components/sliding_piece.h`).

### The rows

Each row is a selector, with the options `dmgRowOptions` gives it: Left and Right step through them with an end stop at each end, a click on one of its arrows steps that way, and a click on its words cycles to the next, from the last back to the first (`changeSelector`, `src/systems/selector.h`).

| Row | Options, in order |
|---|---|
| `enabled` | `DmgMode::enabled`: `off`, `all`, `custom` — `custom` only while it is offered (`dmgCustomOffered`) |
| `tint` | the handheld's green: off, on |
| `ghost` | the trail: off, on |
| `grid` | the dot grid: off, on |
| `shadow` | each pixel's shadow: off, on |
| `texture` | the room's light and the backing's grain: off, on |
| `contrast` | the wheel: 0 to 10 |

A part row reads `on` or `off`: every part on at `all`, the custom parts otherwise (`dmgPartsSelected`). Turning a part off or on copies what the five part rows read into `DmgMode::custom` with that one changed, and selects `custom` — or `all`, when that leaves every part on, which also takes `custom` off the walk. The contrast never changes the selection. While the look is `off` the part rows and the contrast row are locked (`dmgPartsLocked`): each keeps its value, is drawn dimmed, and takes no change. `enabled` never locks.

### Opening and leaving

`openDmgScreen(GameContext&)` resets `DmgScreenState` — the cursor on `enabled`, the sliding piece at the start of its track going right — shows the cursor, arms the shared blink and enters `GameState::DMG_SCREEN`. The Display screen calls it on Down from its last row, with the screen-change cue. There is no initializing state.

Up on `enabled`, B, a click on the up arrow and the right button all leave: the screen-change cue, then `openDisplaySettings(game, DisplaySettingsRow::ASPECT)`, so the Display screen comes back with its cursor on the row that opened this one.

### Input

`dmgScreen(game, wiring)` runs once a frame: `blinkScreenCursor`, then one pixel of the sliding piece, then the mouse, then - when the mouse took nothing - the table.

| Action | Does |
|---|---|
| MenuUp / MenuDown | move between the seven rows with TINK; Up on `enabled` leaves; Down on `contrast` is an end stop |
| MenuLeft / MenuRight | a press of the row's selector (`changeSelector` with `selectorPress`), written through `changeSettings` |
| Back | leave |

| Mouse | Does |
|---|---|
| moving onto a row | the cursor there (`pointAtRow`), and nothing changes |
| left button on a row | the cursor there, and the row's selector's click (`selectorClick` at the row's `selectorLayout`): on an arrow a step that way, on its words the next option; written through `changeSettings` |
| left button on the up arrow, or the right button anywhere | leave |

The screen has no back arrow: the right button and the up arrow are the mouse's ways back.

A step past either end is an end stop: nothing is written, nothing is cued, and neither seam fires. A locked row takes no step and no click: it changes nothing and cues nothing. A change reaches the wiring's `apply` and `save`, exactly as one made on any other settings screen, so the look on every other screen follows it.

The sliding piece moves one pixel every frame the screen is up, pressed or not, across `kDmgSlideSpan` (128) pixels, and turns at either end: at the end the direction flips, and the next frame moves back. It advances in the handler, never in the render callback.

`installDmgScreen(dispatcher, settingsWiring)` installs the handler into the `DMG_SCREEN` slot.

### The picture

```cpp
Layers DmgScreen(const DmgScreenState& ui, const Settings& s, bool blinkOn, const TileAtlas& atlas);
```

Two layers: `dmg-backdrop`, `PreviewBackdrop` — the backdrop with a brick wall down each edge — and `dmg-content` at z 10:

| Part | Where |
|---|---|
| the up page arrow, `dmg-up` | the shared page-arrow place, above the heading |
| the heading `dmg mode` | x 48, y 16 |
| the rows, each a `Selector` | y 24, 32, 40, 48, 56, 64, 72, directly under the heading; the label at x 24, the option at x 96, the left arrow at x 88 and the right arrow at x 144, each while there is an option that way; dimmed and arrowless while locked |
| the cursor, a hyphen | x 8, on the row it is on, while the blink is on |
| the seven pieces, `PiecePreview("dmg-preview", …)` | the place every screen draws them |
| the sliding piece, `SlidingPiece("dmg-sliding-piece", PieceKind::O, …)` | a track from x 8 at y 120, `slideOffset` along it |

Neither layer carries a region or an effect. The frame carries the DMG look over the whole screen while it is up, as it does on every other screen, so the rows, the walls, the pieces and the sliding piece all take it. Every part draws through `paletteIndexOf(s)`. The sliding piece is described in [dmg-mode.md](dmg-mode.md#the-screen).

The host hands it the frame from the render callback's switch:

```cpp
case kirpich::GameState::DMG_SCREEN: {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::DmgScreen(
        game.dmgScreen, settings, game.screens.cursorVisible, tiles);
    submit(screen);
    return;
}
```

## The palette editor

Down on the Palette screen opens the editor for the player's working palette and their preset slots. Everything it has lives in `src/render/screens/palette_editor/`:

| File | Holds |
|---|---|
| `palette_editor_state.h` | `PaletteEditorState` — the row, the channel, the preset, the entered value, the question, the held preview's flag and whether the mouse is here — and the enums it is made of |
| `palette_editor.h` / `.cpp` | the logic: opening, the Select level, the walk's table, the entered value's frame, the mouse, the installer, and the answers the picture and the host ask for |
| `layout.h` | every position, in viewport pixels; what the mouse is over (`paletteEditorRowAt`, `channelAt`), the preset selector's layout (`kPresetLayout`) and where an entered value stands (`valueLayout`); and the checks that keep the heading clear of the held preview and the mouse's rows clear of each other |
| `screen.h` / `.cpp` | `PaletteEditorScreen`, the layers |

The held preview is drawn from two shared components the rotation screen and the rotation editor draw too:

| Component | Holds |
|---|---|
| `PreviewBackdrop(atlas, ramp)` (`render/components/preview_backdrop.h`) | the backdrop with the brick walls the preview stands between; the walls' columns and pixel edges (`kPreviewWallLeftColumn`, `kPreviewWallRightColumn`, `kPreviewWallLeftX`, `kPreviewWallRightX`, `kPreviewBrickSide`) |
| `PalettePreview(atlas, ramp, level = std::nullopt)` (`render/components/palette_preview.h`) | the words in their three inks and the seven pieces, and — the preview's one switch — the `level` item when `level` holds one: `Selector(kPalettePreviewLevelLayout, "level", …, {.key = "preview-level"}, …)`, the word `level` and the level's number with a left and a down arrow while it can step back and a right and an up arrow while it can step on, under the pieces. The palette editor passes no level; the rotation screen and the rotation editor pass the level shown, so every preview that shows a level shows it this one way. Also the words' place (`kPalettePreviewWords`, `kPalettePreviewWordFirstY`, `kPalettePreviewWordPitch`, `palettePreviewWordX`, `palettePreviewWordY`) and `palettePreviewWordsInside(left, right)`, which a screen asserts against its walls |

### The rows

```
custom palette *       the heading, with an asterisk while the working palette has unsaved changes
preset        < 04 >   the slot the three actions name, 1-99
load preset            copy the slot into the working palette
save preset            write the working palette into the slot
clear preset           empty the slot
1  000 000 000  ▮      one row per shade, darkest first: red, green and blue, and the shade's color
2  ...
```

`PaletteEditorRow` walks `PRESET`, `LOAD`, `SAVE`, `CLEAR`, `SHADE_1`-`SHADE_4`; `shadeOf(row)` gives a shade row's shade, 0-3. The channel (`ColorChannel`) is kept while the cursor is on the rows above the shades.

### Opening and leaving

```cpp
void openPaletteEditor(GameContext&, const CustomPalettes* palettes);
void installPaletteEditor(GameStateDispatcher&, SettingsWiring, CustomPaletteWiring);
```

`openPaletteEditor` resets `GameContext::paletteEditor`, puts the preset on `savedSlotOf(*palettes)` or on slot 1 when the working palette is saved in no slot or `palettes` is null, records whether the mouse is here (`mouseHereOnOpening`), shows the cursor, arms the shared blink and enters `GameState::PALETTE_EDITOR`. The Palette screen calls it on Down with the screen-change cue. The editor takes the same `CustomPaletteWiring` the Palette screen takes; the host builds one and hands it to both installers. It also takes the `SettingsWiring`, for the one change it makes to the settings: clearing the slot that holds the palette in use.

Up on the `preset` row, B on any row, a click on the back arrow and the right button while no value is entered return to the Palette screen through `openPaletteSettings`, with the screen-change cue. The settings screen's cursor is untouched, so B from the Palette screen still lands on the Palette row. The editor writes no background map and no object buffer, and saves no caller.

### Input

Each frame runs `blinkScreenCursor`, brings `PaletteEditorState::mouseHere` up to date (`mouseHereNow`, [declarative-screens.md](declarative-screens.md#a-back-arrow)), then reads Select as a level: `PaletteEditorState::previewing` is set to whether Select is held this frame, and while it is set the frame ends there. No table runs, so no press moves, steps, answers or leaves, nothing is cued and the key-repeat timer is untouched; on release the editor is where it was, a question still up and an entered value still entered at its place. A tap shows the preview for one frame. `reset()` and `openPaletteEditor` clear the flag.

Otherwise a question takes the frame while one is up ([declarative-screens.md](declarative-screens.md#a-question)). When none is, the mouse comes first ([below](#the-mouse-on-the-palette-editor)), and a frame its buttons took ends there; then the entered value's frame while a value is entered, and the walk's dispatch table otherwise.

| Mode | Up / Down | Left / Right | A / Start | B / Escape | Typing |
|---|---|---|---|---|---|
| Walk | move the row; Up past `preset` leaves, Down at the last row is an end stop | the preset on its row, the channel on a shade row, nothing on an action row | the action on its row; enter the value on a shade row | B leaves | — |
| Entered value | step the value by its place, on the key repeat | move the place | keep the value | put back the value it had when entered | a digit replaces the picked place's digit |
| Question | — | pick `no` or `yes` | answer | `no` | — |

A move cues TINK and an end stop cues nothing, everywhere on the screen. Tab, the next field, does nothing while a value is entered: the screen has no field after it.

### An entered value

An entered value is the game's number entry ([input.md](input.md#a-number-entry)), held in `PaletteEditorState::entering` while there is one:

```cpp
std::optional<systems::NumberEntry> entering;   // the cursor's channel on its shade row, 0-255 in three places
bool paletteEditorEntering(const GameContext&) noexcept;   // a value is entered on this screen
```

A on a value, or a click on it, opens the entry on the channel's value, `0` to `255` in three places, the pick on the hundreds; it zeroes `GameFlowState::keyRepeatTimer` and cues nothing. Each frame then runs `numberEntryFrame`: what was typed, then Up and Down by the picked place on the key repeat (a press at once, a hold again 23 frames later and every 9 after that), then the presses. From `099` at the hundreds Up gives `199`, then `255`, then nothing; a step that would change nothing is an end stop.

After the frame, and after every click on the value, the channel is compared with the entry: when they differ the working palette's channel takes the entry's value and the wiring's `apply` and then `save` fire, so the atlas holds the new colors before anything names them. A keeps the value with TINK. B and Escape set the value back to `valueOnEntry` — written through `apply` and `save` unless the channel already holds it — and cue nothing.

`textFieldFocused` answers true while `paletteEditorEntering` does, so the host declares text input and the digit keys type into the picked place rather than act ([input.md](input.md#typed-text)).

### The mouse on the palette editor

Ahead of the buttons, while no question is up and Select is not held:

| The mouse | Does |
|---|---|
| moves onto a row (`paletteEditorRowAt`) | puts the cursor there, shown at once; on a shade row over a value's column (`channelAt`: its three digits and the gap before them) the channel too. With a value entered, the value stays entered and the pad and the keyboard go on writing in it: the cursor is drawn before the row and channel under the mouse (`PaletteEditorState::pointedRow`, `pointedChannel`), where the next click lands — nowhere while the mouse is on the value itself, its digits and its arrows, which can stand on the line of the row beside it |
| left button on the back arrow | leaves, as B does |
| left button on the up page arrow | leaves, as Up on the first row does; with a value entered, keeps it first with TINK, as any click off it does |
| right button | with a value entered, puts it back and closes it, as B does; with none, leaves |
| left button on a row | moves the cursor there, then: on the preset row the preset selector's click (`selectorClick(kPresetLayout, x)`) - on an arrow's column a step that way, an end stop at the end it names, anywhere else the next slot, 99 round to 1; on an action row acts as A does; on a shade's value enters it |
| left button on an entered value | `clickNumberEntry` at `valueLayout(shade, channel)`: an up or down arrow steps it, a left or right arrow moves the place, a digit picks it; beside its digits in its own column, nothing |
| left button anywhere else, with a value entered | keeps the value with TINK, then acts where it landed as above |

The rows of the mouse are the four lines above the shades, each a glyph high, and the four shade rows, each `kEntryPitch` tall and centered on its line, across the screen's width. Nothing in the held preview takes the mouse; a question takes it as every question does.

### The actions and their questions

```cpp
bool paletteEditorActionCanAct(PaletteEditorRow action, std::uint8_t preset,
                               const CustomPalettes* palettes) noexcept;
```

| Action | An end stop while | Asks first while | Does |
|---|---|---|---|
| load preset | the slot is empty, or holds the working palette | the working palette has unsaved changes (`hasUnsavedChanges`) | working palette = the slot; `apply`, `save` |
| save preset | the slot already holds the working palette | the slot holds a different palette | the slot = the working palette, present; `save` |
| clear preset | the slot is empty | always | the slot emptied; `save`. The working palette is untouched. When the slot held the palette in use and no other slot holds it, `customPalette` is cleared through `changeSettings`, so the game returns to the ramp underneath |

A question opens on `no` with the screen-change cue and the blink re-armed. `yes` does the action; `no` and B change nothing. Either way the question closes with the screen-change cue and the cursor still on the row. With no `palettes` behind the wiring, the preset step, entering a value and all three actions are end stops; the walk and the way out still work.

### The picture

```cpp
Layers PaletteEditorScreen(const PaletteEditorState& ui, const Settings& s,
                           const CustomPalettes& palettes, bool blinkOn, const TileAtlas& atlas);
```

Two layers: the backdrop (`editor-backdrop`, depth 0), and one of `editor-preview` while the held preview is up (below), `editor-question` while a question is up — `YesNoQuestion` with the question's words — or `editor-content`:

| Question | Title | Lines |
|---|---|---|
| `LOAD_UNSAVED` | `load preset` | `your palette is` / `not saved` |
| `SAVE_OVER` | `save preset` | `replace` / `preset nn` |
| `CLEAR` | `clear preset` | `empty` / `preset nn` |

`editor-content` holds the up arrow (`PageArrows` named `editor`), the back arrow while `mouseHere` is set (`BackButton`), the heading and its asterisk, the preset row — `Selector(kPresetLayout, "preset", …)`, the slot's number as two digits, dimmed while the slot is empty (`SelectorInk::DIM`), with `preset-left` / `preset-right` where a step that way exists — the three action labels — each through `DimGlyphs` while `paletteEditorActionCanAct` says it can do nothing — the four shade rows and the row cursor. While a value is entered it is drawn as `NumberEntry("value", …, NumberEntryLook::FOCUSED)` at `valueLayout(shade, channel)`: its digits through `SelectedGlyphs`, `value-left` / `value-right` either side where the place can move, and `value-up` / `value-down` over and under the picked digit where a step would change the value. The cursor is not drawn, and the hint `a confirms b cancels` stands at the bottom. The layer's `regions` are the band: the working palette's four colors as opaque `ColorFill` rectangles down the right of the shade rows.

**The editor draws through the built-in ramp underneath** — `clampShadeRamp(s.shadeRamp)`, never `paletteIndexOf(s)` — so stepping a value never recolors the editor itself. The band shows the working palette's colors directly.

**While `previewing` is set the held preview takes the screen**, from the editor and from any question. Its two layers are drawn entirely through the custom set, `kCustomRamp`, whatever the settings say, because the preview is where the palette is judged:

| Layer | Holds |
|---|---|
| `editor-backdrop` | `PreviewBackdrop(atlas, kCustomRamp)`: the plain backdrop with columns `kPreviewWallLeftColumn` (0) and `kPreviewWallRightColumn` (19) replaced, row by row, by the playfield's own left wall from `kTypeAGameplayTilemap`, so the bricks repeat as they do beside the well. They are background cells through the content palette, which draws the brick's lightest shade as a color |
| `editor-preview` | the heading and its asterisk, as the editor draws them, then `PalettePreview(atlas, kCustomRamp, std::nullopt)`: `selected` through `SelectedGlyphs`, `unselected` through `Glyphs` and `dimmed` through `DimGlyphs`, each centered at `palettePreviewWordY(i)`, then `PiecePreview("preview-piece", …)` where the Palette screen draws its pieces. A custom palette belongs to no level, so the `level` item is off. No regions |

Nothing else is drawn while it is up: no arrow, no preset row, no labels, no shade rows, no cursor and no hint. The words and the pieces stand between the two walls; `kPalettePreviewWordPitch` sets the words' spacing and moves nothing else. The host's render callback has the screen's case:

```cpp
case kirpich::GameState::PALETTE_EDITOR: {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::PaletteEditorScreen(
        game.paletteEditor, settings, palettes, game.screens.cursorVisible, tiles);
    submit(screen);
    return;
}
```

## The rotation screen

Up on the Palette screen opens the screen that chooses which rotation a round's palette follows (`Settings::paletteRotation`), and shows the ten palettes that rotation gives. Everything it has lives in `src/render/screens/palette_rotation/`; the walk its selector steps is in `src/systems/`:

| File | Holds |
|---|---|
| `rotation_screen_state.h` | `RotationScreenState` — the cursor's row, the held preview's flag and its level, and whether the mouse is over the picture — and `RotationScreenRow` |
| `rotation_screen.h` / `.cpp` | the logic: `RotationWiring`, opening, the mouse, the two input tables and the installer |
| `layout.h` | every position, in viewport pixels, the grid's place functions, the selector's layout (`kSelectorLayout`), the menu rows' mouse bands (`rowAt`), and the fit checks |
| `level_grid_digits.h` / `.cpp` | `LevelGridDigits`, the grid's ten level numbers |
| `level_grid_swatches.h` / `.cpp` | `LevelGridSwatches` and `LevelColors`, the grid's ten swatches |
| `screen.h` / `.cpp` | `PaletteRotationScreen`, the layers |
| `src/systems/rotation_walk.h` / `.cpp` | `RotationChoice`, `rotationChoiceOf`, `nextRotationChoice`, `rotationWalkPlace`, `rotationChoiceAtPlace`, `rotationPlaceOf` — the walk |

### The rows

```
palette rotation       the heading
0    1    2    3    4  the ten levels, each its number over its four colors
5    6    7    8    9
edit rotation          opens the rotation editor
rotation   < hotter >  the rotation a round follows
```

The menu's two rows are `RotationScreenRow::EDITOR` and `SELECTOR`, top to bottom. The screen opens with the cursor on the selector from the Palette screen, and on the editor item when the rotation editor returns to it.

### Opening and leaving

```cpp
struct RotationWiring {
    CustomRotations*                            rotations = nullptr;
    std::function<void(const CustomRotations&)> save;
};

void openRotationScreen(GameContext&, RotationScreenRow row = RotationScreenRow::SELECTOR);
void installRotationScreen(GameStateDispatcher&, SettingsWiring, RotationWiring);
```

`openRotationScreen` resets `GameContext::rotationScreen` — the preview down, its level 0 — puts the cursor on `row`, shows the cursor, arms the shared blink, records whether the mouse is already over the picture (`mouseHereOnOpening`) and enters `GameState::PALETTE_ROTATION`. The Palette screen calls it on Up with the screen-change cue; the rotation editor calls it with `EDITOR` when it is left. Down on the selector and B on either row return to the Palette screen through `openPaletteSettings`, with the screen-change cue. A or Start on the editor item opens the rotation editor with the screen-change cue ([below](#the-rotation-editor)). The screen writes no background map and no object buffer, and saves no caller.

`RotationWiring::rotations` is the host's live rotations; `save` writes their document. With `rotations` null the selector offers the presets alone and the editor item opens nothing. The rotation editor takes the same wiring. The host builds it beside the palette wiring:

```cpp
const kirpich::systems::RotationWiring rotationWiring{
    .rotations = &rotations,
    .save = [&saves](const kirpich::CustomRotations& current) {
        kirpich::saveCustomRotations(current, saves);
    },
};
kirpich::systems::installRotationScreen(dispatcher, settingsWiring, rotationWiring);
```

### Input

Each frame runs `blinkScreenCursor`, then reads Select as a level: `RotationScreenState::previewing` is set to whether Select is held this frame, and brings `mouseHere` up to date. While Select is held the held preview's table runs and nothing else, the mouse included; otherwise the mouse, then, when no mouse button was the frame's, the menu's table.

| Mode | Up | Down | Left / Right | A / Start | B |
|---|---|---|---|---|---|
| Menu | move to the editor item; an end stop there | move to the selector; on the selector, leave | step the rotation on the selector; nothing on the editor item | open the rotation editor on the editor item, with rotations behind the wiring; nothing on the selector | leave |
| Held preview | the next level | the previous level | Left the previous level, Right the next | nothing | nothing |

The mouse on the menu:

| The mouse | Does |
|---|---|
| moves onto a row (`rowAt`: the screen's width, and the pitch between the two rows centered on each, so they touch) | puts the cursor there, shown at once |
| left button on the editor item | opens the rotation editor, as A does |
| left button on the selector's row | the selector's click (`changeSelector` with `selectorClick(kSelectorLayout, x)`): on an arrow's column a step that way, an end stop at the end it names; anywhere else the next stop of the walk, from the last back to `off` |
| left button on the down page arrow | leaves, as Down on the selector does |
| left button on the back arrow, or the right button | leaves, as B does |

The preview's level runs 0-9 and stops at both ends. It keeps its value from one hold to the next until the screen is left. A move or a step cues TINK, an end stop cues nothing, and Select itself cues nothing.

### The rotation walk

```cpp
struct RotationChoice { PaletteRotation mode = PaletteRotation::OFF; std::uint8_t slot = 0; };

std::optional<RotationChoice> rotationChoiceOf(const Settings&, const CustomRotations*) noexcept;
std::optional<RotationChoice> nextRotationChoice(std::optional<RotationChoice> from,
                                                 const CustomRotations*, int delta) noexcept;
WalkPlace rotationWalkPlace(const Settings&, const CustomRotations*, std::optional<int> kept = std::nullopt) noexcept;
std::optional<RotationChoice> rotationChoiceAtPlace(const Settings&, const CustomRotations*, int index) noexcept;
int rotationPlaceOf(const RotationChoice& stop, const CustomRotations*) noexcept;
```

The selector is one sequence: `off`, the three presets in `PaletteRotation`'s order, then every **present** slot of the custom rotations in slot order. With slots 1, 4 and 7 saved it runs `off, hotter, colder, rainbow, C01, C04, C07`. Every present slot is a stop, two slots holding the same rotation included.

- From `off` or a preset, Right steps to the next of those, and from `rainbow` to the first present slot; Left steps to the previous, and from `off` it is an end stop.
- **Landing on a slot** copies the slot's rotation into the working rotation, fires the wiring's `save`, and sets `paletteRotation` to `CUSTOM` through `changeSettings`. A step from one slot to another changes no setting; the selector's own TINK is its cue.
- From a slot, Right steps to the next present slot, an end stop after the last; Left steps to the previous present slot, and from the first lands on `rainbow`, the working rotation left alone.
- A working rotation saved in no slot is **off the walk**: the value reads `C`, Left lands on `rainbow`, Right on the first present slot.

`rotationChoiceOf` is where the settings stand: `off` and the presets are themselves, `CUSTOM` is the slot the working rotation is saved in, and nothing while it is saved in no slot or there are no rotations. The row is the shared selector, and its places are the walk's stops: `rotationWalkPlace` gives `off` and each preset a place, then each present slot one after them, the `C` alone taking a place of its own between `rainbow` and the first slot (`walkPlace`, `src/systems/walk_place.h`, as the palette walk's). The screen keeps the selector's index (`RotationScreenState::place`), as the Palette screen does: empty when the screen opens, so the first index is read from the settings, and after every step the place of the stop it landed on (`rotationPlaceOf`), a slot by its number - two slots holding the same rotation are two places, and the selector stands on the one stepped onto. `rotationWalkPlace` counts the places and takes the kept index while it is one of them. A press or a click steps the index (`changeSelector`), and `rotationChoiceAtPlace` names the stop it lands on, which the screen applies as above; it answers nothing for the off-walk place. The picture draws the arrows and the value from the same place, so an arrow stands exactly where a press would move and the value is the stop stood on. The walk follows the enum's declared order; a `static_assert` in `rotation_walk.cpp` holds the order, so reordering `PaletteRotation` fails to build rather than reordering the walk.

### The picture

```cpp
using LevelColors = std::array<std::array<retropp::Rgba8, 4>, kRotationLevelCount>;

Layers PaletteRotationScreen(const RotationScreenState& ui, const Settings& s,
                             const CustomRotations& rotations, bool blinkOn,
                             const TileAtlas& atlas);
Sprites LevelGridDigits(const TileAtlas& atlas, std::uint8_t ramp);
Regions LevelGridSwatches(const LevelColors& levels);
```

Two layers: the backdrop (`rotation-backdrop`, depth 0), and either `rotation-preview` while the held preview is up or `rotation-content`.

`rotation-content` holds the heading, the grid's digits, the editor item, the selector — `Selector(kSelectorLayout, "rotation", value, …)` over `rotationWalkPlace`, so its arrows are `rotation-left` / `rotation-right` where the walk can step — the blinking cursor before the row it is on, the down page arrow (`PageArrows` named `rotation`), and the back arrow while the mouse is over the picture. The value reads the stop the selector stands on: `off` or the preset's name (`presetRotationName`); for a slot, its name, or `C` and its number as two digits (`C01`) where it has no name; `C` alone for a rotation saved in no slot. `layout.h` asserts that `kSelectorValueMaxGlyphs` (7) has room for a preset's name and a saved rotation's. The layer's `regions` are the grid's swatches.

The grid is two rows of five: level `i` in column `i % 5` of row `i / 5`, its digit at `gridDigitX(i)`, `gridDigitY(i)` over its swatch at `gridSwatchX(i)`, `gridSwatchY(i)`. Each swatch is a `ColorSwatch` of `kGridSquare`-pixel squares named `rotation-level-<i>`, so a square is `rotation-level-<i>-<shade>`. The colors are the selected mode's ten (`rotationPalettes`), so the grid changes as the selector steps; on `off` every cell is the player's own palette (`shadesOf` at `paletteIndexOf(s)`), which is what every level of a round looks like then. The menu draws through `paletteIndexOf(s)`.

**While `previewing` is set the held preview takes the screen.** It is the palette editor's preview through one level's palette, with the level beside it:

| Layer | Holds |
|---|---|
| `rotation-backdrop` | `PreviewBackdrop(atlas, preview)`, the backdrop with its two brick walls |
| `rotation-preview` | the heading, where the menu draws it, and `PalettePreview(atlas, preview, previewLevel)`: the words, the pieces and the `level` item. No regions |

`preview` is `kRotationRamp` while a rotation is on, and `paletteIndexOf(s)` on `off`. The rotation set holds the mode's palette at `previewLevel` while the preview is up (`rotationPaletteFor`, above), so the preview shows the level as a round will draw it. Nothing of the menu is drawn while it is up.

The shared component it adds:

| Component | Returns |
|---|---|
| `ColorSwatch(keyStem, colors, x, y, square)` (`render/components/color_swatch.h`) | four opaque `ColorFill` squares of `square` pixels, abutting from (x, y), named `<keyStem>-<i>` |

The `level` item is `PalettePreview`'s, the shared selector laid out by `kPalettePreviewLevelLayout` (`src/render/components/palette_preview.h`): the word `level` at (48, 128), the number at (96, 128), `preview-level-left` at (88, 128) and `preview-level-down` at (96, 136) while the level is above 0, `preview-level-right` at (104, 128) and `preview-level-up` at (96, 120) while it is below 9. Its four directions step `previewLevel` through `changeSelector` over the ten levels, Up and Right a step on and Down and Left a step back, with an end stop at 0 and at 9. The words, `kGridSquare` and `kGridRowPitch` are each one constant in `layout.h`. The render callback has the screen's case:

```cpp
case kirpich::GameState::PALETTE_ROTATION: {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::PaletteRotationScreen(
        game.rotationScreen, settings, rotations, game.screens.cursorVisible, tiles);
    submit(screen);
    return;
}
```

## The rotation editor

`edit rotation` on the rotation screen opens the editor for the player's working rotation and their rotation slots. Everything it has lives in `src/render/screens/rotation_editor/`; the field a save is named in is the shared `TextField` ([input.md](input.md#a-text-field)):

| File | Holds |
|---|---|
| `rotation_editor_state.h` | `RotationEditorState` — the row and the level cell, the preset, the entered number, the name's field, the question, the held preview's flag, whether the mouse is over the picture and where it points while a number is entered — and `RotationEditorRow`, `RotationEditorQuestion`, `RotationEditorSpot` |
| `rotation_editor.h` / `.cpp` | the logic: opening, the Select level, the mouse, the four input tables and the name screen's frame, `rotationEditorNaming`, the installer, and the answers the picture asks for |
| `layout.h` | every position, in viewport pixels, the grid's cell functions, the rows' lines (`rowY`), the preset selector's layout (`kPresetLayout`), an entered cell's selector layout (`cellSelectorLayout`) and the ten-step (`kNumberTenStep`), the mouse's places (`spotAt`), the name screen's title (`kNameTitle`), and the fit checks |
| `level_cells.h` / `.cpp` | `LevelCells`, the grid's text: each level's digit, colon and number, the entered cell as the shared selector, and the grid's cursor |
| `level_cell_swatches.h` / `.cpp` | `LevelCellSwatches`, each level's four colors under its text |
| `screen.h` / `.cpp` | `RotationEditorScreen`, the layers |

### The rows

```
custom rotation *      the heading, with an asterisk while the working rotation has unsaved changes
preset   < neon    >   what the three actions name: hotter, colder, rainbow, then slots 1-99
load preset            copy the preset into the working rotation
save preset            name the working rotation and write it into the slot
clear preset           empty the slot
 0: 12       5: 31     the ten levels, two columns of five: the level, a colon, the number of the
 ▮▮▮▮        ▮▮▮▮      palette it wears, and that palette's four colors under it
 1: C04      6: 80
 ...
```

`RotationEditorRow` walks `PRESET`, `LOAD`, `SAVE`, `CLEAR`, `LEVELS`; `LEVELS` is the grid, and `RotationEditorState::level` (0-9) is the cell. The level is kept while the cursor is on the rows above the grid, and the held preview shows it.

### Opening and leaving

```cpp
void openRotationEditor(GameContext&, const CustomRotations* rotations);
void installRotationEditor(GameStateDispatcher&, SettingsWiring, RotationWiring,
                           const CustomPalettes* palettes);
```

`openRotationEditor` resets `GameContext::rotationEditor`, puts the preset on the slot `savedSlotOf(*rotations)` names, or on slot 1 when the working rotation is saved in no slot or `rotations` is null, shows the cursor, arms the shared blink, records whether the mouse is already over the picture (`mouseHereOnOpening`) and enters `GameState::ROTATION_EDITOR`. The rotation screen calls it from its editor item with the screen-change cue. The editor takes the rotation screen's `RotationWiring` and the `SettingsWiring`, for the one change it makes to the settings, and reads the custom palettes for the walk its numbers step along; it never writes them:

```cpp
kirpich::systems::installRotationEditor(dispatcher, settingsWiring, rotationWiring, &palettes);
```

B returns to the rotation screen with the cursor on its editor item, through `openRotationScreen(game, RotationScreenRow::EDITOR)`, with the screen-change cue. The editor writes no background map and no object buffer, and saves no caller.

### Input

Each frame runs `blinkScreenCursor`, then reads Select as a level: `RotationEditorState::previewing` is set to whether Select is held this frame, and brings `mouseHere` up to date. While it is set, the held preview's table runs in the walk, and in every other mode no table runs, so an entered number, the name screen and a question keep their place until Select is released, and nothing typed meanwhile is written. Otherwise the name screen's field takes the frame while it is up, a question while one is up ([declarative-screens.md](declarative-screens.md#a-question)), or the mouse reads the frame and, when no mouse button was the frame's, one table runs: an entered number's while a number is entered, and the walk's otherwise.

| Mode | Up / Down | Left / Right | A / Start | B |
|---|---|---|---|---|
| Walk | move the row; in the grid, walk the column — Up from its top cell returns to `clear preset`, Down from `clear preset` enters the top of the column the cursor was last in | the preset on its row; the other column in the grid; nothing on an action row | the action on its row; enter the number on a cell; nothing on the preset row | leave |
| Entered number | Up ten stops forward along the palette walk, Down ten back, on the key repeat | one stop along the palette walk, on the key repeat | keep the number | put back the palette the level wore when entered |
| Name screen, which the keyboard types into too | turn the character at the place, on the key repeat | nothing | A: the next place, finishing on the seventh; Start: finish | the previous place; on the first, cancel the save |
| Question | — | pick `no` or `yes` | answer | `no` |
| Held preview (in the walk) | Up the next level, Down the previous | Right the next level, Left the previous | nothing | nothing |

The mouse, in the walk and on an entered number:

| The mouse | Does |
|---|---|
| moves onto a row or a cell (`spotAt`: a row above the grid is the screen's width and its own line; a cell is its column's width and the row's pitch from `kCellBandRise` above its text, holding its colors) | in the walk, puts the cursor there, shown at once. With a number entered, leaves it entered and draws the cursor on that row or cell, where the next click lands (`RotationEditorState::pointed`) — nowhere while the mouse is on the entered cell or its arrows |
| left button on the preset row | the preset selector's click (`selectorClick(kPresetLayout, x)`): on an arrow's column a step that way, an end stop at the end it names; anywhere else the next stop, from slot 99 back to `hotter` |
| left button on an action | what A does there: the action, its question, or nothing where it cannot act |
| left button on a cell | enters its number, as A does |
| left button on one of the entered number's arrows | the entered cell's selector click (`selectorClick(cellSelectorLayout(level), x, y, kNumberTenStep)`): the up and down arrows' squares ten stops on and back, the left and right arrows' columns one stop, each an end stop at the end it names |
| left button anywhere else on the entered cell | the same click: the next stop, from the walk's last stop back to the first ramp; the number stays entered |
| left button anywhere else, with a number entered | keeps the number with TINK, then acts where it landed as above |
| left button on the back arrow | leaves, as B does in the walk, a number entered or not |
| right button | with a number entered, puts it back, as B does; with none, leaves |

The name screen takes the mouse as every name screen does, and a question as every question does; nothing in the held preview takes it.

Up on `preset` and Down on a column's bottom cell are end stops, and so are Left in the left column and Right in the right one. A move, a step and a turn cue TINK; an end stop cues nothing, and so does Select itself. The preview's level is the cursor's own cell, so it opens on the selected cell and, released in the grid, leaves the cursor on the level last shown.

### The preset selector

```cpp
WalkPlace rotationEditorPresetPlace(RotationChoice preset, const CustomRotations*) noexcept;
RotationChoice rotationEditorPresetAtPlace(int index) noexcept;
std::string rotationPresetText(RotationChoice preset, const CustomRotations&);
```

The preset is a `RotationChoice` (`src/systems/rotation_walk.h`): a shipped rotation with slot 0, or `CUSTOM` with a slot 1-99. The row is the shared selector, and its places are the preset's stops: `hotter`, `colder` and `rainbow` in `PaletteRotation`'s order, then every slot, present or empty, one place each (`rotationEditorPresetPlace`). Left from `hotter` and Right from slot 99 are end stops; Right from `rainbow` is slot 1 and Left from slot 1 is `rainbow`. A press or a click steps the selector's index (`changeSelector`) and `rotationEditorPresetAtPlace` names the preset it lands on. With no rotations the selector has the one place it stands on, and so steps nowhere and draws no arrows. The arrows are the selector's, `preset-left` and `preset-right`.

`rotationPresetText` is what the selector reads: a shipped rotation's name, a slot's name where it has one, and the slot's number — `1` to `99`, no leading zero — where it has none. An empty slot's value is drawn dimmed, the selector's `SelectorInk::DIM`, while its label and arrows are drawn as they are. The selector's value has room for seven characters.

### The actions and their questions

```cpp
bool rotationEditorActionCanAct(RotationEditorRow action, RotationChoice preset,
                                const CustomRotations*) noexcept;
```

| Action | Acts on a shipped rotation | Acts on a slot | Asks first while | Does |
|---|---|---|---|---|
| load preset | while its table differs from the working rotation | while present and holding another rotation | the working rotation has unsaved changes (`hasUnsavedChanges`) | the working rotation takes the table or the slot's rotation; `save` |
| save preset | never | always | the slot is present and holds a different rotation | raises the name screen ([below](#naming-a-save)) |
| clear preset | never | while present | always | the slot emptied, name and all; `save`. When the mode is `CUSTOM`, the slot held the working rotation and no other slot holds it, `paletteRotation` is set to `OFF` through `changeSettings`; the working rotation is left as it is |

Loading a shipped rotation is how a preset seeds a rotation of the player's own. Saving onto the slot that already holds the working rotation is how a saved rotation is renamed. An action that cannot act asks nothing and cues nothing, and its label is drawn through `DimGlyphs`; the action and its label both ask `rotationEditorActionCanAct`, which is false with no rotations and for any row that is not an action.

A question opens on `no` with the screen-change cue and the blink re-armed. `yes` does the action; `no` and B change nothing. The question closes with the screen-change cue — and after `save preset`'s, `yes` raises the name screen in its place.

| Question | Title | Lines |
|---|---|---|
| `LOAD_UNSAVED` | `load preset` | `your rotation is` / `not saved` |
| `SAVE_OVER` | `save preset` | `replace` / `preset nn` |
| `CLEAR` | `clear preset` | `empty` / `preset nn` |

### Naming a save

`save preset` raises the name screen with the screen-change cue: `naming` set, and `name`, the shared name screen ([declarative-screens.md](declarative-screens.md#a-name-screen)) titled `save preset`, opened by `openNameEntry` — a `TextField` of seven places on `kNameWheel`, walked `IN_ORDER` ([input.md](input.md#a-text-field)), with `confirm` and `cancel` under it. It is the screen a player's username is written on too ([player-profile.md](player-profile.md#the-name-screen)). It opens holding `rotationPresetText` of the slot — its name, or its number where it has none — left-aligned, the cursor on the field's row with the field not entered — A or a click enters it — and the pick on its first place. Nothing is written to the slot until the name is confirmed.

```cpp
bool rotationEditorNaming(const GameContext&) noexcept;   // the name screen is up, its field entered
```

In the entered field the pad writes the name as it does a top-score name ([high-score-state.md](high-score-state.md)), on the top-score wheel's order: Up and Down turn the character at the place, Left and Right step the pick through the name, A moves on and confirms on the seventh, Start confirms from any place, and B moves back. The keyboard types at the place, and a character the wheel lacks, such as a colon, is dropped. Typing the seventh character does not confirm the name. Escape, B on the first place and Backspace once the whole name is empty leave the field for its row. Tab moves the cursor on to `confirm` and `cancel`, where A takes the one it is on; Start confirms from anywhere; the mouse takes a click on either, enters the field with a click on it and turns a place by its arrows once entered. Cancelling writes nothing and cues the screen change: `cancel`, B or Escape on a row, the back arrow, and the right button outside the entered field.

`rotationEditorNaming` is true while the name screen is up in `ROTATION_EDITOR` with its field entered, under the held preview too. It is the editor's part of `textFieldFocused` ([input.md](input.md#typed-text)), so the keyboard's lettered keys type there rather than act. Select's default key is Backspace, so with the default controls the held preview over the name screen is a controller's alone.

Confirming is the save: the slot becomes present, holding the working rotation under the field's seven places — the slot's number where every place is a space — `save` fires and the confirm cues TINK. The name reads on this screen's selector and on the rotation screen's.

### An entered number

```cpp
std::optional<PaletteChoice> levelPaletteChoice(const RotationEditorState&, const CustomRotations&,
                                                const CustomPalettes*, std::size_t level) noexcept;

// src/systems/palette_walk.h
PaletteWalkPlace paletteWalkPlaceOf(std::optional<PaletteChoice> at, const CustomPalettes*) noexcept;
std::optional<PaletteChoice> paletteChoiceAtPlaceOf(bool offWalk, const CustomPalettes*, int index) noexcept;
```

A level stores colors; its number is a derived identity. `levelPaletteChoice` is the stop a cell reads: `entered` for the cell being entered, and for every other cell `paletteChoiceOfColors` of the level's colors — a ramp's number, `C` and a saved palette's slot, or `C` alone for colors on no stop. A or Start on a cell, or a click on it, enters it: `entering` set, `entered` the cell's stop, `colorsOnEntry` its colors, the key repeat zeroed, no cue.

The entered number is the shared selector ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)) over the Palette screen's walk ([above](#the-palette-screens-walk)) — the eighty ramps, then the present saved palettes. Its index is where `entered` stands, `paletteWalkPlaceOf(entered, palettes)`: each ramp and each present slot its own place, by its own number, and the `C` alone the off-walk place between the last ramp and the first slot. A change hands the new index to `paletteChoiceAtPlaceOf` for the stop it lands on, which becomes `entered`. Left and Right step it one stop and Up and Down ten (`kNumberTenStep`), forward and back. All four are read on the key repeat, in that order, a held direction being the whole frame's input: a press steps at once, a hold steps again 23 frames later and every 9 after that, each firing one `changeSelector` press. A ten-step clamps, as every selector's step does: it runs as far as the walk goes and stops at its end, so Up from ramp 76 with slots 1, 4 and 7 saved lands on `C07`, and Down from ramp 4 on ramp 1. Each change copies the stop's colors into the level (`colorsOf`), writes the rotations document through `save`, and cues TINK; a step that cannot move at all is an end stop and writes and cues nothing. **The index is where `entered` stands, never a stop read back off the level's colors**: a saved palette holding a ramp's colors reads as that ramp, and a walk that re-derived its place each step would fall back onto the ramp and never reach the slots after it. With no palettes the walk is the ramps alone. The arrows are the selector's: `rotation-editor-number-left` and `-down` stand where a step back exists, `-right` and `-up` where a step forward does. Because a ten-step clamps, it can move exactly where a single step can, so Up shows with Right and Down with Left. A keeps the number with a TINK; B puts `colorsOnEntry` back, writing the document only when the colors changed, with no cue.

### The held preview

While Select is held the editor shows the palette editor's preview through the working rotation's palette for the selected level — whichever rotation is switched on, `OFF` included — with the `level` item under the pieces showing which level it is, exactly as the rotation screen's preview does. `rotationPaletteFor` yields that palette while `rotationEditor.previewing` is set ([above](#the-frames-palette)), so the reconcile puts it on the rotation set and the preview draws through `kRotationRamp`.

### The picture

```cpp
Layers RotationEditorScreen(const RotationEditorState& ui, const Settings& s,
                            const CustomRotations& rotations, const CustomPalettes& palettes,
                            bool blinkOn, const TileAtlas& atlas);
Sprites LevelCells(const RotationEditorState&, const CustomRotations&, const CustomPalettes&,
                   bool blinkOn, const TileAtlas&, std::uint8_t ramp);
Regions LevelCellSwatches(const RotationProgression&);
```

Two layers: the backdrop (`rotation-editor-backdrop`, depth 0), and one of `rotation-editor-preview` while the held preview is up, `rotation-editor-name` while the name screen is up — the title `save preset` and the name as a focused `TextField`, both centered — `rotation-editor-question` while a question is up, or `rotation-editor-content`.

`rotation-editor-content` holds the heading and its asterisk (`hasUnsavedChanges`), the preset row — `Selector(kPresetLayout, "preset", …)` — the three action labels, the row cursor before a label on the four upper rows, `LevelCells`, and the back arrow while the mouse is over the picture. The layer's `regions` are `LevelCellSwatches(rotations.working)`. Level `i` stands in column `i / 5` of row `i % 5`; from its cell's left edge (`cellX(i)`, `cellY(i)`) come the cursor (`kCellCursorDx`), the level's digit (`kCellLevelDx`), the colon (`kCellColonDx`), the entered number's left arrow (`kCellLeftArrowDx`), the number (`kCellNumberDx`, at most three characters, `C04`) and its right arrow (`kCellRightArrowDx`). The entered cell is drawn as the shared selector laid out by `cellSelectorLayout(i)` — the digit and colon its label, the number its option, its arrows keyed `rotation-editor-number` — and every other cell as the same glyphs, named by position, so a cell keeps its identity as it is entered and kept. The entered number's up and down arrows stand centered on the number's field (`kCellVerticalArrowDx`), the up arrow at `kCellUpArrowDy` and the down arrow at `kCellDownArrowDy`. Those offsets are set by where each arrow inks (`kUpArrowInkTop`, `kDownArrowInkBottom`) rather than by a whole glyph, so each stands one pixel off the number. The swatch stands under the digit at `cellSwatchX(i)`, `cellSwatchY(i)`, four squares of `kCellSquare` pixels named `rotation-editor-level-<i>`, so a step recolors its cell on the same frame. The entered number draws through `SelectedGlyphs` (`SelectorInk::SELECTED`). While a number is entered the cursor is drawn only where the mouse points (`pointed`): before a row's label, or in a cell's cursor place. The menu, the name screen and the questions draw through `paletteIndexOf(s)`.

**While `previewing` is set the held preview takes the screen**, from the editor, the name screen and any question, drawn entirely through `kRotationRamp`:

| Layer | Holds |
|---|---|
| `rotation-editor-backdrop` | `PreviewBackdrop(atlas, kRotationRamp)`, the backdrop with its two brick walls |
| `rotation-editor-preview` | the heading, where the editor draws it but without the asterisk, and `PalettePreview(atlas, kRotationRamp, level)`: the words, the pieces and the `level` item. No regions |

The heading's words, the question lines, the colon's art, `kGridRowPitch` and `kCellSquare` are each one constant. The render callback has the screen's case:

```cpp
case kirpich::GameState::ROTATION_EDITOR: {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::RotationEditorScreen(
        game.rotationEditor, settings, rotations, palettes, game.screens.cursorVisible, tiles);
    submit(screen);
    return;
}
```

## The Controls screen

The first page's `controls` row opens the screen that rebinds the Game Boy's eight buttons. It is built the way the Display and Palette screens are: logic with no drawing types, a screen function that returns its layers, a case in the render callback's switch, and no initializing state. What it edits is the player's `Controls` (`src/state/controls.h`), and every binding goes through `assignKey` and `assignPad` (`src/systems/controls.h`). [`input.md`](input.md) covers those laws and the save document.

### Wiring

```cpp
kirpich::systems::installControlsScreen(
    dispatcher, settingsWiring,
    kirpich::systems::ControlsWiring{
        .controls = &controls,
        .listen   = [&] { platform.captureRequest(); },
        .captured = [&] { return platform.capturedSource(); },
        .apply    = [&](const Controls& c) { platform.actions(kirpich::systems::actionMapFor(c)); },
        .save     = [&](const Controls& c) { kirpich::saveControls(c, saves); },
    });
```

The settings wiring is only for the way back: B calls `returnToSettings` with it. `controls` is the host's, like `settings`, because it outlives a reset and is saved. `listen` and `captured` are the platform's press capture; `apply` hands the platform the action map the new bindings derive, and `save` writes them out. `apply` then `save` fire once per binding and once per confirmed restore. Every seam defaults to inert, and a wiring with no `controls` treats every captured press as a cancel and the restore row as an end stop.

### Opening, walking and leaving

`openControlsSettings(GameContext&)` resets the screen's state — the cursor on the keyboard cell of the Up row, not waiting — shows the cursor, arms the shared blink, records whether the mouse is already over the picture (`mouseHereOnOpening`) and enters `GameState::CONTROLS_SETTINGS`. The settings screen calls it from its row on Right, Confirm or Start, with the screen-change cue. Like the other two screens, it writes no background map and never saves or restores the caller's picture.

| Action | Does |
|---|---|
| MenuUp / MenuDown | move between the eight button rows and the restore row under them, with end stops |
| MenuLeft / MenuRight | move between the keyboard and controller columns, with end stops; on the restore row, both are end stops |
| Confirm / Start | on a button row, wait for a press on the cell the cursor is on; on the restore row, ask whether to restore the defaults |
| Back | return to the settings screen on its Controls row |

A move cues TINK; an end stop moves nothing and makes no sound. Starting to wait makes no sound.

Ahead of the table the screen reads the mouse, after bringing `ControlsScreenState::mouseHere` up to date:

| The mouse | Does |
|---|---|
| moves onto a row or a cell (`controls::spotAt`: each row its own line across the screen; on a button's row the keyboard cell from its cursor's column to the controller's, the controller cell from there to the edge) | puts the cursor on that row, and on that cell; over a button's label the column is kept |
| left button on a cell, a label or the restore row | what Confirm does there: wait for a press on the cell, or ask whether to restore |
| left button on the back arrow, or the right button | return to the settings screen, as B does |

The mouse takes no part in a wait or in the release guard: those frames return before it is read, and a mouse button is never bound. The restore question takes it as every question does.

The cursor's row is a `ControlsRow` (`src/state/controls_screen_state.h`): the eight `GbButton`s in order, then `RESTORE_DEFAULTS`. `rowOf(GbButton)` and `buttonOf(ControlsRow)` convert between them, `buttonOf` answering nothing for the restore row. The column is kept while the cursor is on the restore row, so going back up returns to the cell it left.

### Restoring the defaults

Confirm or Start on the restore row asks first, the way the settings screen's reset rows do. It sets `ControlsScreenState::confirmingRestore`, puts the answer on "no" (`confirmYes` false), arms the blink and cues the screen change. When the controls already are the defaults there is nothing to restore, so the press is an end stop instead: no question, nothing cued.

While the question is up it takes the frame, through `yesNoQuestionFrame` (`src/systems/yes_no_question.h`), which every such question shares ([declarative-screens.md](declarative-screens.md#a-question)):

| Action | Does |
|---|---|
| MenuLeft / MenuRight | move to "no" / "yes", with TINK; a press toward the answer already chosen is an edge |
| Confirm / Start | answer, and close the question with the screen-change cue |
| Back | close the question as "no" |

"Yes" sets the controls to `kDefaultControls`, then fires `apply`, then `save`, and sets `awaitingRelease` (below). "No" changes nothing. Either way the cursor is back on the restore row.

The question is drawn on the cells every settings confirm uses — the title on the heading row, the question on `kConfirmQuestionFirstRow` and `kConfirmQuestionSecondRow`, and the answers on `kConfirmChoiceRow` at `confirmChoiceColumns(...)`, all in `src/systems/settings_screen.h` — so it reads as those do. `RestoreConfirm(yes, blinkOn, atlas, ramp)` (`src/render/screens/controls/restore_confirm.h`) returns it as a sprite layer of its own — `YesNoQuestion` (`src/render/components/yes_no_question.h`) named `controls-confirm` with the screen's words — and `ControlsScreen` returns that layer in place of the bindings' while it is asked.

### Waiting for a press

Confirm or Start sets `ControlsScreenState::listening` and calls `listen` once. The engine never answers with a press already down when it was asked, so the button that started the wait is not bound to the cell. While the screen waits, the frame reads `captured()` and does nothing else — no action of the screen's own runs, so B cannot leave it and the arrows cannot move it. What it does with an answer:

| Captured | On the keyboard column | On the controller column |
|---|---|---|
| nothing yet | keep waiting | keep waiting |
| Escape (`kCancelKey`) | stop waiting, bindings untouched | the same |
| any other key | `assignKey`, then `apply`, `save`, TINK; stop waiting | ask again (`listen`) and keep waiting |
| a controller button | ask again and keep waiting | `assignPad` with the pad's family, then `apply`, `save`, TINK; stop waiting |
| a mouse button | ask again and keep waiting | the same |

Asking again matters because the engine keeps its answer until it is asked for a new one: without the second `listen`, the screen would read the same unwanted press every frame.

### The release guard

Whenever the screen stops waiting, and whenever "yes" restores the defaults, it sets `awaitingRelease`, and while that is set a frame does nothing but clear the flag once `GameContext::joypad.held` is empty. The game's press edge is per action — an action held this frame and not the last is a press (`src/systems/input.h`) — and a binding or a restore hands the platform a new action map between two frames. A key the player is still holding therefore reads, on the next frame, as a fresh press of whatever it now means: on the A row that is Confirm, which would start another wait on the same cell; a key taken from the B row becomes Back, which would leave the screen; and a "yes" pressed with a key the defaults give to B leaves the screen the same way. Waiting for the release keeps the key from acting on the screen until the player lets go.

### The picture

```cpp
Layers ControlsScreen(const ControlsScreenState& ui, const Controls& controls,
                      retropp::ControllerType padFamily, bool blinkOn, const TileAtlas& atlas,
                      std::uint8_t ramp);
```

Two layers: the backdrop, and a sprite layer holding the `controls` heading, the `key` and `pad` column heads, a row per button, the `restore defaults` row, the cursor, and the back arrow while the mouse is over the picture and no press is awaited. The button rows stand one per line from the first option line, because the settings pages' three-line spacing cannot hold eight rows; the label starts on column 1, the key's name on column 9 and the controller button's name on column 15, each cursor in the cell before its name (`src/render/screens/controls/layout.h`). The restore row stands on line 14, a line below the buttons, laid out as a settings row is: label from column 3, cursor on column 1. While the bindings already are the defaults the label is drawn through `DimGlyphs` (`src/render/components/glyphs.h`), the ramp's dim sprite palette a locked achievement badge uses, because the row has nothing to restore and a press on it does nothing. The cursor blinks while the screen is idle and is held while it waits. While it waits, the waited-on cell reads `...`, line 16 reads `press a key` or `press a button`, and line 17 reads `esc cancels`.

A name fits five cells and uses only what `Glyphs` draws:

- `keyName(SDL_Scancode)` (`src/render/screens/controls/names.h`) — letters and digits as themselves, a short name for the common keys (`enter`, `bksp`, `space`, `lshft`, `lmeta`, `pgup`, `f1`, `kp0`, `kpent`, …), and `k` with the scancode in decimal for anything else, the comma, slash and bracket keys among them.
- `padButtonName(PadButton, ControllerType)` — a face position takes the letter printed there on `padFamily` (the east button is `a` on a Nintendo pad and `b` on an Xbox pad; PlayStation and pads without letters take the Xbox letters), a lettered face button is its letter, shoulders, triggers and stick clicks take the family's names (`lb` / `l1` / `l`, `lt` / `l2` / `zl`), and the rest have one name each (`start`, `selct`, `home`, `share`, `up`, `lslft`, …).

The host passes the family of the first connected pad, or `ControllerType::Standard` when none is connected, reading `platform.connectedGamepads()` each frame:

```cpp
case kirpich::GameState::CONTROLS_SETTINGS: {
    const std::vector<retropp::GamepadInfo> pads = platform.connectedGamepads();
    const retropp::ControllerType padFamily =
        pads.empty() ? retropp::ControllerType::Standard : pads.front().family;
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::ControlsScreen(game.controlsScreen, controls, padFamily,
                                                    game.screens.cursorVisible, tiles,
                                                    paletteIndex);
    submit(screen);
    return;
}
```

**To name another key,** add it to the table in `names.cpp`; a name longer than five characters, or one with a character the font cannot draw, fails `ControlsScreen.KeyNames`, which sweeps every scancode.

## The screens the opener rows lead to

The ghost, fixes, stats and name-digits rows open **carousel** instances (`src/systems/carousel_screen.h`): one option to a screen — a title, an enable row on this screen's first row line, and a description — with Up and Down moving between options, Left and Right turning the shown one on and off, and B returning here. Each instance is one state: `GHOST_SCREEN`, `FIXES_SCREEN`, `STATS_SCREEN` ([statistics.md](statistics.md#the-screens)) and `NAME_DIGITS_SCREEN`, the last holding one option, `name digits`, bound to `Settings::nameDigits`. The new-modes row opens the mode screen (`src/systems/mode_screen.h`), `MODE_SCREEN`: one option, eleven rows of prose, and an optional preview drawn over them.

Both are machines, and neither owns a word of what it shows. The options, the flags their switches toggle, and the state an instance runs in all arrive through their installers:

```cpp
// src/systems/carousel_screen.h
void openCarouselScreen(GameContext& game, GameState loop);
void installCarouselHandlers(GameStateDispatcher& dispatcher, GameState loop, CarouselWiring wiring,
                             SettingsWiring settings);
const CarouselWiring& carouselWiringFor(GameState loop);

// src/systems/mode_screen.h
void openModeScreen(GameContext& game);
void installModeScreenHandlers(GameStateDispatcher& dispatcher, ModeScreenWiring wiring, SettingsWiring settings);
const ModeScreenWiring& modeScreenWiring();
```

`openRowScreen` opens them with the screen-change cue: `openCarouselScreen` starts the instance at `loop` on its first option, `openModeScreen` enters `MODE_SCREEN`; each shows the cursor, arms the blink, notes whether the mouse is over the picture, and enters its state, so the screen is drawn from the frame it opens on. An installer installs the handler into the instance's state and records the wiring; installing the same state again replaces it. `carouselWiringFor` and `modeScreenWiring` answer what was recorded, for the screen functions. A carousel that was never installed answers no options in a release build and asserts in a debug one.

**The buttons.** Up and Down move to the option before or after, with an end stop at each end and the menu move; Right and Left are presses of the enable row's selector (`changeSelector`, `src/systems/selector.h`) over `off` and `on`, so Right turns the shown option on and Left off, a press toward the value already held doing nothing and saying nothing, a change cueing the menu move and firing the wiring's `changed`; B returns to the settings screen through `returnToSettings`. The mode screen has the same Left, Right and B, and no options to move between.

**The mouse.** The right button anywhere and a click on the back arrow return as B does. A click on a carousel's page arrow moves to the option that way while there is one, and does nothing on an arrow that is not drawn (`pageUpArrowAt`, `pageDownArrowAt`, `src/systems/page_arrows.h`). The enable row is the screen's one row: moving onto it shows the cursor at once, and a click anywhere on its band — the line above it, its own and the one below, the screen's whole width (`enableRowAt`, `src/render/components/enable_row.h`) — is the selector's click at `kEnableRowLayout`: on an arrow's column a step that way, nothing at the end it names, and anywhere else the option's other value; a change fires `changed`.

**The pictures.** `CarouselScreen` (`src/render/screens/carousel/screen.h`, drawn while `carouselScreenShown` holds) is a backdrop and, over it, the page arrows named `carousel-up` and `carousel-down` — up above the shown option's title while an option precedes it, down below the description while one follows — the title centered on the heading row, the enable row (the shared `Selector` labeled `enable` over `kEnableOptions`, `off` then `on`, at `kEnableRowLayout` — `src/render/components/enable_row.h` — so it reads `on` or `off` with the arrow toward the value it can still take), the description one line to a row from row 7 to row 15 (`BodyLines`, `src/render/components/body_lines.h`: each line centered, an empty line a blank row, a line cut at twenty cells), the back arrow while the mouse is over the picture, and the blinking cursor on the enable row. The up arrow sits **above** the title because the title belongs to the option, so an arrow inside what the option owns would read as the description scrolling. `ModeScreen` (`src/render/screens/mode_screen/screen.h`, drawn while `modeScreenShown` holds) is the same picture with no page arrows, a description that runs to row 17, and the wiring's `preview` over the description when it has one. The host draws both in its run of declarative screens:

```cpp
// src/main.cpp, in the render callback
if (kirpich::render::carouselScreenShown(game.flow.gameState)) {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::CarouselScreen(
        game.screens, kirpich::systems::carouselWiringFor(game.flow.gameState),
        game.screens.cursorVisible, tiles, paletteIndex);
    submit(screen);
    return;
}
```

`ModeScreenWiring::preview` is `std::function<render::Sprites(const render::TileAtlas&, std::uint8_t)>`: it is handed the atlas and the ramp the screen draws in and returns the sprites to draw. The new-modes screen has none.

**The content is one unit.** `src/systems/enhancement_screens.h` holds what all four screens say, which flag each option binds, and the install that puts them on the dispatcher:

```cpp
kirpich::systems::installEnhancementScreens(
    dispatcher, settings,
    [&] { /* apply and save, as a settings row would */ },
    settingsWiring);             // leaving any of them returns to the settings screen
```

The host passes only what is genuinely its own: the `Settings` the flags reach into, and the seam a change fires. `settings` is held by reference in the installed handlers, so it must outlive the dispatcher — the same lifetime the settings wiring's own pointer demands. The seam and the wiring are copied.

**To add an option to an instance,** append a `CarouselOption` to its table in `enhancement_screens.cpp` and give its flag a home on `Settings` (with the schema bump above), then raise the instance's published count in the header. `kFixesOptionCount`, `kGhostOptionCount` and `kNameDigitsOptionCount` are static-asserted against their tables, so a table that grows without its count fails to compile. The page arrows follow the table: the screen function reads how many options the recorded wiring holds.

**To add an instance,** mint one `GameState` for it, add the table and its prose beside the others, install it in the same call, add its state to `carouselScreenShown`, and open it from its row with `openCarouselScreen`. The shown-option index and the mouse's field on `ScreenUiState` are shared, because only one carousel is ever on screen.

An option's body is wrapped by hand to the twenty-cell screen, in the font's vocabulary (no comma, no apostrophe); an empty line is a paragraph break.

**An option table has to outlive the wiring that reads it.** `CarouselWiring::options` is a borrowed span, and `installCarouselHandlers` records the wiring for its handler and its screen function. A table cannot be static either, since each option points into one particular `Settings`. So the unit allocates each table on install and hands its owner to the recorded wiring, in its `changed` seam: the table lives as long as that wiring, and goes when the instance is installed again.

## The first-launch preset

A first launch asks the player how they prefer their game before the copyright screen, and applies the answer to their settings once. The question is the `FIRST_LAUNCH` state; the preset it applies is a function of the settings alone.

```cpp
// src/state/settings_preset.h
enum class SettingsPreset : std::uint8_t { PURIST = 0, ORIGINAL = 1, ENHANCED = 2 };
inline constexpr int kSettingsPresetCount = 3;

void applySettingsPreset(Settings& settings, SettingsPreset preset) noexcept;
```

`applySettingsPreset` sets the five enhancement flags — `ghostPiece`, `newModes`, `fixAudio`, `showStats` and `nameDigits` — and `dmg.enabled`, and leaves every other value as it is, the DMG look's own parts and contrast included:

| Preset | The five enhancements | `dmg.enabled` |
|---|---|---|
| `PURIST` | off | `ALL` |
| `ORIGINAL` | off | `OFF` |
| `ENHANCED` | on | `OFF` |

`ORIGINAL` is what a default-constructed `Settings` already holds. Nothing records which preset was taken: once applied, the values are the player's like any others, and the settings screen changes them as it changes any.

### When it is asked

```cpp
// src/render/screens/first_launch/first_launch.h
bool isFirstLaunch(const retropp::SaveStore& store);
void openFirstLaunch(GameContext& game);
void firstLaunchScreen(GameContext& game, const SettingsWiring& wiring);
void installFirstLaunch(GameStateDispatcher& dispatcher, SettingsWiring wiring);
```

`isFirstLaunch` holds when the store has neither the `settings` document nor the `stats` document. The statistics are written at the end of every run, so a player who has run the game before has them even if they never changed a setting, and is not asked. The host asks it before anything is written, opens the question after the boot, and installs the handler with the settings wiring every screen here shares:

```cpp
const bool firstLaunch = kirpich::systems::isFirstLaunch(saves);   // before loadSettings
// …
kirpich::systems::installFirstLaunch(dispatcher, settingsWiring);
// …
kirpich::systems::bootGame(game, saves);
if (firstLaunch) {
    kirpich::systems::openFirstLaunch(game);
}
```

`openFirstLaunch` puts the cursor on `ORIGINAL`, shows it, arms the blink and sets `FIRST_LAUNCH`; it cues nothing. Every other launch goes from the boot to the copyright screen as before.

### Input

The cursor opens on `original`, so a player who presses A or Start without reading gets the game as the cartridge plays it. Up and Down move it between `purist`, `original` and `enhanced`, stopping at either end; a move cues the menu tick and an end stop says nothing. A or Start applies the choice's preset to `*wiring.settings`, hands the result to `wiring.apply` and then `wiring.save`, cues the screen change and sets `INIT_COPYRIGHT`. The mouse puts the cursor on the choice it moves onto and its left button chooses that choice, as A does; `choiceAt(x, y)` (`layout.h`) is the hit test, each choice the screen's whole width and `kChoicePitch` high. B and the right button do nothing, because there is no screen behind this one. The screen's own state is `GameContext::firstLaunch`, a `FirstLaunchState` holding the choice the cursor is on.

A run that ends on the question saves nothing from it and keeps the defaults, which are `ORIGINAL`'s values. Its statistics are written as the run ends, so the next launch is not a first launch.

### The picture

```cpp
// src/render/screens/first_launch/screen.h
bool   firstLaunchShown(GameState state) noexcept;
Layers FirstLaunchScreen(const FirstLaunchState& ui, bool blinkOn, const TileAtlas& atlas,
                         std::uint8_t ramp);
```

Two layers: the backdrop (`first-launch-backdrop`), and a sprite layer (`first-launch`) holding the statement, the question, the three choices and the cursor. The statement and the question are `NoticeLines`, centered, twenty characters to a line and `kLineStep` apart: the statement in five lines from `kStatementY`, the question in two from `kQuestionY`. The choices stand left-aligned at `kChoiceX`, which centers the longest, from `kChoiceY` and `kChoicePitch` apart, and the cursor `-` stands `kCursorGap` to their left while `blinkOn`. Every word and position is in `src/render/screens/first_launch/layout.h`, whose `static_assert`s keep the question clear of the choices and every choice on the screen. The host draws it whenever `firstLaunchShown(gameState)` holds:

```cpp
if (kirpich::render::firstLaunchShown(game.flow.gameState)) {
    retropp::FrameDrawState screen;
    screen.layers = kirpich::render::FirstLaunchScreen(game.firstLaunch, game.screens.cursorVisible,
                                                       tiles, paletteIndex);
    submit(screen);
    return;
}
```

The question's `?` is the extras sheet's question mark (`kQuestionGlyphCell`), which `Glyphs` draws for that character.

**To change what a preset sets,** edit `applySettingsPreset`; `tests/test_first_launch.cpp` pins each preset's values and that every other setting is left alone. **To change the words,** edit `kStatement`, `kQuestion` or `kChoiceWords` in `layout.h`, and `kStatementLines` if the statement wraps to a different number of lines — `FirstLaunch.TheWordsWrapToTheLinesTheLayoutLeavesThem` holds the two together. **To add a preset,** add an enumerator after `ENHANCED` and tie `kSettingsPresetCount` to it, give it a word in `kChoiceWords` and its values in `applySettingsPreset`; the layout's checks fail if the column no longer fits on the screen.

## Applying a change

`apply` is the host's, because what a setting means is the host's business. In this port:

```cpp
kirpich::systems::Picture appliedPicture = kirpich::systems::Picture::GAME_BOY;   // the picture that is up

const auto applyWindow = [&platform, &renderer, &appliedPicture](const kirpich::Settings& current) {
    renderer.viewport(kirpich::render::viewportFor(appliedPicture));
    retropp::Window& window = platform.window();
    window.fullscreen(current.fullscreen);
    if (!current.fullscreen) {
        const retropp::PixelSize picture = kirpich::render::windowPictureFor(current, appliedPicture);
        const int scale = retropp::fitWindowScale(picture, platform.usableDisplaySize(),
                                                  current.windowScale);
        window.size(retropp::PixelSize{picture.width * scale, picture.height * scale});
    }
};
const auto applyFill = [&renderer, &appliedPicture](const kirpich::Settings& current) {
    const kirpich::render::DisplayFill fill = kirpich::render::displayFillFor(current, appliedPicture);
    renderer.scaleMode(fill.scale);
    renderer.pixelAspect(fill.aspect);
};
const auto applySettings = [&renderer, applyWindow, applyFill](const kirpich::Settings& current) {
    applyWindow(current);
    applyFill(current);
    renderer.evaluationGrid(kirpich::render::evaluationGridFor(current));
};

applySettings(settings);   // once at launch: the engine config opens square multiples only
```

The size is applied only when windowed, where it is the only thing that can be seen. The window holds its picture exactly: `windowPictureFor(settings, picture)` is 160 × 144 with square pixels and 256 × 144 with wide ones, or the two-player picture's 256 × 144, times `windowScale`, stepped down by the engine's `fitWindowScale` to the largest size that fits the display (`4x` wide is 1024 × 576).

How the picture fills the screen is `displayFillFor(settings, picture)` (`src/render/display_fill.h`), a pure `constexpr` function that returns the renderer's two fill values:

```cpp
struct DisplayFill {
    retropp::ScaleMode   scale  = retropp::ScaleMode::Integer;
    retropp::PixelAspect aspect = retropp::PixelAspect::GameBoy;
};
inline constexpr retropp::PixelAspect kWidePixelAspect{8, 5};

// `picture` defaults to systems::Picture::GAME_BOY in all three; `windowIsScreen` to kWindowIsTheScreen.
constexpr bool               drawsWide(const Settings&, systems::Picture picture, bool windowIsScreen) noexcept;  // WIDE and not aspectLocked
constexpr DisplayFill        displayFillFor(const Settings&, systems::Picture picture, bool windowIsScreen) noexcept;
constexpr retropp::PixelSize windowPictureFor(const Settings&, systems::Picture picture) noexcept;  // 160 × 144 or 256 × 144
```

| Settings | `scale` | `aspect` |
|---|---|---|
| windowed, `SQUARE`, any scaling | `Integer` | `PixelAspect::GameBoy` |
| windowed, `WIDE`, any scaling | `Fractional` | `kWidePixelAspect` (8:5) |
| fullscreen, `INTEGER`, any aspect | `Integer` | `PixelAspect::GameBoy` |
| fullscreen, `FIT`, `SQUARE` | `Fractional` | `PixelAspect::GameBoy` |
| fullscreen, `FIT`, `WIDE` | `Fractional` | `kWidePixelAspect` (8:5) |
| the window is the screen, any stored `fullscreen` | as the fullscreen rows above | |

In the two-player picture every row reads as its `SQUARE` one, whatever the aspect holds.

Where the window is the screen (`kWindowIsTheScreen`, Android), `applyWindow`'s two calls change nothing — the window cannot be sized and never leaves fullscreen — and the fill reads the picture as fullscreen through `fullscreenInForce`, so the stored `fullscreen` setting, which a player there never changes, is not what decides it: the defaults fill the screen at `fit` with the handheld's pixel.

The engine ignores the pixel aspect at whole multiples, so under `Integer` it is set to the Game Boy's own and the state stays definite. A wide window is sized to its picture, so the fractional fit fills it exactly: the height a whole multiple, the width 1.6 times that. On a 1920 × 1080 screen, `integer` draws 1120 × 1008 with bars on all four sides, `fit` with `square` draws 1200 × 1080 with bars of 360 pixels at each side, and `fit` with `wide` fills the whole screen. A 16:10 screen gets bars above and below at `wide`, and an ultrawide one bars at the sides.

The fill reaches the renderer at four points, and is never set per frame:

- **At launch**, through the engine config, which `EngineConfig::setActive` turns into the renderer's defaults, so the first frame is drawn the way the settings ask — and then through the launch call to `applySettings`, which also sizes a wide window:
  ```cpp
  const kirpich::render::DisplayFill startupFill = kirpich::render::displayFillFor(settings);
  // …
  .enhancements = {.windowScale = settings.windowScale,
                   .fullscreen  = settings.fullscreen,
                   .scale       = startupFill.scale,
                   .pixelAspect = startupFill.aspect},
  ```
- **On every change made in the game**, through `applySettings` above: the Display screen's rows, the fullscreen shortcut and the first-launch question's answer all call it.
- **When fullscreen changes outside the game**, below.
- **When the picture changes**, as two-player play starts and ends. The end of the tick sets the new picture and calls `applyWindow`, whose viewport and window size go into force together with the next tick's frame, and the next tick starts by calling `applyFill`, so the old picture's last frame keeps its own fill.

The grid the renderer evaluates on goes the same way, from `evaluationGridFor(settings)` (`src/render/dmg_mode.h`): `retropp::EvaluationGrid::Output` while the DMG look draws its dot grid or its texture — `dmgDrawsInsidePixels(settings)`, at `ALL` or at `CUSTOM` with the grid or the texture part on — and `retropp::EvaluationGrid::Viewport`, the engine's default, otherwise. It reaches the renderer at launch through the engine config and then in `applySettings`, last. Setting it is a plain store, so handing the renderer the value it already holds costs nothing.

```cpp
.evaluationGrid = kirpich::render::evaluationGridFor(settings),   // in the startup EngineConfig, after .enhancements
```

Why the dot grid needs the output grid, and what else that grid changes while it is set, is in [dmg-mode.md](dmg-mode.md#the-evaluation-grid).

## Fullscreen from outside the game

A player can leave fullscreen without the game's involvement. The host listens for the platform's `ENTER_FULLSCREEN` / `LEAVE_FULLSCREEN` reports, adopts the value, puts it into effect with `applySettings(settings)`, and writes it out. The window is sized again as it comes back, because the picture may have changed while it was fullscreen. It listens rather than asking each frame, because the state changes a handful of times in a session.

The fullscreen shortcut (Alt+Enter or Cmd+Enter) sets the same setting. The Display screen reads `settings` every frame, so its `fullscreen` row says what the player is looking at whichever way it changed, with no code of its own for either.

Where the window is the screen it reports itself fullscreen as it opens, so the watch may adopt `true` into the setting; every law already reads the picture as fullscreen there, and nothing changes.
