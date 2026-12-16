# The player profile

The name a player goes by, the icon they draw, the three figures read from their records, and the screens that show and edit them. This page covers the profile and its save document, the figures, the connection menu's `user` group, the Profile screen, the edit profile menu, the name screen and the icon editor, and their pictures.

## Where it lives

| File | Holds |
|---|---|
| `src/state/player_profile.h` / `.cpp` | `PlayerProfile`, `Username`, `ProfileIcon`, and the profile's save document. |
| `src/systems/profile_figures.h` / `.cpp` | `ProfileFigures` and `profileFigures`, the three figures. |
| `src/render/screens/profile/profile_state.h` | `ProfileScreenState`, what the screens are showing, and `EditProfileRow`. A member of `GameContext`, `profileScreen`. |
| `src/render/screens/profile/profile.h` / `.cpp` | The screens' logic: `openProfile`, `profileNaming`, the two handlers, `ProfileWiring`, `installProfileScreens`. |
| `src/render/screens/profile/screen.h` / `.cpp` | `ProfileScreen`, the layers, and `profileScreenShown`. |
| `src/render/screens/profile/mario_face.h` / `.cpp` | `MarioFace`, the picture of a player who has set a username and drawn no icon. |
| `src/render/components/question_mark.h` / `.cpp` | `QuestionMark`, the picture of a player who has set no username. |
| `src/render/components/profile_icon.h` / `.cpp` | `ProfileIcon`, a player's icon at its own size. |
| `src/render/icon_sheet.h` / `.cpp` | `IconSheet` and `uploadIcon`, an icon as an uploaded sheet. |
| `src/render/screens/profile/layout.h` | Every word and position, in viewport pixels, with the checks that keep them apart. |
| `src/render/screens/icon_editor/` | The icon editor: its state (`icon_editor_state.h`), its logic (`icon_editor.{h,cpp}`), its layout, its screen function, and the canvas, sidebar and tool-icon components. |
| `src/render/face_pixels.h` / `.cpp` | `faceFromSheet` and `marioFacePixels`, the face the editor opens on for a player with no icon. |
| `src/render/screens/connect/` | The connection menu, whose `user` group opens the profile ([two-player.md](two-player.md#connecting)). |
| `src/main.cpp` | The load at startup, the icon's upload, the two wirings and their saves, and the screens' frames. |
| `tests/test_player_profile.cpp`, `tests/test_profile_screens.cpp`, `tests/test_icon_editor.cpp`, `tests/test_profile_icon.cpp` | The tests. |

## The profile

```cpp
namespace kirpich {

inline constexpr std::size_t kUsernameLength    = 8;
inline constexpr int         kProfileIconSide   = 16;
inline constexpr std::size_t kProfileIconPixels = 256;   // 16 x 16

using Username    = std::array<char, kUsernameLength>;
using ProfileIcon = std::array<std::uint8_t, kProfileIconPixels>;   // a shade a pixel, 0 to 3

constexpr std::optional<Username> usernameFrom(const Username& written) noexcept;   // nothing when all spaces
std::string_view      usernameText(const Username&) noexcept;   // up to the last character that is not a space
constexpr ProfileIcon blankProfileIcon() noexcept;   // every pixel 3, the lightest shade
inline constexpr std::string_view kUnnamedPlayer = "player";    // stands for a username that is not set

struct PlayerProfile {                               // defaulted ==
    std::optional<Username> name{};                  // nothing: the player has not set one
    bool        iconEdited = false;                  // the player has saved an icon
    ProfileIcon icon       = blankProfileIcon();
};

}
```

A username is eight characters, each a lowercase letter, a digit, a period, a hyphen or a space, padded on the right with spaces. `usernameText` is the name as a screen reads it, and the view it returns points into the name it was given.

**A username that is not set is a state of its own.** `name` is empty until the player writes one, and it is never a name of spaces: `usernameFrom` turns the eight places a player wrote, or a document held, into a username or into nothing. Anything that shows a player asks `name` first and says who they are some other way when it is empty:

```cpp
const std::string_view shown = player.name ? usernameText(*player.name) : kUnnamedPlayer;
```

The icon stores shades, not colors: 0 is the darkest and 3 the lightest, as the tile sheets number theirs, row by row from the top left. Drawn through a palette it takes that palette's four colors, so one icon is at home in every palette. While `iconEdited` is false the icon holds nothing to show.

The profile is not game state and is not on `GameContext`: it outlives a round, a reset and a launch. The host owns one, loads it beside the settings, and hands the screens a pointer to it:

```cpp
kirpich::PlayerProfile profile;
kirpich::loadProfile(saves, profile);   // false when there is nothing saved yet
```

### The save document

`"profile"`, **version 1**, 73 bytes (`kProfileImageBytes`):

| Bytes | Hold |
|---|---|
| 0 | whether the icon has been drawn: written as 1 or 0, and any non-zero byte reads as drawn |
| 1–8 | the username, a character a byte; eight spaces when it is not set |
| 9–72 | the icon, two bits a pixel and four pixels a byte, row by row from the top left; a byte's first pixel is in its low two bits |

```cpp
std::array<std::uint8_t, kProfileImageBytes> encodeProfile(const PlayerProfile&);
bool decodeProfile(std::span<const std::uint8_t> image, PlayerProfile&);   // false, untouched, at any other length
bool saveProfile(const PlayerProfile&, retropp::SaveStore&);               // the atomic write's result
bool loadProfile(retropp::SaveStore&, PlayerProfile&);
```

On the way in an uppercase letter of the username reads as its lowercase, and any other byte outside the name's characters reads as a space, so a damaged name costs its characters and nothing else. Eight spaces read as no username. `loadProfile` sets the store's version to 1 immediately before its read ([settings.md](settings.md#one-version-and-one-migration-chain-per-store-not-per-document)) and returns `false` for an absent document (leaving the defaults), a corrupt one and a wrong length (each logged, the defaults kept, the file left in place).

## The figures

```cpp
namespace kirpich::systems {

struct ProfileFigures {          // defaulted ==
    std::uint32_t score        = 0;
    std::size_t   achievements = 0;
    std::uint32_t playSeconds  = 0;
};
ProfileFigures profileFigures(const StatsState&, const AchievementState&);

}
```

| Figure | Read from |
|---|---|
| `score` | `lifetimeTotals(stats, {}).score`: every game type, heart and two-player rounds included ([statistics.md](statistics.md)) |
| `achievements` | `achievementsUnlocked(achievements)` ([achievements.md](achievements.md)) |
| `playSeconds` | `lifetimeTotals(stats, {}).seconds`: the time played in rounds, pauses left out. It is not the time the program has been open, which is `StatsState::applicationSeconds` |

These are the figures the All Time statistics pages show with both of their filter rows on `all`. None of them is stored: the host calls `profileFigures` for each frame the screens are up.

## The `user` group

The connection menu's third heading, `user`, stands over two rows, `profile` and `settings`. `profile` opens the Profile screen. `settings` is drawn dimmed, as `room` and the two `tournament` rows are, because nothing is behind it yet.

```cpp
// src/render/screens/connect/connect.h
constexpr bool connectMenuRowSelectable(ConnectMenuRow row) noexcept;   // false for a row nothing is behind yet
void returnToConnectMenu(GameContext&, ConnectMenuRow row);             // the menu afresh, the cursor on `row`
```

The menu draws a row `connectMenuRowSelectable` denies dimmed and its walk steps over it, so Down from `game` lands on `profile` in one press and Up goes back.

## The screens

| State | Screen | Presses |
|---|---|---|
| `PROFILE` | the `profile` heading, the icon, the username, the three figures, and `edit profile` | A or Start opens the edit profile menu; B returns to the connection menu, on `profile` |
| `EDIT_PROFILE` | the `edit profile` heading over `username`, `user icon` and `exit` | Up and Down walk the rows, stopping at either end; A or Start on `username` raises the name screen, on `user icon` opens the icon editor, and on `exit` returns to the profile; B returns to the profile from any row |
| `EDIT_PROFILE`, naming | the `username` title over the name's eight places | the name's field takes every press ([below](#the-name-screen)) |
| `ICON_EDITOR` | the icon's canvas beside a sidebar of tools | [below](#the-icon-editor) |

`edit profile` is the Profile screen's one row, so the cursor stands on it and no press moves it. A move cues TINK, a change of screen cues the screen change, and an end stop says nothing.

```cpp
struct ProfileWiring {
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;       // handed the profile after every change to the username
    std::function<void(GameContext&)>         openIconEditor;   // what `user icon` opens
};

void openProfile(GameContext&);                           // the screens' state reset, the cursor shown, PROFILE
bool profileNaming(const GameContext&) noexcept;          // the name screen is up
void installProfileScreens(GameStateDispatcher&, ProfileWiring);
```

`openProfile` cues nothing, because the menu row that calls it already has. The screens write no background map and no object buffer, and need no initializing state. The host installs them over its own profile and store:

```cpp
kirpich::systems::installProfileScreens(
    dispatcher, kirpich::systems::ProfileWiring{
                    .profile = &profile,
                    .save    = [&](const kirpich::PlayerProfile& p) { kirpich::saveProfile(p, saves); },
                    .openIconEditor =
                        [iconEditorWiring](kirpich::systems::GameContext& g) {
                            kirpich::systems::openIconEditor(g, iconEditorWiring);
                        },
                });
```

An unset member of the wiring reads as nothing having happened: with no `profile` the name screen opens empty and finishing it changes nothing, and with no `openIconEditor` the `user icon` row does nothing.

### The name screen

The name screen is a mode of `EDIT_PROFILE`, `ProfileScreenState::naming`. Its one control is a `TextField` of eight places on `kNameWheel`, walked `IN_ORDER` ([input.md](input.md#a-text-field)) — the field and the wheel a saved rotation is named with ([settings.md](settings.md#naming-a-save)). It opens holding the username, the pick on the first place. Each empty place shows an underscore, so all eight places show before anything is written.

| Press | Does |
|---|---|
| Up, Down | turn the character at the place, on the key repeat |
| A | moves to the next place; on the eighth, finishes |
| Start, or Enter on the keyboard | finishes from any place |
| B | moves back; on the first place, backs out |
| typing | lands at the place and moves on. The eighth character does not finish the name |
| Backspace | clears; in an empty field, backs out |
| Escape | backs out from any place |

Finishing makes the eight places the username — or leaves none set, where every place is a space — calls `save`, and returns to the menu with TINK. Backing out changes nothing and returns with the screen-change cue. Either way the cursor is still on `username`.

`profileNaming` is true while the name screen is up in `EDIT_PROFILE`. It is the profile screens' part of `textFieldFocused` ([input.md](input.md#typed-text)), so the keyboard's lettered keys type there rather than act.

### The icon editor

`user icon` opens a 16 × 16 canvas, eight screen pixels to one of the icon's, with a sidebar of five items beside it: the pencil, the eraser, the fill, the palette the canvas is shown under, and the pixel grid. The canvas starts as the player's icon, or as Mario's face for a player who has saved none.

| Press | On the canvas | On the sidebar |
|---|---|---|
| Up, Down, Left, Right | move the cursor a pixel, stopping at the edges | Up and Down walk the items; on the palette, Left and Right step it along the palette walk ([settings.md](settings.md)) |
| A | applies the tool at the cursor; held, at every pixel the cursor moves to | picks the tool, steps the palette on one, or shows or hides the grid |
| B | turns the cursor's shade to the next lighter, and from the lightest to the darkest | gives the focus back to the canvas |
| Select | gives the focus to the sidebar | gives it back |
| Start | opens the menu | opens the menu |

The directions are read on the key repeat. A move, a shade, a tool, a step of the palette and a change of focus cue TINK; a stroke and an end stop say nothing.

| Tool | Does |
|---|---|
| `PENCIL` | the pixel takes the cursor's shade |
| `ERASE` | the pixel takes the lightest shade |
| `FILL` | the pixel, and every pixel of its shade joined to it side to side or top to bottom, takes the cursor's shade; nothing where it already is that shade |

The shade belongs to the cursor, so moving and changing tools leave it alone.

The grid rules a line between each pixel of the canvas and the next. It is no part of the icon, and it is off each time the editor opens.

**The mouse shares the canvas's cursor.** The cursor goes to the pixel under the mouse when that pixel changes, so a mouse lying still leaves the cursor to the pad. A click on the canvas gives it the focus and is A there; dragging draws, with every pixel along the way filled in. A click on a sidebar item is A on that item. The mouse cues nothing.

**A stroke begins only with a press on the canvas.** The A that chose `user icon` and a drag that starts off the canvas are already down when the cursor gets there, and draw nothing.

**Start opens a menu in the canvas's place**, and the editor is left from it. Up and Down walk the rows, A or Start takes one, and B returns to the canvas:

| Row | Does |
|---|---|
| `save` | makes the canvas the player's icon, sets `iconEdited`, and calls the wiring's `save`. The menu stays up |
| `revert` | asks, then puts back the icon last saved, or what the editor opened on. The menu stays up |
| `exit` | returns to the edit profile menu, on `user icon`, asking first while the canvas is not saved |

`iconUnsaved` compares the canvas with what was last saved. It puts the asterisk after the heading, dims `save` and `revert` when it is false, and decides whether `exit` asks. Both questions are the shared yes/no question ([declarative-screens.md](declarative-screens.md#a-question)): `no` and B return to the menu with nothing changed.

```cpp
struct IconEditorWiring {
    PlayerProfile*                                profile = nullptr;
    std::function<void(const PlayerProfile&)>     save;            // once the icon is in the profile
    std::function<std::optional<ProfileIcon>()>   unpaintedIcon;   // the canvas for a player with no saved icon
    const Settings*                               settings = nullptr;
    const CustomPalettes*                         palettes = nullptr;
    std::function<void(const render::ShadeRamp&)> applyPreview;    // the canvas takes these four colors
};

void openIconEditor(GameContext&, const IconEditorWiring&);        // the canvas filled, ICON_EDITOR, the cue
bool iconUnsaved(const IconEditorState&) noexcept;
bool iconMenuRowCanAct(IconMenuRow, const IconEditorState&) noexcept;
void applyIconTool(ProfileIcon&, IconTool, CanvasCell at, std::uint8_t shade);
void installIconEditor(GameStateDispatcher&, IconEditorWiring);
```

The host's `save` writes the document and uploads the icon again, so the Profile screen shows what was just drawn:

```cpp
.save = [&](const kirpich::PlayerProfile& p) {
    kirpich::saveProfile(p, saves);
    kirpich::render::uploadIcon(renderer, ownIcon, p.icon);
},
.unpaintedIcon = kirpich::render::marioFacePixels,
.applyPreview  = [&](const kirpich::render::ShadeRamp& s) {
    kirpich::render::updatePreviewPalette(renderer, tiles, s);
},
```

An unset member reads as nothing there: with no `profile`, `save` does nothing; with no `unpaintedIcon`, or when it answers nothing, the canvas starts blank; with no `settings` it starts under the first palette; with no `palettes` the walk is the built-in palettes alone; with no `applyPreview` the canvas's colors never change.

`applyPreview` is called when the editor opens, with the player's own palette, and at each step after that. It changes the canvas's palette and nothing else: the rest of the screen stays in the player's palette and no setting moves.

`marioFacePixels` reads the face out of the gameplay sheet extracted from the player's cartridge, decoding the file on each call. It answers nothing, and logs a warning, when the file will not read. `faceFromSheet(sheet, objects)` is the part that works on a decoded image.

## The pictures

```cpp
Layers  ProfileScreen(const ProfileScreenState& ui, GameState state, const PlayerProfile& player,
                      const systems::ProfileFigures& figures, const IconSheet& ownIcon, bool blinkOn,
                      const TileAtlas& atlas, std::uint8_t ramp);
bool    profileScreenShown(GameState) noexcept;      // PROFILE and EDIT_PROFILE
Layers  IconEditorScreen(const IconEditorState& ui, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);
bool    iconEditorShown(GameState) noexcept;         // ICON_EDITOR

struct  IconSheet { retropp::AtlasId id{}; bool uploaded = false; };
void    uploadIcon(retropp::Renderer&, IconSheet&, const ProfileIcon&);   // replaces and releases the last one
Sprites ProfileIcon(std::string_view key, int x, int y, const IconSheet& sheet,
                    const TileAtlas& atlas, std::uint8_t ramp);
Sprites MarioFace(int x, int y, const TileAtlas& atlas, std::uint8_t ramp);
```

The profile screens are two layers: the backdrop (`profile-backdrop`, depth 0) and the content (`profile`, depth `kProfileContentZ`, 10), which is the Profile screen, the menu or the name screen by `state` and `ui.naming`. The host draws it whenever `profileScreenShown` holds.

On the Profile screen a label starts at `kLabelX` (16) and its value ends at `kValueEndX` (152) on the same line, the statistics pages' shape. The rows the cursor stands on, `edit profile` and the menu's three, start at `kRowX` (24), a space clear of the cursor as the connect screens' rows are. `all-time`, centered, with the title screen's underline a pixel clear of the letters (`GlyphUnderline`, [declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), stands over the three figures and names what they cover. The score and the count are decimal, and the play time reads as the statistics pages' durations do (`formatDuration`): `5m 03s`, or `1h 02m` from an hour up. A player who has set no username reads `player` there.

The picture at the top is one of three. A player with no username has a question mark, whatever icon they have; one with a username and a saved icon has the icon; one with a username alone has Mario's face.

`ProfileIcon` is one 16 × 16 sprite over the icon's sheet, in the four shades of the palette it is drawn through, the lightest included. It is a shared component, so any screen that shows a player can use it. The host keeps the player's own `IconSheet` equal to the profile: uploaded at startup when an icon is saved, and again at each save.

`MarioFace` is the face two-player play puts in the master's box, placed from the same objects (`kMarioFaceObjects`): two tiles of the gameplay sheet, each beside its mirror image, through the first object palette.

`QuestionMark(keyStem, x, y, atlas, ramp)` is a 16 × 16 picture at the same size, four quarters in the extras sheet (`kQuestionArt`, `src/render/glyph_extras.h`), in the ramp's darkest shade. It is a shared component, so any screen that shows a player can use it.

The icon editor is three layers while drawing, and a fourth with the grid: the backdrop (`icon-editor-backdrop`, depth 0), the canvas (`icon-canvas`, `kCanvasZ`, 5) and the content (`icon-editor`, `kContentZ`, 10), which is the heading, the sidebar and the cursor. The canvas is a `TileLayer` of 256 flat tiles from `TileAtlas::solid`, tile `i` being shade `i`, through `TileAtlas::preview` ([rendering.md](rendering.md#uploading-the-art)).

While the grid is on, `PixelGrid` is a fourth layer (`icon-grid`, `kGridZ`, 6) over the canvas: one tile a pixel of the icon, inked down its right and along its bottom in the canvas palette's far end from that pixel's shade, at `kGridAlpha`, so the lines show on every shade.

One cursor blinks at a time, where the buttons act. The canvas's is two rings inside the pixel: the outer in the shade the cursor carries and the inner in the canvas palette's far end, so it shows on a pixel already that shade. The sidebar's is `SelectionCorners` around its item. The tool in use is in ink and the other two are dim, the grid's icon is in ink while the grid is drawn and dim while it is not, and the palette's name stands under its icon as the Palette screen writes it. Four of the palette icon's dots are the canvas's four colors (`PaletteDots`), so they change as it is stepped, and the pencil's tip and the paint the bucket pours are the shade the cursor carries, in those colors (`ToolPaint`).

The menu (`icon-editor-menu`) and a question (`icon-editor-question`) each take the canvas's place and draw over the backdrop alone.

## Gotchas

- **Ask whether there is a name before reading it.** `PlayerProfile::name` is an optional, and `usernameText` takes the username inside it. A stored or written name goes through `usernameFrom`, so a name of spaces never counts as one.
- **The figures belong to the records.** Erasing the statistics or the achievements from the settings screen changes what the profile shows, and nothing in the profile's document does.
- **What is on the canvas is not the icon until `save`.** It is the screen's own state, so the reset chord and opening the editor again both discard it.
- **The canvas's palette is not the Palette setting.** It starts as the player's and is never written back.
- **Looking at the face does not make it an icon.** A canvas nobody has drawn on equals what the editor opened on, so `save` has nothing to do and `iconEdited` stays false.
- **`naming` means nothing outside `EDIT_PROFILE`.** Ask `profileNaming`, which checks the state too.
- **The document is a fixed length.** A change to its shape needs a new `kProfileSchemaVersion` and a migration from the one before, as the settings' does ([settings.md](settings.md#the-save-document)).

## Where to change things

| To change | Edit |
|---|---|
| What a profile holds | `PlayerProfile`, `encodeProfile` / `decodeProfile` and the schema version in `src/state/player_profile.{h,cpp}` |
| How long a username is | `kUsernameLength` in `src/state/player_profile.h`, which the document's length, the name screen and the layout's checks follow; raise the schema version with it |
| The characters a name takes | `kNameWheel` in `src/systems/text_field.h`, which a rotation's name shares, and `nameCharOf` in `src/state/player_profile.cpp`, which reads a stored one |
| Which figures a profile shows, or where they come from | `profileFigures` in `src/systems/profile_figures.cpp`, and their rows in `src/render/screens/profile/screen.cpp` |
| The words and positions | `src/render/screens/profile/layout.h`; the menu's are in `src/render/screens/connect/layout.h` |
| The rows and what each press does | the dispatch tables in `src/render/screens/profile/profile.cpp` and `src/render/screens/icon_editor/icon_editor.cpp` |
| What a tool does, or which tools there are | `applyIconTool` and `IconTool`; a new tool is also a `SidebarItem`, in the same order, with its art |
| Where the canvas and the sidebar stand, or how big a pixel of the icon is | `src/render/screens/icon_editor/layout.h`, which the mouse is read through too |
| The sidebar's pictures | `kPencilArt`, `kEraserArt`, `kFillArt`, `kPaletteArt`, `kGridArt` in `src/render/glyph_extras.h`; the parts that take a color are `kPaletteDots` and `kPaintSpans` in the editor's `layout.h`, which checks they cover no ink |
| How strong the pixel grid is | `kGridAlpha` in the editor's `layout.h`; its tile is `kGridTileArt` in `src/render/glyph_extras.h` |
| What the editor opens on for a player with no icon | `IconEditorWiring::unpaintedIcon` in `src/main.cpp` |
| Which menu rows are dimmed and stepped over | `connectMenuRowSelectable` in `src/render/screens/connect/connect.h` |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^PlayerProfile\.|^ProfileScreens\.|^IconEditor\.|^ProfileIcon\.|^YesNoQuestion\.'
```

The tests are device-free except the store cases, which write to a temporary directory. `test_player_profile.cpp` pins the document byte by byte and the figures against the statistics and the achievements; `test_profile_screens.cpp` drives the menu's `user` group and the screens with a profile of its own, and reads back what the pictures return. `test_icon_editor.cpp` does the same for the editor, the mouse included, and `test_profile_icon.cpp` covers the flat tiles, the icon's sprite and the face read from a sheet it builds.
