# The player profile

The name a player goes by, the icon they draw, the three figures read from their records, and the screens that show and edit them. This page covers the profile and its save document, the figures, the connection menu's `user` group, the Profile screen, the edit profile menu and the name screen, and their pictures.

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
| `src/render/screens/profile/layout.h` | Every word and position, in viewport pixels, with the checks that keep them apart. |
| `src/render/screens/connect/` | The connection menu, whose `user` group opens the profile ([two-player.md](two-player.md#connecting)). |
| `src/main.cpp` | The load at startup, the wiring and its save, and the screens' frame. |
| `tests/test_player_profile.cpp`, `tests/test_profile_screens.cpp` | The tests. |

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
    bool        iconEdited = false;                  // the player has drawn the icon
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
| `EDIT_PROFILE` | the `edit profile` heading over `username`, `user icon` and `exit` | Up and Down walk the rows, stopping at either end; A or Start on `username` raises the name screen, and on `exit` returns to the profile; `user icon` takes no press; B returns to the profile from any row |
| `EDIT_PROFILE`, naming | the `username` title over the name's eight places | the name's field takes every press ([below](#the-name-screen)) |

`edit profile` is the Profile screen's one row, so the cursor stands on it and no press moves it. A move cues TINK, a change of screen cues the screen change, and an end stop says nothing.

```cpp
struct ProfileWiring {
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;       // handed the profile after every change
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
                });
```

An unset member of the wiring reads as nothing having happened: with no `profile` the name screen opens empty, and finishing it changes nothing.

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

## The pictures

```cpp
Layers  ProfileScreen(const ProfileScreenState& ui, GameState state, const PlayerProfile& player,
                      const systems::ProfileFigures& figures, bool blinkOn,
                      const TileAtlas& atlas, std::uint8_t ramp);
bool    profileScreenShown(GameState) noexcept;      // PROFILE and EDIT_PROFILE
Sprites MarioFace(int x, int y, const TileAtlas& atlas, std::uint8_t ramp);
```

Two layers: the backdrop (`profile-backdrop`, depth 0) and the content (`profile`, depth `kProfileContentZ`, 10), which is the Profile screen, the menu or the name screen by `state` and `ui.naming`. The host draws it whenever `profileScreenShown` holds.

On the Profile screen a label starts at `kLabelX` (16) and its value ends at `kValueEndX` (152) on the same line, the statistics pages' shape. The rows the cursor stands on, `edit profile` and the menu's three, start at `kRowX` (24), a space clear of the cursor as the connect screens' rows are. `all-time`, centered, with the title screen's underline a pixel clear of the letters (`GlyphUnderline`, [declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), stands over the three figures and names what they cover. The score and the count are decimal, and the play time reads as the statistics pages' durations do (`formatDuration`): `5m 03s`, or `1h 02m` from an hour up. A player who has set no username reads `player` there and has a question mark for a picture; one who has set a username has Mario's face.

`MarioFace` is the face two-player play puts in the master's box, placed from the same objects (`kMarioFaceObjects`): two tiles of the gameplay sheet, each beside its mirror image, through the first object palette.

`QuestionMark(keyStem, x, y, atlas, ramp)` is a 16 × 16 picture at the same size, four quarters in the extras sheet (`kQuestionArt`, `src/render/glyph_extras.h`), in the ramp's darkest shade. It is a shared component, so any screen that shows a player can use it.

## Gotchas

- **Ask whether there is a name before reading it.** `PlayerProfile::name` is an optional, and `usernameText` takes the username inside it. A stored or written name goes through `usernameFrom`, so a name of spaces never counts as one.
- **The figures belong to the records.** Erasing the statistics or the achievements from the settings screen changes what the profile shows, and nothing in the profile's document does.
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
| The rows and what each press does | the dispatch tables in `src/render/screens/profile/profile.cpp` |
| Which menu rows are dimmed and stepped over | `connectMenuRowSelectable` in `src/render/screens/connect/connect.h` |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^PlayerProfile\.|^ProfileScreens\.'
```

The tests are device-free except the store cases, which write to a temporary directory. `test_player_profile.cpp` pins the document byte by byte and the figures against the statistics and the achievements; `test_profile_screens.cpp` drives the menu's `user` group and the screens with a profile of its own, and reads back what the pictures return.
