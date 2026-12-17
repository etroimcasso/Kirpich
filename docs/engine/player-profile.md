# The player profile

The name a player goes by, the icon they draw, the three figures read from their records, the screens that show and edit them, and the card another player sees. This page covers the profile and its save document, the figures, the profile as it crosses the link, the connection menu's `user` group, the Profile screen, the edit profile menu, the name screen and the icon editor, their pictures, and the player card.

## Where it lives

| File | Holds |
|---|---|
| `src/state/player_profile.h` / `.cpp` | `PlayerProfile`, `Username`, `ProfileIcon`, `ProfileFigures`, the profile's save document, and `LinkedProfile`, the profile as another copy receives it. |
| `src/systems/profile_figures.h` / `.cpp` | `profileFigures`, which reads the three figures from the records. |
| `src/systems/link_transport.h` / `.cpp` | `ProfileFrame`, `profileFrame` and `linkedProfileOf`, the profile on the wire, and when it crosses ([two-player.md](two-player.md#the-pairing)). |
| `src/state/link_state.h` | `LinkState::opponentProfile` and `opponentIconPending`, the other player's. |
| `src/render/screens/profile/profile_state.h` | `ProfileScreenState`, what the screens are showing, and `EditProfileRow`. A member of `GameContext`, `profileScreen`. |
| `src/render/screens/profile/profile.h` / `.cpp` | The screens' logic: `openProfile`, `profileNaming`, the two handlers, `ProfileWiring`, `installProfileScreens`. |
| `src/render/screens/profile/screen.h` / `.cpp` | `ProfileScreen`, the layers, and `profileScreenShown`. |
| `src/render/components/player_card.h` / `.cpp` | `PlayerCard`, who the other player is, and `PlayerCardLayout`. |
| `src/render/components/box_border.h` / `.cpp` | `BoxBorder`, the outline the card stands in. |
| `src/render/components/role_face.h` / `.cpp` | `RoleFace`, the picture of a player who has set a username and drawn no icon. |
| `src/render/components/question_mark.h` / `.cpp` | `QuestionMark`, the picture of a player who has set no username. |
| `src/render/components/profile_icon.h` / `.cpp` | `ProfileIcon`, a player's icon at its own size. |
| `src/render/icon_sheet.h` / `.cpp` | `IconSheet` and `uploadIcon`, an icon as an uploaded sheet. |
| `src/render/screens/profile/layout.h` | Every word and position, in viewport pixels, with the checks that keep them apart. |
| `src/render/screens/icon_editor/` | The icon editor: its state (`icon_editor_state.h`), its logic (`icon_editor.{h,cpp}`), its layout, its screen function, and the canvas, heading-button, sidebar, tool-icon and controls-page components. |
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
std::optional<Username> usernameFromBytes(std::span<const std::uint8_t, kUsernameLength>) noexcept;
inline constexpr std::string_view kUnnamedPlayer = "player";    // stands for a username that is not set

inline constexpr std::size_t kProfileIconBytes = 64;            // a packed icon
std::array<std::uint8_t, kProfileIconBytes> packIcon(const ProfileIcon&) noexcept;
ProfileIcon unpackIcon(const std::array<std::uint8_t, kProfileIconBytes>&) noexcept;

struct PlayerProfile {                               // defaulted ==
    std::optional<Username> name{};                  // nothing: the player has not set one
    bool        iconEdited = false;                  // the player has saved an icon
    ProfileIcon icon       = blankProfileIcon();
    bool        iconHelpSeen = false;                // the player has closed the icon editor's controls page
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
| 0 | two flags: bit 0, the icon has been drawn; bit 1, the icon editor's controls page has been closed. The other bits are written clear and not read |
| 1–8 | the username, a character a byte; eight spaces when it is not set |
| 9–72 | the icon as `packIcon` packs it: two bits a pixel and four pixels a byte, row by row from the top left; a byte's first pixel is in its low two bits |

```cpp
std::array<std::uint8_t, kProfileImageBytes> encodeProfile(const PlayerProfile&);
bool decodeProfile(std::span<const std::uint8_t> image, PlayerProfile&);   // false, untouched, at any other length
bool saveProfile(const PlayerProfile&, retropp::SaveStore&);               // the atomic write's result
bool loadProfile(retropp::SaveStore&, PlayerProfile&);
```

The username is read through `usernameFromBytes`: an uppercase letter reads as its lowercase, and any other byte outside the name's characters as a space, so a damaged name costs its characters and nothing else. Eight spaces read as no username. `loadProfile` sets the store's version to 1 immediately before its read ([settings.md](settings.md#one-version-and-one-migration-chain-per-store-not-per-document)) and returns `false` for an absent document (leaving the defaults), a corrupt one and a wrong length (each logged, the defaults kept, the file left in place).

## The figures

```cpp
struct ProfileFigures {          // src/state/player_profile.h; defaulted ==
    std::uint32_t score        = 0;
    std::size_t   achievements = 0;
    std::uint32_t playSeconds  = 0;
};

ProfileFigures systems::profileFigures(const StatsState&, const AchievementState&);   // src/systems/profile_figures.h
```

| Figure | Read from |
|---|---|
| `score` | `lifetimeTotals(stats, {}).score`: every game type, heart and two-player rounds included ([statistics.md](statistics.md)) |
| `achievements` | `achievementsUnlocked(achievements)` ([achievements.md](achievements.md)) |
| `playSeconds` | `lifetimeTotals(stats, {}).seconds`: the time played in rounds, pauses left out. It is not the time the program has been open, which is `StatsState::applicationSeconds` |

These are the figures the All Time statistics pages show with both of their filter rows on `all`. None of them is stored: the host calls `profileFigures` for each frame the screens are up, and once each time the profile is sent.

## Across the link

Two copies that pair tell each other who their players are. `LinkedProfile` is the profile as the other copy receives it:

```cpp
struct LinkedProfile {                               // src/state/player_profile.h; defaulted ==
    std::optional<Username> name{};                  // nothing: the player has not set one
    bool                    iconEdited = false;
    ProfileIcon             icon       = blankProfileIcon();
    ProfileFigures          figures{};               // as they stood when the two paired
};
LinkedProfile linkedProfile(const PlayerProfile&, const ProfileFigures&) noexcept;
```

Everything a screen shows of a player crosses, and `iconHelpSeen`, which is the player's own, does not. A username that is not set crosses as one that is not set. It travels as a PROFILE message ([two-player.md](two-player.md#the-messages-and-the-transport)), once each way as the two copies pair: the joiner's behind its hello, the host's the moment it holds the joiner.

The other player's is `LinkState::opponentProfile`. It is empty until their profile arrives and is kept for as long as the two are linked, through a match, a dropped-link notice raised by the other copy's reset, and a reset of this one. The link transport clears it once nobody is on the other end.

An icon has to be a sheet before it can be drawn. A profile that arrives with a drawn one sets `LinkState::opponentIconPending`, and the host uploads it on that tick and clears the flag:

```cpp
if (game.link.opponentIconPending) {
    if (const auto& other = game.link.opponentProfile; other && other->iconEdited) {
        kirpich::render::uploadIcon(renderer, opponentIcon, other->icon);
    }
    game.link.opponentIconPending = false;
}
```

The sheet stays uploaded when they go, and the next player's icon replaces it. Read it only through a profile whose `iconEdited` is set.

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
| `EDIT_PROFILE` | the `edit profile` heading over `username`, `user icon` and `exit`, then `tools` over `reset icon` | Up and Down walk the rows, stopping at either end; A or Start on `username` raises the name screen, on `user icon` opens the icon editor, on `exit` returns to the profile, and on `reset icon` asks and then [resets it](#resetting-the-icon); B returns to the profile from any row |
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

### Resetting the icon

`reset icon` puts the icon back to undrawn: `iconEdited` false and every pixel the lightest shade, saved through `save`. The profile shows Mario's face again and the icon editor opens on it. It asks first, through the shared yes/no question ([declarative-screens.md](declarative-screens.md#a-question)), and with no icon to reset the row is dimmed and is an end stop; `iconCanReset` answers both. The username, and that the controls page has been seen, stay as they are.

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

`user icon` opens a 16 × 16 canvas, eight screen pixels to one of the icon's, with a sidebar of five items beside it: the pencil, the eyedropper, the fill, the palette the canvas is shown under, and the pixel grid. The canvas starts as the player's icon, or as Mario's face for a player who has saved none.

| Press | On the canvas | On the sidebar |
|---|---|---|
| Up, Down, Left, Right | move the cursor a pixel, stopping at the edges | Up and Down walk the items; on the palette, Left and Right step it along the palette walk ([settings.md](settings.md)) |
| A | applies the tool at the cursor; held, at every pixel the cursor moves to | picks the tool and gives the focus back to the canvas, or shows or hides the grid; nothing on the palette |
| B | turns the cursor's shade to the next lighter, and from the lightest to the darkest | gives the focus back to the canvas |
| Select | gives the focus to the sidebar | gives it back |
| Start, or Escape on the keyboard | opens the menu | opens the menu |
| the left and right shoulders on a controller | undo and redo a step | the same |

The directions are read on the key repeat. A move, a shade, a tool, a step of the palette and a change of focus cue TINK; a stroke and an end stop say nothing.

| Tool | Does |
|---|---|
| `PENCIL` | the pixel takes the cursor's shade |
| `DROPPER` | the cursor takes the pixel's shade; the canvas is left alone. Once it is used and let go, the tool in use before it is back (`toolAfterDropper`) |
| `FILL` | the pixel, and every pixel of its shade joined to it side to side or top to bottom, takes the cursor's shade; nothing where it already is that shade |

The shade belongs to the cursor, so moving and changing tools leave it alone. B turns it, and the eyedropper picks it up off the canvas.

The grid rules a line between each pixel of the canvas and the next. It is no part of the icon, and it is off each time the editor opens.

**The focus follows the mouse.** Moving it onto a sidebar item gives the sidebar the focus, with its cursor on that item, and moving it anywhere left of the sidebar gives the canvas the focus, with the cursor on the pixel under it. The sidebar's column belongs to its items from edge to edge (`itemAt`), the palette's part taking in its number, so the item that is marked is the one a click takes. Nothing has to be clicked first, and the cursor shows at once, wherever it was in its blink. Only a move does this, so a mouse lying still leaves both to the pad.

| Mouse | Does |
|---|---|
| left button on the canvas | A there; dragging draws, with every pixel along the way filled in |
| left button on a sidebar item | A on that item |
| left and right buttons on the palette | step it on one, and back one |
| right button anywhere else | the next shade, as B on the canvas |
| left button on the menu button, left of the heading | opens the menu |
| left button on the arrows over the sidebar | undoes a step, and redoes one |

A stroke keeps the focus until the button comes up, so one that runs over the sidebar does not stop. The mouse cues nothing but the menu opening.

The menu button is drawn only while the mouse is over the picture (`IconEditorState::mouseHere`). A mouse that has never moved is reported at the corner, (0, 0), and does not count until it does. The arrows are always drawn, dim with no step that way, so they tell a player on the pad what the shoulders would do.

**A stroke begins only with a press on the canvas.** The A that chose `user icon` and a drag that starts off the canvas are already down when the cursor gets there, and draw nothing.

**Start opens a menu in the canvas's place**, and the editor is left from it. It has three headings, `edit`, `file` and `help`, and opens on the row it was left on. Up and Down walk the rows, A or Start takes one, and B or Escape returns to the canvas. The mouse puts the cursor on the row it moves onto, its left button takes the row under it, and a back arrow standing where the menu button was closes the menu, as the right button does. The arrow is drawn only while the mouse is here (`BackButton`):

| Row | Does |
|---|---|
| `undo` | takes back the last step, and returns to the canvas, which shows it |
| `redo` | puts back the last step undone, and returns to the canvas |
| `save` | makes the canvas the player's icon, sets `iconEdited`, and calls the wiring's `save`. The menu stays up |
| `revert` | asks, then puts back the icon last saved, or what the editor opened on. The menu stays up |
| `exit` | returns to the edit profile menu, on `user icon`, asking first while the canvas is not saved |
| `controls` | shows the controls page; A, B, Start, Escape or either mouse button returns to the menu |

**The controls page** lists what every button does, the shoulders by the names printed on the player's controller. The editor opens on it until the player has closed it once: that first time only A, or the mouse's left button, closes it, onto the canvas, and `iconHelpSeen` is set and the profile saved. `IconEditorState::help` says whether it is up and how it got there, which decides what closes it.

`iconUnsaved` compares the canvas with what was last saved. It puts the asterisk after the heading, dims `save` and `revert` when it is false, and decides whether `exit` asks.

A step is a whole stroke, from the press to the letting go, or a revert; one that changes nothing is not a step. `IconEditorState::history` holds the canvas from before each, `kIconHistoryDepth` (256) at most, the oldest dropped for the newest, and `undone` holds the ones taken back. Drawing after an undo empties `undone`. A save is not a step, so one made before it can still be undone, and the canvas then counts as not saved. `undo` and `redo` are dimmed with no step that way.

Both questions are the shared yes/no question ([declarative-screens.md](declarative-screens.md#a-question)): `no` and B return to the menu with nothing changed.

```cpp
struct IconEditorWiring {
    PlayerProfile*                                profile = nullptr;
    std::function<void(const PlayerProfile&)>     save;            // handed the profile after every change to it
    std::function<std::optional<ProfileIcon>()>   unpaintedIcon;   // the canvas for a player with no saved icon
    const Settings*                               settings = nullptr;
    const CustomPalettes*                         palettes = nullptr;
    std::function<void(const render::ShadeRamp&)> applyPreview;    // the canvas takes these four colors
};

void openIconEditor(GameContext&, const IconEditorWiring&);        // the canvas filled, ICON_EDITOR, the cue
bool iconUnsaved(const IconEditorState&) noexcept;
bool iconMenuRowCanAct(IconMenuRow, const IconEditorState&) noexcept;
void applyIconTool(ProfileIcon&, IconTool, CanvasCell at, std::uint8_t& shade);   // the eyedropper writes `shade`
void installIconEditor(GameStateDispatcher&, IconEditorWiring);
```

The host's `save` writes the document and uploads the icon again once there is one, so the Profile screen shows what was just drawn:

```cpp
.save = [&](const kirpich::PlayerProfile& p) {
    kirpich::saveProfile(p, saves);
    if (p.iconEdited) kirpich::render::uploadIcon(renderer, ownIcon, p.icon);
},
.unpaintedIcon = kirpich::render::marioFacePixels,
.applyPreview  = [&](const kirpich::render::ShadeRamp& s) {
    kirpich::render::updatePreviewPalette(renderer, tiles, s);
},
```

An unset member reads as nothing there: with no `profile`, `save` does nothing; with no `unpaintedIcon`, or when it answers nothing, the canvas starts blank; with no `settings` it starts under the first palette; with no `palettes` the walk is the built-in palettes alone; with no `applyPreview` the canvas's colors never change.

`applyPreview` is called when the editor opens, with the player's own palette, and at each step after that. It changes the canvas's palette and nothing else: the rest of the screen stays in the player's palette and no setting moves.

While the DMG look draws its tint the palette is held, as the Palette screen's is ([dmg-mode.md](dmg-mode.md#the-palette-lock)): the canvas opens in the handheld's green, nothing steps it, its icon is dim, and `dmg` stands where its number does, in ink because the green's light shade barely shows against it. `IconEditorState::paletteHeld` is read from `paletteLocked` when the editor opens.

`marioFacePixels` reads the face out of the gameplay sheet extracted from the player's cartridge, decoding the file on each call. It answers nothing, and logs a warning, when the file will not read. `faceFromSheet(sheet, objects)` is the part that works on a decoded image.

## The pictures

```cpp
Layers  ProfileScreen(const ProfileScreenState& ui, GameState state, const PlayerProfile& player,
                      const ProfileFigures& figures, const IconSheet& ownIcon, bool blinkOn,
                      const TileAtlas& atlas, std::uint8_t ramp);
bool    profileScreenShown(GameState) noexcept;      // PROFILE and EDIT_PROFILE
Layers  IconEditorScreen(const IconEditorState& ui, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp,
                         retropp::ControllerType padFamily);   // whose shoulders the controls page names
bool    iconEditorShown(GameState) noexcept;         // ICON_EDITOR

struct  IconSheet { retropp::AtlasId id{}; bool uploaded = false; };
void    uploadIcon(retropp::Renderer&, IconSheet&, const ProfileIcon&);   // replaces and releases the last one
Sprites ProfileIcon(std::string_view key, int x, int y, const IconSheet& sheet,
                    const TileAtlas& atlas, std::uint8_t ramp);
Sprites RoleFace(std::string_view keyStem, SerialRole role, int x, int y,
                 const TileAtlas& atlas, std::uint8_t ramp);
```

The profile screens are two layers: the backdrop (`profile-backdrop`, depth 0) and the content (`profile`, depth `kProfileContentZ`, 10), which is the Profile screen, the menu or the name screen by `state` and `ui.naming`. The host draws it whenever `profileScreenShown` holds.

On the Profile screen a label starts at `kLabelX` (16) and its value ends at `kValueEndX` (152) on the same line, the statistics pages' shape. The rows the cursor stands on, `edit profile` and the menu's three, start at `kRowX` (24), a space clear of the cursor as the connect screens' rows are. `all-time`, centered, with the title screen's underline a pixel clear of the letters (`GlyphUnderline`, [declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), stands over the three figures and names what they cover. The score and the count are decimal, and the play time reads as the statistics pages' durations do (`formatDuration`): `5m 03s`, or `1h 02m` from an hour up. A player who has set no username reads `player` there.

The picture at the top is one of three. A player with no username has a question mark, whatever icon they have; one with a username and a saved icon has the icon; one with a username alone has Mario's face.

`ProfileIcon` is one 16 × 16 sprite over the icon's sheet, in the four shades of the palette it is drawn through, the lightest included. It is a shared component, so any screen that shows a player can use it. The host keeps the player's own `IconSheet` equal to the profile: uploaded at startup when an icon is saved, and again at each save.

`RoleFace` is the face two-player play puts in a player's box, Mario's for `MASTER` and Luigi's for `SLAVE`, placed from the same objects (`kMarioFaceObjects`, `kLuigiFaceObjects`): two tiles of the gameplay sheet, each beside its mirror image, through the first object palette. The Profile screen draws Mario's.

`QuestionMark(keyStem, x, y, atlas, ramp)` is a 16 × 16 picture at the same size, four quarters in the extras sheet (`kQuestionArt`, `src/render/glyph_extras.h`), in the ramp's darkest shade. It is a shared component, so any screen that shows a player can use it.

The icon editor is three layers while drawing, and a fourth with the grid: the backdrop (`icon-editor-backdrop`, depth 0), the canvas (`icon-canvas`, `kCanvasZ`, 5) and the content (`icon-editor`, `kContentZ`, 10), which is the heading and its buttons (`HeaderButtons`), the sidebar and the cursor. The canvas is a `TileLayer` of 256 flat tiles from `TileAtlas::solid`, tile `i` being shade `i`, through `TileAtlas::preview` ([rendering.md](rendering.md#uploading-the-art)).

While the grid is on, `PixelGrid` is a fourth layer (`icon-grid`, `kGridZ`, 6) over the canvas: one tile a pixel of the icon, inked down its right and along its bottom in the canvas palette's far end from that pixel's shade, at `kGridAlpha`, so the lines show on every shade.

One cursor blinks at a time, where the buttons act. The canvas's is two rings inside the pixel: the outer in the shade the cursor carries and the inner in the canvas palette's far end, so it shows on a pixel already that shade. The sidebar's is `SelectionCorners` around its item. The title screen's underline, an icon wide at `kDividerY`, sets the three tools apart from the palette and the grid. The tool in use is in ink and the other two are dim, the grid's icon is in ink while the grid is drawn and dim while it is not, and the palette's name stands under its icon as the Palette screen writes it. Four of the palette icon's dots are the canvas's four colors (`PaletteDots`), so they change as it is stepped, and the pencil's tip, what the dropper holds and the paint the bucket pours are the shade the cursor carries, in those colors (`ToolPaint`).

The menu (`icon-editor-menu`), a question (`icon-editor-question`) and the controls page (`icon-editor-help`) each take the canvas's place and draw over the backdrop alone.

### The player card

`PlayerCard` is who the other player is, as the connect screens' three notices show them ([two-player.md](two-player.md#the-pictures)): their picture, and two rows beside it, the name and the all-time score.

```cpp
struct PlayerCardLayout {              // viewport pixels
    int iconX, iconY;                  // the picture's top-left corner
    int textX, nameY, scoreY;          // where both rows start, and their lines
    int valueEndX;                     // where the score's last digit ends
};
Sprites PlayerCard(std::string_view keyStem, const LinkedProfile& profile, SerialRole role,
                   const IconSheet& sheet, const PlayerCardLayout& at,
                   const TileAtlas& atlas, std::uint8_t ramp);
Regions BoxBorder(std::string_view keyStem, float x, float y, float w, float h,
                  float thickness, retropp::Rgba8 color);
```

| The player has | Picture | Name |
|---|---|---|
| no username, whatever icon they have drawn | `QuestionMark`, keyed `<keyStem>-unnamed` | `player` |
| a username and a drawn icon | `ProfileIcon` from `sheet`, keyed `<keyStem>-icon` | the username |
| a username alone | `RoleFace` for `role`, keyed `<keyStem>-face` | the username |

The card is sprites alone. A screen places it with a layout of its own and puts a `BoxBorder` around it in the layer's regions:

```cpp
SpriteLayer("connect", kConnectContentZ,
            {PlayerCard("connect-card", *other, SerialRole::MASTER, otherIcon, kCardLayout, atlas, ramp)},
            LayerOptions{.regions = BoxBorder("connect-card", kCardX, kCardY, kCardWidth, kCardHeight,
                                              kCardBorder, shadesOf(atlas, ramp)[0])});
```

`score` is one word in both places that write it: the Profile screen's row reads the card's `kScoreWord`. A ten-digit score, the longest there is, clears the label in the connect screens' layout, which checks it.

## Gotchas

- **Ask whether there is a name before reading it.** `PlayerProfile::name` is an optional, and `usernameText` takes the username inside it. A stored or written name goes through `usernameFrom`, so a name of spaces never counts as one.
- **The figures belong to the records.** Erasing the statistics or the achievements from the settings screen changes what the profile shows, and nothing in the profile's document does.
- **The figures on a card are the pairing's.** They are sent once, so a match that raises the other player's score does not move them until the two pair again.
- **What is on the canvas is not the icon until `save`.** It is the screen's own state, so the reset chord and opening the editor again both discard it.
- **The canvas's palette is not the Palette setting.** It starts as the player's and is never written back.
- **Looking at the face does not make it an icon.** A canvas nobody has drawn on equals what the editor opened on, so `save` has nothing to do and `iconEdited` stays false.
- **`naming` means nothing outside `EDIT_PROFILE`.** Ask `profileNaming`, which checks the state too.
- **The document is a fixed length.** A change to its shape needs a new `kProfileSchemaVersion` and a migration from the one before, as the settings' does ([settings.md](settings.md#the-save-document)).

## Where to change things

| To change | Edit |
|---|---|
| What a profile holds | `PlayerProfile`, `encodeProfile` / `decodeProfile` and the schema version in `src/state/player_profile.{h,cpp}` |
| What crosses to the other player | `LinkedProfile` and `linkedProfile` in the same files, and `ProfileFrame` in `src/systems/link_transport.{h,cpp}` with `kLinkWireVersion`, raised |
| What a player card shows | `PlayerCard` in `src/render/components/player_card.cpp`; where it stands, `kCardLayout` in `src/render/screens/connect/layout.h` |
| How long a username is | `kUsernameLength` in `src/state/player_profile.h`, which the document's length, the wire's frame, the name screen and the layouts' checks follow; raise the schema version and `kLinkWireVersion` with it |
| The characters a name takes | `kNameWheel` in `src/systems/text_field.h`, which a rotation's name shares, and `nameCharOf` in `src/state/player_profile.cpp`, which reads a stored one |
| Which figures a profile shows, or where they come from | `profileFigures` in `src/systems/profile_figures.cpp`, and their rows in `src/render/screens/profile/screen.cpp` |
| The words and positions | `src/render/screens/profile/layout.h`; the menu's are in `src/render/screens/connect/layout.h` |
| The rows and what each press does | the dispatch tables in `src/render/screens/profile/profile.cpp` and `src/render/screens/icon_editor/icon_editor.cpp` |
| What a tool does, or which tools there are | `applyIconTool` and `IconTool`; a new tool is also a `SidebarItem`, in the same order, with its art |
| Where the canvas and the sidebar stand, or how big a pixel of the icon is | `src/render/screens/icon_editor/layout.h`, which the mouse is read through too |
| What the controls page says | `kHelpRows` in the editor's `layout.h`, which checks that each row fits |
| The sidebar's pictures | `kPencilArt`, `kDropperArt`, `kFillArt`, `kPaletteArt`, `kGridArt` in `src/render/glyph_extras.h`; the parts that take a color are `kPaletteDots` and `kPaintSpans` in the editor's `layout.h`, which checks they cover no ink |
| How many steps can be undone | `kIconHistoryDepth` in the editor's `icon_editor_state.h`; each step kept is 256 bytes |
| How strong the pixel grid is | `kGridAlpha` in the editor's `layout.h`; its tile is `kGridTileArt` in `src/render/glyph_extras.h` |
| What the editor opens on for a player with no icon | `IconEditorWiring::unpaintedIcon` in `src/main.cpp` |
| Which menu rows are dimmed and stepped over | `connectMenuRowSelectable` in `src/render/screens/connect/connect.h` |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^PlayerProfile\.|^ProfileScreens\.|^IconEditor\.|^ProfileIcon\.|^YesNoQuestion\.|^PlayerCard\.'
```

The tests are device-free except the store cases, which write to a temporary directory. `test_player_profile.cpp` pins the document byte by byte, the packed icon, the profile as it is sent, and the figures against the statistics and the achievements; `test_player_card.cpp` covers the card, its border and the two faces, and `test_link_transport.cpp` the profiles crossing; `test_profile_screens.cpp` drives the menu's `user` group and the screens with a profile of its own, and reads back what the pictures return. `test_icon_editor.cpp` does the same for the editor, the mouse included, and `test_profile_icon.cpp` covers the flat tiles, the icon's sprite and the face read from a sheet it builds.
