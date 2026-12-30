# The player profile

The name a player goes by, the icon they draw or choose, the figures read from their records, the screens that show and edit them, and the card another player sees. This page covers the profile and its save document, the figures, the profile as it crosses the link and the setting that hides its one-player figures, the connection menu's `user` group, the Profile screen and its three pages, another player's profile opened from a room's Room menu, the edit profile menu, the notice that a username is required, the name screen, the icon library with its sets screen, its paged grids and the icons a player keeps, the icon editor and the icon as a PNG file it imports and exports, their pictures, the player card, and the name and the icon on the two-player screens.

## Where it lives

| File | Holds |
|---|---|
| `src/state/player_profile.h` / `.cpp` | `PlayerProfile`, `Username`, `ProfileIcon`, `ProfileFigures`, the profile's save document, and `LinkedProfile`, the profile as another copy receives it. |
| `src/state/custom_icons.h` / `.cpp` | `CustomIcons`, the icons a player keeps, and their save document ([below](#the-custom-library)). |
| `src/systems/profile_figures.h` / `.cpp` | `profileFigures`, which reads the figures from the records. |
| `src/systems/link_transport.h` / `.cpp` | `ProfileFrame`, `profileFrame` and `linkedProfileOf`, the profile on the wire, and when it crosses ([two-player.md](two-player.md#the-pairing)). |
| `src/state/link_state.h` | `LinkState::opponentProfile` and `opponentIconPending`, the other player's. |
| `src/render/screens/profile/profile_state.h` | `ProfileScreenState`, what the screens are showing, `viewingSeat` among it; `EditProfileRow`, `ProfilePage`, `ProfilePagePlace`, `profilePagePlace` and `profilePageAt`. A member of `GameContext`, `profileScreen`. |
| `src/render/screens/profile/profile.h` / `.cpp` | The screens' logic: `openProfile`, `openProfileOf`, `openUsernameRequired`, `profileNaming`, the three handlers, `ProfileWiring`, `installProfileScreens`. |
| `src/render/screens/profile/screen.h` / `.cpp` | `ProfileScreen`, the layers, `ProfileSubject` with `ownProfileSubject` and `subjectOf`, and `profileScreenShown`. |
| `src/render/components/player_card.h` / `.cpp` | `PlayerCard`, who the other player is, `PlayerCardLayout`, and `wonLostText`. |
| `src/render/components/box_border.h` / `.cpp` | `BoxBorder`, the outline the card stands in. |
| `src/render/components/role_face.h` / `.cpp` | `RoleFace`, the picture of a player who has set a username and has no icon of their own. |
| `src/render/components/question_mark.h` / `.cpp` | `QuestionMark`, the picture of a player who has set no username. |
| `src/render/components/profile_icon.h` / `.cpp` | `ProfileIcon`, a player's icon at its own size. |
| `src/render/components/notice_lines.h` / `.cpp` | `NoticeLines`, the centered lines the notice is written in ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)). |
| `src/render/icon_sheet.h` / `.cpp` | `IconSheet` and `uploadIcon`, an icon as an uploaded sheet. |
| `src/render/icon_library.h` / `.cpp` | `IconLibrary`, `libraryIcons` and `loadIconLibrary`, the built-in icons a player can take and their sheets; `syncCustomIconSheets`, the kept icons' sheets. |
| `src/systems/two_player_names.h` / `.cpp`, `src/render/two_player_names.h` / `.cpp` | The username and the icon on the two-player screens ([below](#on-the-two-player-screens)). |
| `src/render/screens/profile/layout.h` | Every word and position, in viewport pixels, with the checks that keep them apart. |
| `src/render/screens/icon_editor/` | The icon editor: its state (`icon_editor_state.h`), its logic (`icon_editor.{h,cpp}`), its layout, its screen function, and the canvas, heading-button, sidebar, tool-icon and controls-page components. |
| `src/assets/icon_file.h` / `.cpp` | The icon as a 16 × 16 PNG: `iconPng`, `iconFromPng`, `withPngSuffix`, `writeIconFile` and `readIconFile` ([below](#import-and-export)). |
| `src/assets/file_dialog.h` / `.cpp` | `FileDialog`, the platform's file dialog, opened and then polled ([assets.md](assets.md#the-dialog)). |
| `src/render/components/warning_notice.h` / `.cpp` | `WarningNotice`, the warning icon and the lines beside it, which the import notice draws ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)). |
| `src/render/screens/icon_library/` | The icon library's screen: its state (`icon_library_state.h`), its logic (`icon_library.{h,cpp}`), its layout and its screen function. |
| `src/render/face_pixels.h` / `.cpp` | `gameplaySheet`, the extracted art decoded; `faceFromSheet`, a face out of it; and `marioFacePixels`, the face the editor opens on for a player with no icon. |
| `src/render/shoulders_pixels.h` / `.cpp` | `shouldersFromFace` and `shouldersFromSheet`, the shoulders the big winner wears under a player's icon in each pose, made from a face, and the art drawn over it ([below](#the-winners-shoulders)). |
| `src/render/sheet_tile.h` / `.cpp` | `linkCableTile`, one tile read off the link-cable sheet, and `linkCableSheet`, that sheet decoded. |
| `src/render/raised_hand_pixels.h` / `.cpp` | `raisedHandFromTile` and `raisedHandFromSheet`, the hand the big Mario raises beside a player's icon, made from the hand's tile, and the art drawn over it ([below](#the-winners-raised-hands)). |
| `src/render/raised_arm_pixels.h` / `.cpp` | `raisedArmFromTile` and `raisedArmFromSheet`, the lower part of the arm the big Luigi raises beside a player's icon, made from the head's lower tile, and the mask of its pixels ([below](#luigis-raised-arms)). |
| `src/assets/winner_pictures.h` / `.cpp` | `ensureWinnerPicturesPresent`, which saves the three shoulders pictures, the raised hand and the raised arm beside the extracted art when any is missing, and `winnerPicturePng`. |
| `src/render/screens/connect/` | The connection menu, whose `user` group opens the profile ([two-player.md](two-player.md#connecting)). |
| `src/systems/title_screens.h` / `.cpp` | Two-player Start, and `UsernameSetQuery`, which it asks first ([menu-screens.md](menu-screens.md#title-and-copyright-screens)). |
| `src/main.cpp` | The loads at startup, the icon's upload, the library's load and the kept icons' sheets, the three wirings and their saves, the icon editor's file dialog, the title screen's query, the profile handed to two-player play, and the screens' frames. |
| `tests/test_player_profile.cpp`, `tests/test_custom_icons.cpp`, `tests/test_profile_screens.cpp`, `tests/test_icon_editor.cpp`, `tests/test_icon_file.cpp`, `tests/test_icon_library.cpp`, `tests/test_profile_icon.cpp`, `tests/test_player_card.cpp`, `tests/test_two_player_names.cpp`, `tests/test_winner_shoulders.cpp`, `tests/test_winner_hands.cpp`, `tests/test_winner_arms.cpp`, `tests/test_title_screens.cpp` | The tests. |

## The profile

```cpp
namespace kirpich {

inline constexpr std::size_t kUsernameLength    = 8;
inline constexpr int         kProfileIconSide   = 16;
inline constexpr std::size_t kProfileIconPixels = 256;   // 16 x 16

inline constexpr std::uint8_t kLightestShade    = 3;
inline constexpr std::uint8_t kTransparentPixel = 4;   // one past the lightest shade

using Username    = std::array<char, kUsernameLength>;
using ProfileIcon = std::array<std::uint8_t, kProfileIconPixels>;   // a shade a pixel, 0 to 3, or kTransparentPixel

constexpr std::optional<Username> usernameFrom(const Username& written) noexcept;   // nothing when all spaces
std::string_view      usernameText(const Username&) noexcept;   // up to the last character that is not a space
constexpr ProfileIcon blankProfileIcon() noexcept;   // every pixel transparent
std::optional<Username> usernameFromBytes(std::span<const std::uint8_t, kUsernameLength>) noexcept;
inline constexpr std::string_view kUnnamedPlayer = "player";    // stands for a username that is not set

inline constexpr std::size_t kProfileIconShadeBytes       = 64;  // the shades, two bits a pixel
inline constexpr std::size_t kProfileIconTransparentBytes = 32;  // the transparent pixels, a bit each
inline constexpr std::size_t kProfileIconBytes            = 96;  // a packed icon: the two, in that order
std::array<std::uint8_t, kProfileIconBytes> packIcon(const ProfileIcon&) noexcept;
ProfileIcon unpackIcon(const std::array<std::uint8_t, kProfileIconBytes>&) noexcept;

struct PlayerProfile {                               // defaulted ==
    std::optional<Username> name{};                  // nothing: the player has not set one
    bool        iconEdited = false;                  // the player has an icon of their own, drawn or from the library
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

The icon stores shades, not colors: 0 is the darkest and 3 the lightest, as the tile sheets number theirs, row by row from the top left. Drawn through a palette it takes that palette's four colors, so one icon is at home in every palette. A pixel can also be transparent, `kTransparentPixel`: whatever the icon is drawn over shows through it. A blank icon is transparent all over, so nothing drawn on it covers anything. While `iconEdited` is false the icon holds nothing to show.

The profile is not game state and is not on `GameContext`: it outlives a round, a reset and a launch. The host owns one, loads it beside the settings, and hands the screens a pointer to it:

```cpp
kirpich::PlayerProfile profile;
kirpich::loadProfile(saves, profile);   // false when there is nothing saved yet
```

### The save document

`"profile"`, **version 2**, 105 bytes (`kProfileImageBytes`):

| Bytes | Hold |
|---|---|
| 0 | two flags: bit 0, `iconEdited`; bit 1, the icon editor's controls page has been closed. The other bits are written clear and not read |
| 1–8 | the username, a character a byte; eight spaces when it is not set |
| 9–72 | the icon's shades as `packIcon` packs them: two bits a pixel and four pixels a byte, row by row from the top left; a byte's first pixel is in its low two bits, and a transparent pixel's two bits are clear |
| 73–104 | the icon's transparent pixels: a bit a pixel and eight pixels a byte in the same order, a byte's first pixel in its low bit, set for a transparent pixel |

```cpp
std::array<std::uint8_t, kProfileImageBytes> encodeProfile(const PlayerProfile&);
bool decodeProfile(std::span<const std::uint8_t> image, PlayerProfile&);   // false, untouched, at any other length
bool saveProfile(const PlayerProfile&, retropp::SaveStore&);               // the atomic write's result
bool loadProfile(retropp::SaveStore&, PlayerProfile&);
std::vector<std::byte> migrateProfileV1ToV2(std::vector<std::byte> payload);
```

`packIcon` writes a pixel past the lightest shade as transparent, so one that holds anything else reads back as `kTransparentPixel`.

The username is read through `usernameFromBytes`: an uppercase letter reads as its lowercase, and any other byte outside the name's characters as a space, so a damaged name costs its characters and nothing else. Eight spaces read as no username. `loadProfile` sets the store's version to 2 and registers `migrateProfileV1ToV2` immediately before its read ([settings.md](settings.md#one-version-and-one-migration-chain-per-store-not-per-document)), and returns `false` for an absent document (leaving the defaults), a corrupt one and a wrong length (each logged, the defaults kept, the file left in place).

**A version 1 document** is 73 bytes: the same flags and name, and the shades alone. Loading one raises it to version 2. An icon of the player's own keeps every pixel it had and has none transparent, so it looks as it did. An icon that is not the player's own was never shown, so it becomes the blank one, and the editor opens on a transparent canvas. The step passes a payload of any other length through untouched, for the decoder to refuse.

## The figures

```cpp
struct ProfileFigures {          // src/state/player_profile.h; defaulted ==
    std::uint32_t score        = 0;
    std::size_t   achievements = 0;
    std::uint32_t playSeconds  = 0;

    std::uint32_t onePlayerRounds   = 0;
    std::uint32_t onePlayerScore    = 0;
    std::uint32_t onePlayerLines    = 0;
    std::uint32_t onePlayerTetrises = 0;

    std::uint32_t matches         = 0;
    std::uint32_t matchesWon      = 0;
    std::uint32_t matchesLost     = 0;
    std::uint32_t twoPlayerRounds = 0;
};

ProfileFigures systems::profileFigures(const StatsState&, const AchievementState&);   // src/systems/profile_figures.h
```

| Figure | Read from | Shown on |
|---|---|---|
| `score` | `lifetimeTotals(stats, {}).score`: every game type, heart and two-player rounds included ([statistics.md](statistics.md)) | All-Time, and the card |
| `achievements` | `achievementsUnlocked(achievements)` ([achievements.md](achievements.md)) | All-Time |
| `playSeconds` | `lifetimeTotals(stats, {}).seconds`: the time played in rounds, pauses left out. It is not the time the program has been open, which is `StatsState::applicationSeconds` | All-Time |
| `onePlayerRounds`, `onePlayerScore`, `onePlayerLines`, `onePlayerTetrises` | `rounds`, `score`, `lines` and `tetrises` of `lifetimeTotals(stats, {.players = StatPlayers::ONE, .heart = StatScope::ALL})`: the three game types, heart and not | Single Player |
| `matches`, `matchesWon`, `matchesLost` | `match.matches`, `match.matchesWon` and `match.matchesLost` of `twoPlayerTotals(stats, TwoPlayerSelection{})`: every two-player table | Multiplayer; the won and the lost are the won-lost record on All-Time and on the card |
| `twoPlayerRounds` | `play.rounds` of the same fold | Multiplayer |

The All-Time three are what the All Time statistics pages show with both of their filter rows on `all`. None of the figures is stored: the host calls `profileFigures` for each frame the screens are up, and once each time the profile is sent.

## Across the link

Two copies that pair tell each other who their players are. `LinkedProfile` is the profile as the other copy receives it:

```cpp
struct LinkedProfile {                               // src/state/player_profile.h; defaulted ==
    std::optional<Username> name{};                  // nothing: the player has not set one
    bool                    iconEdited = false;
    ProfileIcon             icon       = blankProfileIcon();
    ProfileFigures          figures{};               // as they stood when the two paired
    bool                    singlePlayerShown = true; // false: the one-player figures are hidden, and cross as zeros
};
LinkedProfile linkedProfile(const PlayerProfile&, const ProfileFigures&, bool showSinglePlayer) noexcept;
```

Everything a screen shows of a player crosses, and `iconHelpSeen`, which is the player's own, does not. A username that is not set crosses as one that is not set. It travels as a PROFILE message ([two-player.md](two-player.md#the-messages-and-the-transport)), once each way as the two copies pair: the joiner's behind its hello, the host's the moment it holds the joiner.

### Hiding the one-player figures

A player can keep their one-player figures from other players with **Hide My 1P Stats** on the edit profile menu ([below](#the-screens)), `Settings::hideSinglePlayerStats`, off by default ([settings.md](settings.md#the-save-document)). The host passes the setting's opposite to `linkedProfile` each time the profile is sent:

```cpp
kirpich::linkedProfile(profile, kirpich::systems::profileFigures(game.stats, game.achievements),
                       !settings.hideSinglePlayerStats);
```

With `showSinglePlayer` false the four one-player figures are zeros and `singlePlayerShown` is false; every other figure crosses as it is. The other copy then has no Single Player page to show for them (`subjectOf`, [below](#the-pictures)). The setting changes nothing on the player's own screens, which show every page.

The other player's is `LinkState::opponentProfile`. It is empty until their profile arrives and is kept for as long as the two are linked, through a match, a dropped-link notice raised by the other copy's reset, and a reset of this one. The link transport clears it once nobody is on the other end.

An icon has to be a sheet before it can be drawn. A profile that arrives with one sets `LinkState::opponentIconPending`, and the host uploads it on that tick and clears the flag:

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

The connection menu's third heading, `user`, stands over one row, `profile`, which opens the Profile screen. It is the menu's last row, so Down from it is an end stop.

```cpp
// src/render/screens/connect/connect.h
constexpr bool connectMenuRowSelectable(ConnectMenuRow row) noexcept;   // false for a row nothing is behind yet
void returnToConnectMenu(GameContext&, ConnectMenuRow row);             // the menu afresh, the cursor on `row`
```

The menu draws a row `connectMenuRowSelectable` denies dimmed and its walk steps over it, so Down from `game` lands on `profile` in one press and Up goes back.

## The screens

| State | Screen | Presses |
|---|---|---|
| `PROFILE` | the `profile` heading, the icon, the username, a page of four figures under the page's word, and `edit profile` | Left and Right step the page, as a click on the arrow either side of its word does, and a click on the word cycles it ([below](#the-profiles-pages)); A or Start opens the edit profile menu, as a click on `edit profile` does; B returns to the connection menu, on `profile`, as a click on the back arrow and the mouse's right button do. Another player's profile is the same state ([below](#another-players-profile)) |
| `EDIT_PROFILE` | the `edit profile` heading over `username`; the heading `user icon` over `icon editor` and `icon library`; `hide my 1p stats` with its value, `off` or `on`, on the line under it; and `exit` | Up and Down walk the five rows, stepping over the heading and stopping at either end; A or Start on `username` raises the name screen, on `icon editor` and `icon library` opens the screen of that name, on `hide my 1p stats` gives the setting its other value, and on `exit` returns to the profile; on `hide my 1p stats` Left turns it off and Right on; B returns to the profile from any row. The mouse puts the cursor on the row it moves onto, its left button chooses that row as A does - on `hide my 1p stats`, a click on the drawn arrow steps that way and one where the other arrow would stand does nothing - and a click on the back arrow and its right button return to the profile |
| `USERNAME_REQUIRED` | the notice that a username is required | A or Start, or the mouse's left button anywhere but on `b back`, raises the name screen; B, the left button on `b back` or the right button returns to the title screen ([below](#a-username-is-required)) |
| `EDIT_PROFILE` or `USERNAME_REQUIRED`, naming | the `username` title over the name's eight places | the name's field takes every press ([below](#the-name-screen)) |
| `ICON_LIBRARY` | the sets screen, `built-in` over `custom`; or a set's grid, a page of its icons with brackets around one and an arrow over and under the icons where a page lies that way | [below](#the-icon-library) |
| `ICON_EDITOR` | the icon's canvas beside a sidebar of tools | [below](#the-icon-editor) |

`edit profile` is the Profile screen's one row, so the cursor stands on it and no press moves it. A move on the pad cues TINK and one by the mouse nothing, a change of screen cues the screen change, and an end stop says nothing. To the mouse a row is the screen's whole width, `hide my 1p stats` takes its value's line too, and the menu's heading is no row (`editProfileAt` and `editRowAt`, in `layout.h`). The Profile screen, the edit profile menu and the name screen have the shared back arrow at the top left while the mouse is over the picture ([declarative-screens.md](declarative-screens.md#a-back-arrow)).

`hide my 1p stats` is the shared selector over `off` and `on`, its picture and its law ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), laid out by `kHideStatsLayout` with its word on the row's line and its value and arrows on the line under it. Left and Right step it with an end stop at each end; A, Start and a click on its word or its value cycle it to its other value; on the value's line a click on an arrow's column steps that way, so a click where the undrawn arrow would stand is an end stop, and on the word's line every column is the word's. It changes the settings as the settings screen does, through `changeSettings` ([settings.md](settings.md)): the setting is stored, applied and saved, with TINK, and a press or a click that would leave it as it is says nothing.

```cpp
struct ProfileWiring {
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;              // handed the profile after every change these screens make
    std::function<void(GameContext&)>         openIconEditor;    // what `icon editor` opens
    std::function<void(GameContext&)>         openIconLibrary;   // what `icon library` opens
    SettingsWiring                            settings{};        // what `hide my 1p stats` changes
};

void openProfile(GameContext&);                           // the screens' state reset, the cursor shown, PROFILE
void openProfileOf(GameContext&, std::uint8_t seat);      // another player's: a room's seat, from the Room menu
void openUsernameRequired(GameContext&);                  // the same with the cue, USERNAME_REQUIRED
bool profileNaming(const GameContext&) noexcept;          // the name screen is up, its field entered
void installProfileScreens(GameStateDispatcher&, ProfileWiring);
```

`openProfile` cues nothing, because the menu row that calls it already has; `openUsernameRequired` raises the screen-change cue itself. The screens write no background map and no object buffer, and need no initializing state. The host installs them over its own profile and store:

```cpp
kirpich::systems::installProfileScreens(
    dispatcher, kirpich::systems::ProfileWiring{
                    .profile = &profile,
                    .save    = [&](const kirpich::PlayerProfile& p) { kirpich::saveProfile(p, saves); },
                    .openIconEditor =
                        [iconEditorWiring](kirpich::systems::GameContext& g) {
                            kirpich::systems::openIconEditor(g, iconEditorWiring);
                        },
                    .openIconLibrary =
                        [iconLibraryWiring](kirpich::systems::GameContext& g) {
                            kirpich::systems::openIconLibrary(g, iconLibraryWiring);
                        },
                    .settings = settingsWiring,
                });
```

An unset member of the wiring reads as nothing having happened: with no `profile` the name screen opens empty and finishing it changes nothing, with no `openIconEditor` or `openIconLibrary` that row does nothing, and with no settings behind `settings` the setting does not change.

### The profile's pages

The Profile screen shows one page of four figures at a time, `ProfileScreenState::page`, under the page's word:

```cpp
enum class ProfilePage : std::uint8_t { SINGLE_PLAYER, ALL_TIME, MULTIPLAYER };   // left to right

struct ProfilePagePlace { int index = 0; int count = kProfilePageCount; };
constexpr ProfilePagePlace profilePagePlace(ProfilePage page, bool singlePlayerShown) noexcept;
constexpr ProfilePage      profilePageAt(int index, bool singlePlayerShown) noexcept;
```

| Page | Its word | Its four rows |
|---|---|---|
| `SINGLE_PLAYER` | `single player` | `rounds`, `score`, `lines`, `tetrises`: the one-player figures |
| `ALL_TIME` | `all-time` | `score`, `achievements`, `play time`, `won-lost` |
| `MULTIPLAYER` | `multiplayer` | `matches`, `won`, `lost`, `rounds`: the two-player figures |

The screen opens on `ALL_TIME`, and opening it again resets the page. Left and Right step the page with TINK; the first and the last are end stops, which say nothing. The page row is the shared selector, its picture and its law ([declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)): its index is the page shown among the pages there are and its count how many there are, so a click on the arrow either side of the word steps it the same way, and a click on the word - anywhere on its line - cycles to the next page, round from the last to the first (`pageSelectorLayout`, `pageSelectorAt`, `layout.h`). A page that is not shown is not in the count: `profilePagePlace` is that place, which the picture's arrows and the step both read, and `profilePageAt` the page at a place. With `singlePlayerShown` false there is no `SINGLE_PLAYER` page, so `ALL_TIME` is the first of two. The player's own profile shows every page; only another player's can be without its Single Player page ([below](#the-pictures)).

### Another player's profile

A room's Room menu opens the Profile screen for a seated player: a joiner's A on a card, and the host's `view profile` on a card's menu, the menu's one row over the host's own round ([rooms.md](rooms.md#the-room-menu)).

```cpp
void openProfileOf(GameContext& game, std::uint8_t seat);
std::optional<std::uint8_t> ProfileScreenState::viewingSeat;   // the seat shown; nothing for the player's own
```

`openProfileOf` resets the screens' state, sets `viewingSeat`, and opens `PROFILE` on `ALL_TIME` with the cursor shown and the screen-change cue. The host draws it from the seat as the room holds it, `subjectOf(room.roster[seat], roomIcons[seat], role)`, the role Mario's for the first seat and Luigi's for the rest, as the room's cards draw them; for the player's own profile, `ownProfileSubject` as before.

| Press | What it does |
|---|---|
| Left, Right, a click on a page's arrow | step the pages that player shows: no Single Player page while they hide their one-player figures (`LinkedProfile::singlePlayerShown`) |
| A, Start, a click where `edit profile` stands | nothing; there is no `edit profile` and no cursor |
| B, the back arrow, the right button | back to the Room menu's cards, the menu's cursor where it was, with the screen-change cue |

It gives way to the Room menu by itself, on the frame the room has something the menu acts on — a match the host starts, a match's end or the room's tie-breaker or end not yet shown, a player leaving, which moves the seats behind theirs, or, for a menu opened from the lobby, the round of a match this copy watches (`roomEventWaiting`, `render/screens/room/room_screens.h`) — or once that player's seat is no longer held; the menu then takes it on as it would. It is in the menu's picture: centered in the two-player picture while the menu was opened over the watched match or over the host's own paused round, the Game Boy's otherwise (`pictureFor`). Over the host's round, the other copy ending the pause takes it down with the menu, and the round plays on (`closeRoomMenuOverRound`, [rooms.md](rooms.md#over-the-hosts-round)). A room's next match is clocked from it as from the menu: the handshake elects a role there, where a byte on the player's own profile sends the copy to the title screen.

### A username is required

Two-player play needs a username, and an icon is optional. Two-player Start with nobody linked asks `UsernameSetQuery` before it opens the connection menu, and while the answer is no it opens this notice instead. The host answers it from the profile:

```cpp
using UsernameSetQuery = std::function<bool()>;           // src/systems/title_screens.h

kirpich::systems::installTitleScreenHandlers(dispatcher, kirpich::systems::startDemo,
                                             [&settings] { return settings.showStats; },
                                             [&profile] { return profile.name.has_value(); });
```

Start is the one place that asks. One-player play never does, and neither does two-player Start with another copy already linked. A build that binds no query opens the menu.

The notice is two sentences and the presses that answer it. A or Start raises [the name screen](#the-name-screen) over it. A confirmed username is saved and opens the connection menu, the cursor on `direct`, as two-player Start would have. Cancelling, or confirming every place a space, returns to the notice. B on the notice returns to the title screen, its cursor still on two players. The mouse's left button on `b back` does what B does, and anywhere else on the screen what A does. `requiredBackAt(x, y)` (`layout.h`) is the hit test: the presses' line from the middle of the space between the two presses to the screen's right edge. The right button anywhere returns to the title screen too.

A username can be cleared again from the edit profile menu. The next two-player Start then asks for one.

### The name screen

The name screen is a mode of `EDIT_PROFILE` and of `USERNAME_REQUIRED`, `ProfileScreenState::naming`. It is the shared name screen ([declarative-screens.md](declarative-screens.md#a-name-screen)), `ProfileScreenState::name`, titled `username`: a `TextField` of eight places on `kNameWheel`, walked `IN_ORDER` ([input.md](input.md#a-text-field)), with `confirm` and `cancel` under it — the screen a saved rotation is named on too ([settings.md](settings.md#naming-a-save)). It opens holding the username, the cursor on the field's row with the field not entered — A or a click enters it, as on the connect screens' fields — and the pick on its first place. Each empty place shows an underscore, so all eight places show before anything is written.

| Press | Does |
|---|---|
| Up, Down | on a row, walk the field, `confirm` and `cancel`, stopping at either end; in the entered field, turn the character at the place, on the key repeat |
| Left, Right | in the entered field, step the pick through the name, on the key repeat, stopping at either end |
| A | on the field's row, enters the field; on a choice, takes it; in the field, moves to the next place, and on the eighth confirms |
| Start, or Enter on the keyboard | confirms, from any row and from any place in the field |
| Tab, or Select | moves the cursor on, from the field to `confirm`, to `cancel` and back to the field's row |
| B | on a row, cancels; in the field, moves back, and on the first place leaves the field for its row |
| typing | in the entered field, lands at the place and moves on. The eighth character does not confirm |
| Backspace | in the entered field, clears; in an empty field, leaves it for its row |
| Escape | on a row, cancels; in the field, leaves it for its row |
| moving the mouse onto a row | puts the cursor there; with the field entered, the field stays entered and the cursor is drawn on that row, where the next click lands |
| a click on the field | enters it and picks the place under the click; past what is written, the first place after it. Once entered, a click on the picked place's up or down arrow turns the character there |
| a click on `confirm` or `cancel` | takes it, from the field too |
| the mouse's right button | in the entered field, leaves it for its row; otherwise cancels |
| a click on the back arrow | cancels |

Confirming makes the eight places the username — or leaves none set, where every place is a space — and calls `save`. Cancelling changes nothing. Where each goes is the state's:

| | From `EDIT_PROFILE` | From `USERNAME_REQUIRED` |
|---|---|---|
| a username confirmed | the menu, with TINK | the connection menu, with the screen-change cue |
| eight spaces confirmed | the menu, with TINK | the notice, with the screen-change cue |
| cancelled | the menu, with the screen-change cue | the notice, with the screen-change cue |

On the menu the cursor is still on `username`.

`profileNaming` is true while the name screen is up in either state with its field entered. It is the profile screens' part of `textFieldFocused` ([input.md](input.md#typed-text)), so the keyboard's lettered keys type there rather than act.

### The icon library

`icon library` opens the icons a player can take in place of drawing one, in two sets: `built-in`, the game's own faces, Mario's and Luigi's, and `custom`, the icons the player has kept from the icon editor ([below](#the-custom-library)). It is two screens. The **sets screen**, headed `icon library`, has a row for each set, and A on one opens that set's **grid**, headed with the set's name: its icons four rows of six to a page, filled a row at a time from the left, as many pages as they need. Neither set has a limit.

The library opens on the sets screen, its cursor on the set that holds the profile's icon, `built-in` first, or on `built-in` when neither does. A set's grid opens on the profile's icon when the set holds it, and on its first icon otherwise.

| Press | On the sets screen | On the grid |
|---|---|---|
| Up | the row above; an end stop on `built-in` | the same place in the row above; from a page's top row, the bottom row of the page before; nothing on the first page's top row |
| Down | the row below; an end stop on `custom` | the same place in the row below, when an icon is there; from a page's bottom row, the next page's top row, or its last icon when that place is empty |
| Left, Right | nothing | along the row, stopping at its ends and at the last icon |
| A | opens the set's grid | takes the icon |
| Start | opens the set's grid | takes the icon on `built-in`; on `custom`, asks whether to delete it |
| B, the mouse's right button, or its left on the back arrow | returns to the edit profile menu with the profile as it was | returns to the sets screen, its cursor on the set the grid showed |

On the sets screen the rows stand where the edit profile menu's do, from y 32 twelve apart, with its cursor; moving the mouse onto a row (`setRowAt`, the screen's width and the row's pitch) puts the cursor there, and a left click opens that set. On the grid, moving the mouse onto an icon of the page shown puts the cursor there; a slot reaches half the gap past its icon on every side (`slotAt`), so there is no dead space between two of them. A left click on an icon takes it, and on a page arrow turns the page, the cursor onto the same place on that page, or onto the last icon when that place is empty (`pageArrowAt`). The back arrow stands at the top left of both while the mouse is over the picture ([declarative-screens.md](declarative-screens.md#a-back-arrow)). A move on the pad cues TINK, a change of screen the screen-change cue, and the mouse cues nothing until it turns the page, opens a grid, takes an icon or goes back. The mouse has no way to delete an icon.

Taking an icon makes it the profile's, sets `iconEdited`, calls `save`, and returns to the menu with the cursor on `icon library`. From there it is the player's as a drawn one is: the Profile screen shows it, the card carries it, and the icon editor opens on it. Once a player has an icon of their own it stays theirs: a new one replaces it, from the editor or from either library, and nothing makes it undrawn again.

**It asks before it replaces a drawing.** An icon of the player's own that neither library holds (`libraryHolds`) was drawn in the editor and would be lost, so the shared yes/no question comes first ([declarative-screens.md](declarative-screens.md#a-question)): `replace` / `your icon`. An icon that one of the libraries holds - one of the faces, or a drawing the player kept - can be taken again, so it is replaced at once. One changed in the editor since counts as drawn.

**Start on a kept icon asks `delete icon?`** through the same question, with an empty second line, opening on `no`. `yes` takes the icon out of the custom library and calls `saveCustomIcons`; the cursor stays on its place, onto the icon that closes up into it, or goes to the last icon when it was the last - onto the page before when that page held only it; with none left the grid is empty. `no` and B return to the grid with the cursor where it was. The profile's icon is left alone, even when it was the one deleted: it stays the player's, and a later pick over it asks, because no library holds it now. Start on a built-in icon is a pick, as A is.

```cpp
struct IconLibraryWiring {                                // src/render/screens/icon_library/icon_library.h
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;            // handed the profile after a pick
    std::span<const ProfileIcon>              builtIn;         // the game's own faces, in the order shown
    CustomIcons*                              custom = nullptr;   // the icons the player has kept
    std::function<void(const CustomIcons&)>   saveCustomIcons;    // handed them after a deletion
};
void openIconLibrary(GameContext&, const IconLibraryWiring&);   // the sets screen, its cursor chosen, ICON_LIBRARY, the cue
void openCustomIconsAt(GameContext&, const IconLibraryWiring&, const ProfileIcon&);   // the custom grid on the icon
bool libraryHolds(std::span<const ProfileIcon> builtIn, const CustomIcons* custom,
                  const ProfileIcon&) noexcept;                  // in either, pixel for pixel; `custom` may be null
void installIconLibrary(GameStateDispatcher&, IconLibraryWiring);

enum class IconLibraryView : std::uint8_t { SETS, GRID };               // icon_library_state.h
enum class IconLibraryChoice : std::uint8_t { BUILT_IN, CUSTOM };
enum class IconLibraryQuestion : std::uint8_t { NONE, REPLACE, DELETE_ICON };

struct IconLibrary {                                      // src/render/icon_library.h
    std::vector<ProfileIcon> icons;
    std::vector<IconSheet>   sheets;                      // each icon uploaded, in the same order
    std::vector<bool>        wearsShoulders;              // the big winner wears its shoulders under each
};
std::vector<ProfileIcon> libraryIcons(const retropp::LoadedImage& sheet);   // empty when a face is not on it
IconLibrary              loadIconLibrary(retropp::Renderer&);
bool iconWearsShoulders(const IconLibrary&, const ProfileIcon&);   // false for an icon marked to wear none
void syncCustomIconSheets(retropp::Renderer&, std::vector<IconSheet>& sheets, const CustomIcons&);
```

**The two faces wear no shoulders.** Mario's face and Luigi's carry their own shoulders in their bottom rows, so `loadIconLibrary` marks both `false` in `wearsShoulders`, and `iconWearsShoulders` answers `false` for an icon equal to either, pixel for pixel. Any other icon wears them, a kept one and one drawn on from a face included ([the winner's shoulders](#the-winners-shoulders)).

The host loads the built-in library once, at startup, and the kept icons' sheets with it, and hands the screen both. The wiring reads the faces through a span and the kept icons through a pointer, so both have to outlive the dispatcher. Its `save` is the icon editor's, because a pick changes the icon the Profile screen draws, and its `saveCustomIcons` is the editor's too:

```cpp
const kirpich::render::IconLibrary library = kirpich::render::loadIconLibrary(renderer);

std::vector<kirpich::render::IconSheet> customSheets;
kirpich::render::syncCustomIconSheets(renderer, customSheets, customIcons);

const kirpich::systems::IconLibraryWiring iconLibraryWiring{
    .profile         = &profile,
    .save            = saveProfileAndIcon,
    .builtIn         = library.icons,
    .custom          = &customIcons,
    .saveCustomIcons = saveCustomIconsAndSheets,
};
kirpich::systems::installIconLibrary(dispatcher, iconLibraryWiring);
```

With no `profile` a pick does nothing; with no `builtIn` icons the built-in set is empty; with no `custom` the custom set is empty and nothing can be deleted. An empty set's grid is one page of nothing, with no brackets; B leaves it.

`openCustomIconsAt` is the icon editor's way in, for an import answered `icon library` ([Import and export](#import-and-export)): the state reset, the custom grid, its cursor on the icon, or on the first icon when the set does not hold it. B from it returns to the sets screen as from any grid.

The faces come from the gameplay sheet extracted from the player's cartridge, so none is in a source file. `loadIconLibrary` reads it through `gameplaySheet`, which answers nothing and logs a warning when the file will not read; the built-in library is then empty.

### The custom library

The icons a player keeps, saved from the icon editor's `save to library`. They are the player's, like the profile: not game state, kept through a reset and across launches, in a document of their own.

```cpp
namespace kirpich {                                       // src/state/custom_icons.h

struct CustomIcons {                                      // defaulted ==
    std::vector<ProfileIcon> icons;                       // oldest first; as many as are kept
};

bool customIconsHold(const CustomIcons&, const ProfileIcon&) noexcept;   // pixel for pixel
bool addCustomIcon(CustomIcons&, const ProfileIcon&);     // appended; false, unchanged, when blank or held
bool removeCustomIcon(CustomIcons&, std::size_t index);   // the rest close up; false, unchanged, past the end

}
```

There is no limit to how many are kept; the library shows them a page at a time. An icon is kept at most once: keeping one the library holds already keeps nothing. A blank icon, every pixel transparent, is never kept.

The host owns one, loads it beside the profile, and keeps one sheet for each icon in the same order. `syncCustomIconSheets` uploads a sheet for each icon past the ones it has; with fewer icons than sheets, after a deletion, it releases every sheet and uploads every icon again. The two screens that change the kept icons save through one closure that writes the document and keeps the sheets in step:

```cpp
kirpich::CustomIcons customIcons;
kirpich::loadCustomIcons(saves, customIcons);   // false when nothing is kept yet

const auto saveCustomIconsAndSheets = [&](const kirpich::CustomIcons& current) {
    kirpich::saveCustomIcons(current, saves);
    kirpich::render::syncCustomIconSheets(renderer, customSheets, current);
};
```

**The save document.** `"custom-icons"`, **version 2**, 96 × N bytes for N icons, and empty for none:

| Bytes | Hold |
|---|---|
| 96k to 95 + 96k | icon k, oldest first, as `packIcon` packs it ([the profile's document](#the-save-document)) |

```cpp
std::vector<std::byte> migrateCustomIconsV1ToV2(std::vector<std::byte> payload);
std::vector<std::uint8_t> encodeCustomIcons(const CustomIcons&);
bool decodeCustomIcons(std::span<const std::uint8_t> image, CustomIcons&);   // false, untouched, unless well formed
bool saveCustomIcons(const CustomIcons&, retropp::SaveStore&);               // the atomic write's result
bool loadCustomIcons(retropp::SaveStore&, CustomIcons&);
```

`decodeCustomIcons` refuses an image that is not a whole number of icons. **A version 1 document** is a count byte and then that many icons; `migrateCustomIconsV1ToV2` drops the count, and passes an image whose count disagrees with its length through untouched, for the decoder to refuse. `loadCustomIcons` sets the store's version to 2 and registers that step immediately before its read ([settings.md](settings.md#one-version-and-one-migration-chain-per-store-not-per-document)), and returns `false`, leaving the value as it was, for an absent document, a corrupt one and a malformed one; the last two are logged and their file is left in place.

### The icon editor

`icon editor` opens a 16 × 16 canvas, eight screen pixels to one of the icon's, with a sidebar of five items beside it: the pencil, the eyedropper, the fill, the palette the canvas is shown under, and the pixel grid. The canvas starts as the player's icon, or as Mario's face for a player with none of their own, or blank - transparent all over - when there is no face to start from.

| Press | On the canvas | On the sidebar |
|---|---|---|
| Up, Down, Left, Right | move the cursor a pixel, stopping at the edges | Up and Down walk the items; on the palette, Left and Right step it along the palette walk ([settings.md](settings.md)) |
| A | applies the tool at the cursor; held, at every pixel the cursor moves to | picks the tool and gives the focus back to the canvas, or shows or hides the grid; nothing on the palette |
| B | turns the cursor's shade to the next lighter, from the lightest to transparent, and from transparent to the darkest | gives the focus back to the canvas |
| Select | gives the focus to the sidebar | gives it back |
| Start, or Escape on the keyboard | opens the menu | opens the menu |
| the left and right shoulders on a controller | undo and redo a step | the same |

The directions are read on the key repeat. A move, a shade, a tool, a step of the palette and a change of focus cue TINK; a stroke and an end stop say nothing.

| Tool | Does |
|---|---|
| `PENCIL` | the pixel takes the cursor's shade |
| `DROPPER` | the cursor takes the pixel's shade; the canvas is left alone. Once it is used and let go, the tool in use before it is back (`toolAfterDropper`) |
| `FILL` | the pixel, and every pixel of its shade joined to it side to side or top to bottom, takes the cursor's shade; nothing where it already is that shade |

The shade belongs to the cursor, so moving and changing tools leave it alone. B turns it, and the eyedropper picks it up off the canvas. Transparent is one of the five it can be, `kTransparentPixel`: the pencil and the fill lay it down as they do a shade, which is how a pixel is erased, and the eyedropper picks it up off a transparent pixel.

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

The menu button is drawn only while the mouse is over the picture (`IconEditorState::mouseHere`), as a back arrow is. The arrows are always drawn, dim with no step that way, so they tell a player on the pad what the shoulders would do.

**A stroke begins only with a press on the canvas.** The A that chose `icon editor` and a drag that starts off the canvas are already down when the cursor gets there, and draw nothing.

**Start opens a menu in the canvas's place**, and the editor is left from it. It has two pages. The first has three headings, `edit`, `file` and `help`, and an arrow after the editor's heading pointing to the second; the second has one, `library`, and an arrow before the heading pointing back. Each page keeps its own cursor, and the menu opens on the page and the row it was left on. Up and Down walk the page's rows, stopping at either end; Right turns from the first page to the second and Left back, with the screen-change cue, an end stop the other way; A or Start takes a row, and B or Escape returns to the canvas. The mouse puts the cursor on the row it moves onto, its left button takes the row under it or turns the page on the page arrow, and the shared back arrow ([declarative-screens.md](declarative-screens.md#a-back-arrow)), standing where the menu button was, closes the menu from either page, as the right button does:

| Row | Does |
|---|---|
| `undo` | takes back the last step, and returns to the canvas, which shows it |
| `redo` | puts back the last step undone, and returns to the canvas |
| `clear` | asks, then makes every pixel of the canvas transparent and returns to the canvas, which shows it. Dimmed while every pixel already is |
| `save` | makes the canvas the player's icon, sets `iconEdited`, and calls the wiring's `save`. The menu stays up |
| `revert` | asks, then puts back the icon last saved, or what the editor opened on. The menu stays up |
| `exit` | returns to the edit profile menu, on `icon editor`, asking first while the canvas is not saved |
| `controls` | shows the controls page; A, B, Start, Escape or either mouse button returns to the menu |
| `save to library` | keeps the canvas in the player's custom library and calls the wiring's `saveCustomIcons`, with TINK. It is no step and changes nothing else. The menu stays up. Dimmed while the canvas is blank, while the library already holds it, and while the library is full |
| `import icon` | opens the platform's dialog for a file to read. A 16 × 16 PNG raises the question `import where?`: `icon editor` makes it the canvas as a step, the menu coming down so the canvas shows it; `icon library` keeps it in the custom library and opens the library's custom grid on it. A file that holds no icon the game can read shows a notice ([below](#import-and-export)) |
| `export icon` | opens the platform's dialog for a file to write, and writes the canvas there as a 16 × 16 PNG, with TINK. The menu stays up ([below](#import-and-export)) |

**The controls page** lists what every button does, the shoulders by the names printed on the player's controller. The editor opens on it until the player has closed it once: that first time only A, or the mouse's left button, closes it, onto the canvas, and `iconHelpSeen` is set and the profile saved. `IconEditorState::help` says whether it is up and how it got there, which decides what closes it.

A row with nothing to do is dimmed, and a press on it does nothing; `iconMenuRowCanAct` answers both, and for `save to library` and `import icon` it reads the kept icons it is handed.

`iconUnsaved` compares the canvas with what was last saved. It puts the asterisk after the heading, dims `save` and `revert` when it is false, and decides whether `exit` asks.

A step is a whole stroke, from the press to the letting go, a clear, a revert or an import; one that changes nothing is not a step. `IconEditorState::history` holds the canvas from before each, `kIconHistoryDepth` (256) at most, the oldest dropped for the newest, and `undone` holds the ones taken back. Drawing after an undo empties `undone`. A save is not a step, so one made before it can still be undone, and the canvas then counts as not saved. `undo` and `redo` are dimmed with no step that way.

The four questions are the shared yes/no question ([declarative-screens.md](declarative-screens.md#a-question)), which the pad, the keyboard and the mouse all answer, each titled with the row that raised it (`IconEditorQuestion`): `revert`, `exit` and `import icon` say `your icon is` / `not saved`, and `clear` says `erase` / `the canvas` (`kClearFirstLine`, `kClearSecondLine` in `layout.h`). `no` and B return to the menu with nothing changed - for `import icon`, to the question where the import goes ([below](#import-and-export)); `yes` to `clear` returns to the canvas.

```cpp
struct IconEditorWiring {
    PlayerProfile*                                profile = nullptr;
    std::function<void(const PlayerProfile&)>     save;            // handed the profile after every change to it
    std::function<std::optional<ProfileIcon>()>   unpaintedIcon;   // the canvas for a player with no saved icon
    const Settings*                               settings = nullptr;
    const CustomPalettes*                         palettes = nullptr;
    std::function<void(const render::ShadeRamp&)> applyPreview;    // the canvas takes these four colors
    CustomIcons*                                  customIcons = nullptr;   // the icons the player keeps
    std::function<void(const CustomIcons&)>       saveCustomIcons;         // handed them after every icon kept
    std::function<void(const IconFileRequest&)>   openFile;                // opens the platform's dialog for a file row
    std::function<std::optional<IconFileAnswer>()> pollFile;               // the dialog's answer, once, when there is one
};

void openIconEditor(GameContext&, const IconEditorWiring&);        // the canvas filled, ICON_EDITOR, the cue
bool iconUnsaved(const IconEditorState&) noexcept;
bool iconMenuRowCanAct(IconMenuRow, const IconEditorState&, const CustomIcons* custom = nullptr) noexcept;

enum class IconMenuPage : std::uint8_t { FIRST, SECOND };          // icon_editor_state.h
constexpr IconMenuPage pageOf(IconMenuRow) noexcept;               // SAVE_TO_LIBRARY and after: SECOND
void applyIconTool(ProfileIcon&, IconTool, CanvasCell at, std::uint8_t& shade);   // the eyedropper writes `shade`
void installIconEditor(GameStateDispatcher&, IconEditorWiring);
```

The host's `save` writes the document and uploads the icon again once there is one, so the Profile screen shows what was just drawn. The icon library saves through the same one:

```cpp
const auto saveProfileAndIcon = [&](const kirpich::PlayerProfile& p) {
    kirpich::saveProfile(p, saves);
    if (p.iconEdited) kirpich::render::uploadIcon(renderer, ownIcon, p.icon);
};

// in the editor's wiring
.save            = saveProfileAndIcon,
.unpaintedIcon   = kirpich::render::marioFacePixels,
.applyPreview    = [&](const kirpich::render::ShadeRamp& s) {
    kirpich::render::updatePreviewPalette(renderer, tiles, s);
},
.customIcons     = &customIcons,
.saveCustomIcons = saveCustomIconsAndSheets,
.openFile        = /* the dialog opened over the window */,   // [below](#import-and-export)
.pollFile        = /* its answer, the file read or written */,
```

An unset member reads as nothing there: with no `profile`, `save` does nothing; with no `unpaintedIcon`, or when it answers nothing, the canvas starts blank; with no `settings` it starts under the first palette; with no `palettes` the walk is the built-in palettes alone; with no `applyPreview` the canvas's colors never change; with no `customIcons`, `save to library` is dimmed and does nothing, and an import answered `icon library` is kept nowhere; with no `openCustomIconsAt` that answer returns to the menu; with no `openFile` neither file row does anything; and with no `pollFile` a dialog's wait ends only by leaving the editor, so a host that sets one sets both.

`applyPreview` is called when the editor opens, with the player's own palette, and at each step after that. It changes the canvas's palette and nothing else: the rest of the screen stays in the player's palette and no setting moves.

While the DMG look draws its tint the palette is held, as the Palette screen's is ([dmg-mode.md](dmg-mode.md#the-palette-lock)): the canvas opens in the handheld's green, nothing steps it, its icon is dim, and `dmg` stands where its number does, in ink because the green's light shade barely shows against it. `IconEditorState::paletteHeld` is read from `paletteLocked` when the editor opens.

`marioFacePixels` reads the face out of the gameplay sheet extracted from the player's cartridge. It is `gameplaySheet()`, which decodes the file on each call and answers nothing, with a warning logged, when the file will not read, and then `faceFromSheet(sheet, objects)`, which works on any decoded image.

### Import and export

The menu's `import icon` and `export icon` move an icon in and out of the game as a 16 × 16 PNG, a picture any picture program opens.

**The file.** An exported icon is an indexed PNG with five palette entries: the four shades as the greys of `kIconFileGreys` - 0, 85, 170 and 255, darkest first - and a fifth, fully transparent, for `kTransparentPixel`. A program shows it as it looks in the game's grayscale palette, and the game reads it back pixel for pixel. The greys are not the winner pictures' (`kWinnerPicturePaletteGreys`), which are the game's own; these are the shades spread evenly over 0-255, as a picture program shows four.

A file read in becomes an icon by its colors: a pixel whose alpha is below 128 is transparent, and every other takes the shade whose grey is nearest its luminance, `(299 R + 587 G + 114 B) / 1000`.

| The file | Read |
|---|---|
| paletted | through its palette, with the palette's alphas |
| truecolor, with or without alpha, 8 or 16 bits a channel | through its pixels, 16-bit channels by their high byte |
| grayscale, 1-bit | black and white: 0 the darkest shade, 1 the lightest |
| grayscale, 2-bit | its samples are the shades, 0 the darkest, as the game's own sheets hold them |
| grayscale, 4-bit | in sixteenths: sample `s` is the grey `17 s` |
| grayscale, 8-bit | as greys of 0-255 |
| grayscale with an alpha channel, grayscale with a transparent grey (a `tRNS` chunk), 16-bit grayscale | not read: the engine's decoder does not carry the first two kinds' transparency and does not decode the third, so `iconFromPng` refuses all three from the file's own header rather than read transparent pixels as greys |
| anything not 16 × 16, or not a PNG | not read |

```cpp
namespace kirpich::assets {                                   // src/assets/icon_file.h

inline constexpr std::uint8_t kIconFileGreys[] = {0, 85, 170, 255};

std::vector<std::uint8_t>  iconPng(const ProfileIcon&);
std::optional<ProfileIcon> iconFromPng(std::span<const std::uint8_t> png);   // nothing: not an icon it reads
std::filesystem::path      withPngSuffix(std::filesystem::path);             // `.png` added unless it ends in it, in any case, or is a content URI
bool                       writeIconFile(const std::filesystem::path&, const ProfileIcon&);   // replaces; false logged
std::optional<ProfileIcon> readIconFile(const std::filesystem::path&);                        // nothing logged

}
```

**The name.** Both file functions take what the dialog hands back: a filesystem path on the desktop, a `content://` URI on Android ([assets.md](assets.md#the-dialog)). `readIconFile` reads it through `SDL_LoadFile` and `writeIconFile` writes it through `SDL_IOFromFile` in `"wb"`, each taking the name as UTF-8, so either opens; the C++ standard library opens only the path. A write answers `true` when every byte is written and the file closes, which flushes it. A failure is logged with the name and, when SDL could not open, read, write or close the file, SDL's reason. `withPngSuffix` answers a content URI as it is: it names a document the picker has made already, and any other name is another document.

**The dialog.** Each row opens the platform's own file dialog over the game's window, through the shared `FileDialog` ([assets.md](assets.md#the-dialog)): `import icon` one titled `Import an icon` for a file to read, `export icon` one titled `Export the icon` for a file to write, each offering PNG files alone (`PNG image`). The dialog proposes its own folder and, for a file to write, its own name. SDL answers it later and perhaps on another thread, so the editor does not wait on it: the row sets `IconEditorState::file` to `IMPORTING` or `EXPORTING`, with the screen-change cue, and every frame after that asks the wiring's `pollFile` once and reads no press and no click. The menu stays drawn under the platform's window.

```cpp
enum class IconFileState : std::uint8_t { NONE, IMPORTING, EXPORTING, IMPORT_FAILED };   // icon_editor_state.h

enum class IconFileKind : std::uint8_t { IMPORT, EXPORT };                               // icon_editor.h
struct IconFileRequest {                                   // defaulted ==
    IconFileKind kind = IconFileKind::IMPORT;
    ProfileIcon  icon = blankProfileIcon();                // EXPORT: what to write
};
enum class IconFileOutcome : std::uint8_t { DONE, CANCELLED, FAILED };
struct IconFileAnswer {                                    // defaulted ==
    IconFileOutcome outcome = IconFileOutcome::CANCELLED;
    ProfileIcon     icon    = blankProfileIcon();          // an IMPORT that is DONE: what was read
};
```

The host keeps the dialog and the request it opened, and answers from them:

```cpp
kirpich::assets::FileDialog                      iconFileDialog;    // beside the run loop: it outlives the dispatcher
std::optional<kirpich::systems::IconFileRequest> iconFileRequest;

.openFile = [&](const kirpich::systems::IconFileRequest& request) {
    const bool opened = request.kind == kirpich::systems::IconFileKind::IMPORT
                            ? iconFileDialog.openToRead("Import an icon", kIconFileFilters, platform.sdlWindow())
                            : iconFileDialog.openToWrite("Export the icon", kIconFileFilters, platform.sdlWindow());
    iconFileRequest = opened ? std::optional{request} : std::nullopt;
},
```

Its `pollFile` answers nothing until `iconFileDialog.poll()` has the dialog's end, then: `CANCELLED` for a dialog closed without a file; `FAILED`, with SDL's reason logged, for a dialog that could not be shown; for an import, `DONE` with the icon `readIconFile` read, or `FAILED`; for an export, `writeIconFile(withPngSuffix(path), request.icon)`, `DONE` or `FAILED`. With no request held - a dialog was still up, so nothing opened - it answers `CANCELLED` at once.

**Where each answer leaves the editor.**

| Answer | The editor |
|---|---|
| `CANCELLED`, either row | the menu as it was, nothing cued |
| an export `DONE` | TINK, the menu up |
| an export `FAILED` | the menu as it was, nothing shown; the host has logged it |
| an import `DONE` | the question where it goes, `file` `IMPORT_WHERE`, the icon held in `IconEditorState::imported`, with the screen-change cue |
| an import `FAILED` | the notice, with the screen-change cue |

**Where an import goes.** The question is the shared one with its answers stacked, `StackedChoiceQuestion` ([declarative-screens.md](declarative-screens.md#a-question)): titled `import icon`, asking `import where?`, with `icon editor` over `icon library` (`kImportWhereLine`, `kImportToEditorWord`, `kImportToLibraryWord`, the editor's `layout.h`). It opens on `icon editor`; `IconEditorState::importToLibrary` is whether its cursor is on the lower answer. Up and Down move the cursor, with TINK; A or Start gives the answer; B or the right button goes back; the mouse puts the cursor on the answer under it and a left click gives that answer (`stackedChoiceFrame`, `stackedAnswerAt`).

| Answer | Does |
|---|---|
| `icon editor` | the icon is the canvas, as a step `undo` takes back, unless the canvas is that icon already; nothing is kept; the menu comes down with the screen-change cue, so the canvas shows it |
| `icon library` | the icon is kept in the custom library through `addCustomIcon`, and `saveCustomIcons` called, unless the library holds it already or it is blank, and `openCustomIconsAt` opens the icon library's custom grid on it, which leaves the editor. With no `openCustomIconsAt`, the menu, with the screen-change cue |

**Either answer asks first while the canvas is not saved** (`iconUnsaved`): the question `import icon` / `your icon is` / `not saved` (`IconEditorQuestion::IMPORT`), opening on `no`. `yes` takes the import where it was answered to go; `no` and B return to `import where?` with its cursor still on that answer, the import held. Over a saved canvas nothing is asked.
| back | the menu as it was, its cursor on `import icon`, nothing imported, with the screen-change cue |

```cpp
// the host, in the editor's wiring
.openCustomIconsAt = [iconLibraryWiring](kirpich::systems::GameContext& g, const kirpich::ProfileIcon& icon) {
    kirpich::systems::openCustomIconsAt(g, iconLibraryWiring, icon);
},
```

**The notice** says `could not read` over `that icon` beside the warning icon (`kImportFailedLines`, the editor's `layout.h`). It is an acknowledgment, so every way out is the same: A, B, Start, Escape, the mouse's left button or its right button over the picture returns to the menu, its cursor on `import icon`, with the screen-change cue.

The reset chord resets the editor's state with a dialog still up; that dialog's answer is dropped by the next open, and a row pressed while it is still up gets `CANCELLED`.

## The pictures

```cpp
struct  ProfileSubject {                             // whose profile the screen shows
    std::optional<Username> name{};
    bool                    iconEdited = false;
    const IconSheet&        icon;                    // the sheet their icon is uploaded to
    ProfileFigures          figures{};
    bool                    editable          = false;   // the player's own: `edit profile` is drawn
    bool                    singlePlayerShown = true;    // false: no Single Player page
    SerialRole              role = SerialRole::MASTER;   // whose face stands in for an undrawn icon
};
ProfileSubject ownProfileSubject(const PlayerProfile&, const ProfileFigures&, const IconSheet& ownIcon) noexcept;
ProfileSubject subjectOf(const LinkedProfile& other, const IconSheet& sheet, SerialRole role) noexcept;
Layers  ProfileScreen(const ProfileScreenState& ui, GameState state, const ProfileSubject& subject,
                      bool hideSinglePlayerStats, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);
bool    profileScreenShown(GameState) noexcept;      // PROFILE, EDIT_PROFILE and USERNAME_REQUIRED
Layers  IconLibraryScreen(const IconLibraryState& ui, const IconLibrary& builtIn,
                          std::span<const IconSheet> customSheets,   // the kept icons', in the order kept
                          bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);
bool    iconLibraryShown(GameState) noexcept;        // ICON_LIBRARY
Layers  IconEditorScreen(const IconEditorState& ui, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp,
                         const CustomIcons* custom,              // decides whether `save to library` is dimmed
                         retropp::ControllerType padFamily);   // whose shoulders the controls page names
bool    iconEditorShown(GameState) noexcept;         // ICON_EDITOR

struct  IconSheet { retropp::AtlasId id{}; bool uploaded = false; };
void    uploadIcon(retropp::Renderer&, IconSheet&, const ProfileIcon&);   // replaces and releases the last one
Sprites ProfileIcon(std::string_view key, int x, int y, const IconSheet& sheet,
                    const TileAtlas& atlas, std::uint8_t ramp);
Sprites RoleFace(std::string_view keyStem, SerialRole role, int x, int y,
                 const TileAtlas& atlas, std::uint8_t ramp);
```

The profile screens are two layers: the backdrop (`profile-backdrop`, depth 0) and the content (`profile`, depth `kProfileContentZ`, 10), which is the Profile screen, the menu, the notice or the name screen by `state` and `ui.naming`. The host draws it whenever `profileScreenShown` holds, with the player's own subject and their setting:

```cpp
const std::optional<std::uint8_t> seat = game.profileScreen.viewingSeat;
const kirpich::render::ProfileSubject subject =
    seat && *seat < game.room.roster.size() && *seat < roomIcons.size()
        ? kirpich::render::subjectOf(game.room.roster[*seat], roomIcons[*seat],
                                     *seat == 0 ? kirpich::SerialRole::MASTER : kirpich::SerialRole::SLAVE)
        : kirpich::render::ownProfileSubject(
              profile, kirpich::systems::profileFigures(game.stats, game.achievements), ownIcon);
screen.layers = kirpich::render::ProfileScreen(game.profileScreen, game.flow.gameState, subject,
                                               settings.hideSinglePlayerStats, game.screens.cursorVisible,
                                               tiles, paletteIndex);
```

**The Profile screen shows a subject**, a `ProfileSubject`. `ownProfileSubject` is the player's: editable, every page shown, Mario's face for an undrawn icon. `subjectOf` is another player's as their profile crossed the link: not editable, its Single Player page there only while they show those figures, and the face of `role`, the role they take. Another player's profile is the same screen without `edit profile` and its cursor. While they hide their one-player figures it has no Single Player page: All-Time has no left arrow, and a `ui.page` left on `SINGLE_PLAYER` draws All-Time. A room's Room menu opens it for a seated player ([Another player's profile](#another-players-profile)). The edit profile menu, the notice and the name screen are the player's own and read nothing of the subject, and `hideSinglePlayerStats` is the value the menu's `hide my 1p stats` row draws.

On the Profile screen a label starts at `kLabelX` (16) and its value ends at `kValueEndX` (152) on the same line, the statistics pages' shape. The page's word stands centered at `kGroupLineY` (68), with the title screen's underline a pixel clear of the letters (`GlyphUnderline`, [declarative-screens.md](declarative-screens.md#the-components-any-screen-can-use)), and an arrow a glyph's space either side of it where another page lies (`pageLeftArrowX`, `pageRightArrowX`, at `kProfileArrowZ`, 30): the shared selector with no label, laid out by `pageSelectorLayout`, its arrows `profile-page-left` and `profile-page-right`. The page's four rows stand `kFigureRowPitch` (12) apart from `kFigureRowFirstY` (80), the last at `kRecordRowY` (116), and `edit profile` at `kEditProfileRowY` (128). The counts are decimal, the play time reads as the statistics pages' durations do (`formatDuration`): `5m 03s`, or `1h 02m` from an hour up, and the won-lost record is the matches won, a hyphen and the matches lost (`wonLostText`): `12-7`. A player who has set no username reads `player` there.

The rows the cursor stands on, `edit profile` and the menu's, start at `kRowX` (24), a space clear of the cursor as the connect screens' rows are; the two under `user icon` are indented `kGroupIndent` (16) from their heading, and the cursor with them. The menu's lines are `kEditRowPitch` (12) apart from 32. `hide my 1p stats` stands at 80 and its value on the line under it, 92, at `kHideStatsValueX` (80), with one arrow on the side it can step to: right at `kHideStatsRightArrowX` (144) while it reads `off`, left at `kHideStatsLeftArrowX` (72) while it reads `on`, the columns the Game Rules page puts a rule's value and arrows in. It is the shared selector laid out by `kHideStatsLayout`, the label's line its own (`labelY`), the arrows `profile-hide-stats-left` and `profile-hide-stats-right`. `exit` stands at 104.

The picture at the top is one of three. A player with no username has a question mark, whatever icon they have; one with a username and an icon of their own has the icon; one with a username alone has the face of the subject's role, Mario's on the player's own profile.

The notice has no heading and no cursor. Its two sentences (`kRequiredPassages`) are `NoticeLines` wrapped to `kNoticeWidth` (18) characters, a glyph's margin at each side, `kRequiredLineStep` (12) from line to line, and the presses stand under them, centered.

The icon library is two layers, the backdrop (`icon-library-backdrop`) and the content (`icon-library`, `kLibraryContentZ`, 10), the back arrow on it while the mouse is here. On the sets screen the content is the `icon library` heading at 16 and the two rows at `kSetRowX` (24), y 32 and 44 (`setRowY`), with the edit profile menu's cursor `-` at `kSetCursorX` (8) before the one it is on, blinking. On the grid it is the set's name as the heading, a `ProfileIcon` in each slot of the page that holds the cursor (`pageOf(cursor)`, `kPageIcons` 24 to a page) from `kGridY` (40), keyed `library-icon-<slot>`, `library-page-up` - an `Arrow` pointing up at (`kPageArrowX` 76, `kPageUpArrowY` 28), `kPageArrowGap` (4) over the icons - while a page lies above, `library-page-down` at (76, `kPageDownArrowY` 132), as far under them, while one lies below, both at `kPageArrowZ` (30), and `SelectionCorners` in the layer's regions around the cursor's slot, `kSelectMargin` (2) clear of it, blinking with the shared cursor. The built-in icons are drawn from `IconLibrary::sheets` and the kept ones from the sheets the host keeps for them. A question (`icon-library-question`) takes the content's place.

`ProfileIcon` is one 16 × 16 sprite over the icon's sheet, in the four shades of the palette it is drawn through, the lightest included. `uploadIcon` makes `kTransparentPixel` the sheet's one hole, so a transparent pixel draws nothing and whatever the icon stands over shows through it. It is a shared component, so any screen that shows a player can use it. The host keeps the player's own `IconSheet` equal to the profile: uploaded at startup when they have one, and again each time the editor or the library saves.

`RoleFace` is the face two-player play puts in the box of a player with no icon of their own, Mario's for `MASTER` and Luigi's for `SLAVE`, placed from the same objects (`kMarioFaceObjects`, `kLuigiFaceObjects`): two tiles of the gameplay sheet, each beside its mirror image, through the first object palette. The Profile screen draws Mario's.

`QuestionMark(keyStem, x, y, atlas, ramp)` is a 16 × 16 picture at the same size, four quarters in the extras sheet (`kQuestionArt`, `src/render/glyph_extras.h`), in the ramp's darkest shade. It is a shared component, so any screen that shows a player can use it.

The icon editor is three layers while drawing, and a fourth with the grid: the backdrop (`icon-editor-backdrop`, depth 0), the canvas (`icon-canvas`, `kCanvasZ`, 5) and the content (`icon-editor`, `kContentZ`, 10), which is the heading and its buttons (`HeaderButtons`), the sidebar and the cursor. The canvas is a `TileLayer` of 256 tiles from `TileAtlas::solid`, through `TileAtlas::preview` ([rendering.md](rendering.md#uploading-the-art)): tile `i` is shade `i`, flat, and tile `kTransparentCell`, the number a transparent pixel holds, is a checkerboard in squares of four (`src/render/solid_cells.h`). The checkerboard is drawn through a palette of its own, `TileAtlas::transparentChecker`, grey and white (`kCheckerColors`) whatever palette the canvas is shown in, so a transparent pixel never reads as one of the icon's shades.

While the grid is on, `PixelGrid` is a fourth layer (`icon-grid`, `kGridZ`, 6) over the canvas: one tile a pixel of the icon, inked down its right and along its bottom in the canvas palette's far end from that pixel's shade, at `kGridAlpha`, so the lines show on every shade. A transparent pixel is ruled in the darkest.

One cursor blinks at a time, where the buttons act. The canvas's is two rings inside the pixel: the outer in the shade the cursor carries and the inner in the canvas palette's far end, so it shows on a pixel already that shade. Carrying transparent, the outer ring is the checkerboard's grey and the inner the darkest. The sidebar's is `SelectionCorners` around its item. The title screen's underline, an icon wide at `kDividerY`, sets the three tools apart from the palette and the grid. The tool in use is in ink and the other two are dim, the grid's icon is in ink while the grid is drawn and dim while it is not, and the palette's name stands under its icon as the Palette screen writes it. Four of the palette icon's dots are the canvas's four colors (`PaletteDots`), so they change as it is stepped, and the pencil's tip, what the dropper holds and the paint the bucket pours are the shade the cursor carries, in those colors (`ToolPaint`). Carrying transparent, they are the canvas's grey and white, a pixel each and alternating, since they are too small for the canvas's squares.

The menu (`icon-editor-menu`), a question (`icon-editor-question`), the controls page (`icon-editor-help`) and the import notice (`icon-editor-notice`, a `WarningNotice` of `kImportFailedLines`) each take the canvas's place and draw over the backdrop alone. While a file row's dialog is up the menu stays drawn. The menu draws the page it is on: the first with its right arrow (`icon-menu-right`) at `kMenuRightArrowX` (140), a glyph's space past the asterisk's place, the second with its left arrow (`icon-menu-left`) at `kMenuLeftArrowX` (20), a glyph's space before the heading, both on the heading's line. A click turns the page within `kMenuArrowReach` (2) of the arrow's cell (`menuPageArrowAt`), and `menuRowAt` answers the page's rows. The second page's `library` stands where `edit` does, at 32, and its three rows under it 11 apart.

### The player card

`PlayerCard` is who another player is, as the connect screens' three notices show them ([two-player.md](two-player.md#the-pictures)) and as the end-of-match screen shows the next challenger ([two-player.md](two-player.md#the-end-of-match-screen), [rooms.md](rooms.md#the-end-of-match-screen)): their picture, and three rows beside it, the name, `score` with the all-time score, and `won-lost` with their two-player record, matches won then lost.

```cpp
struct PlayerCardLayout {              // viewport pixels
    int iconX, iconY;                  // the picture's top-left corner
    int textX, nameY, scoreY, recordY; // where the rows start, and their lines
    int valueEndX;                     // where the values' last digits end
};
Sprites PlayerCard(std::string_view keyStem, const LinkedProfile& profile, SerialRole role,
                   const IconSheet& sheet, const PlayerCardLayout& at,
                   const TileAtlas& atlas, std::uint8_t ramp);
std::string wonLostText(std::uint32_t won, std::uint32_t lost);   // `12-7`
Sprites PlayerPicture(std::string_view keyStem, const LinkedProfile& profile, SerialRole role,
                      const IconSheet& sheet, int x, int y, const TileAtlas& atlas, std::uint8_t ramp);
Regions BoxBorder(std::string_view keyStem, float x, float y, float w, float h,
                  float thickness, retropp::Rgba8 color);
```

| The player has | Picture | Name |
|---|---|---|
| no username, whatever icon they have | `QuestionMark`, keyed `<keyStem>-unnamed` | `player` |
| a username and an icon of their own | `ProfileIcon` from `sheet`, keyed `<keyStem>-icon` | the username |
| a username alone | `RoleFace` for `role`, keyed `<keyStem>-face` | the username |

The picture is `PlayerPicture`, 16 × 16 with its top-left corner at (`x`, `y`). The card draws it at its layout's icon corner, and a room's roster draws it at the start of each row ([rooms.md](rooms.md#the-lobby)), so a player is pictured the same way wherever they are listed.

**A record shown on this copy keeps up with the matches played since it crossed.** The profile crosses once, as two copies pair, and `countMatch` adds each match after it to the figures held here:

```cpp
enum class MatchOutcome : std::uint8_t { WON, LOST, ABANDONED };
void countMatch(ProfileFigures& figures, MatchOutcome outcome) noexcept;   // src/systems/profile_figures.h
```

It counts one more match and one more won or lost, or neither for an abandoned one, as the player's own copy counts it; each count stops at its largest value. A Host Game's end-of-match screen counts the match in the other player's profile, and a room's host counts every match in its seats' ([rooms.md](rooms.md#the-room)). The score and the play time stay as the player brought them.

The card is sprites alone. A screen places it with a layout of its own and puts a `BoxBorder` around it in the layer's regions:

```cpp
SpriteLayer("connect", kConnectContentZ,
            {PlayerCard("connect-card", *other, SerialRole::MASTER, otherIcon, kCardLayout, atlas, ramp)},
            LayerOptions{.regions = BoxBorder("connect-card", kCardX, kCardY, kCardWidth, kCardHeight,
                                              kCardBorder, shadesOf(atlas, ramp)[0])});
```

`score` and `won-lost` are one word each in both places that write them: the Profile screen's rows read the card's `kScoreWord` and `kWonLostWord`, and both draw the record through `wonLostText`. A ten-digit score, the longest there is, clears the label in the connect screens' layout, which checks it. There the card is 152 × 32 at (4, 92), its rows at 96, 104 and 112, and it ends above the notices' presses at 132.

### On the two-player screens

A player's username takes the place of MARIO or LUIGI, and their own icon the place of the face, on every two-player screen that shows either. The place each has is the cartridge's:

| Screen | The username | The icon |
|---|---|---|
| the height screen | on the plate under the player's box, and in the title | in the player's box |
| the round | — | in the box beside the field, this player's own |
| the victory and defeat screens | on the plate, this player's at the bottom, and before WINS! at the end of a match | in a box beside the plate for each round won, and as the jumping winner's head on the victory screen |

```cpp
// src/systems/two_player_names.h
TwoPlayerSides twoPlayerSides(const GameContext&, const PlayerProfile* own) noexcept;   // each side's name and ownIcon

// src/render/two_player_names.h
Sprites HeightScreenIcons(const systems::TwoPlayerSides&, const IconSheet& masterSheet, const IconSheet& slaveSheet,
                          const TileAtlas& atlas, std::uint8_t ramp);
Sprites RoundIcon(const systems::TwoPlayerSide& own, const IconSheet& ownSheet, const TileAtlas& atlas, std::uint8_t ramp);
Sprites StackedTitleNames(const systems::TwoPlayerSides&, const TileAtlas& atlas, std::uint8_t ramp);
Regions StackedTitlePlates(const systems::TwoPlayerSides&, const TileAtlas& atlas, std::uint8_t ramp);
Sprites ResultNames(const systems::TwoPlayerSides&, const MultiplayerState&, const TileAtlas& atlas, std::uint8_t ramp);
Sprites ResultIcons(const systems::TwoPlayerSides&, const MultiplayerState&, const IconSheet& masterSheet,
                    const IconSheet& slaveSheet, const TileAtlas& atlas, std::uint8_t ramp);
Sprites WinnerIcon(const GameContext&, const systems::TwoPlayerSide& own, const IconSheet& ownSheet,
                   const TileAtlas& atlas, std::uint8_t ramp);
Sprites WinnerShoulders(const GameContext&, const systems::TwoPlayerSide& own, bool wearsShoulders,
                        const TileAtlas& atlas, std::uint8_t ramp);
std::vector<std::size_t> winnerHeadObjects(const GameContext&, const systems::TwoPlayerSide& own,
                                           const IconSheet& ownSheet);
Sprites WinnerRaisedHands(const GameContext&, const systems::TwoPlayerSide& own, bool wearsShoulders,
                          const TileAtlas& atlas, std::uint8_t ramp);
std::vector<std::size_t> winnerHandObjects(const GameContext&, const systems::TwoPlayerSide& own,
                                           bool wearsShoulders, const TileAtlas& atlas);
Sprites WinnerRaisedArms(const GameContext&, const systems::TwoPlayerSide& own, bool wearsShoulders,
                         const TileAtlas& atlas, std::uint8_t ramp);
```

`twoPlayerSides` reads the player's own name and icon from their profile and the other player's from `LinkState::opponentProfile`, and puts each on the master's side or the slave's by this copy's role. A side with no username is MARIO or LUIGI, and one with no icon of its own has the face; the two are separate, so a named player can still have the face. Each screen's layout, what is written into its map and what is drawn over it, and when each is drawn, are in [two-player.md](two-player.md#the-names-and-the-icons).

### The winner's shoulders

The big winner of a victory screen wears its head and its shoulders in one piece. The icon stands where the head is and covers the shoulders with it, so a picture of the shoulders alone is drawn under the icon, 16 × 8: Mario's in both poses, and Luigi's, one picture while he stands and another while his arms are up.

```cpp
// src/render/shoulders_pixels.h
enum class Shoulders : std::uint8_t { MARIO, LUIGI };
enum class ShouldersPose : std::uint8_t { STANDING, ARMS_UP };
using ShouldersPixels = std::array<std::uint8_t, 128>;   // 16 x 8, a shade a pixel or kTransparentPixel
struct ShouldersRow {
    int              faceRow = kNoFaceRow;   // the face row this row starts from, or none
    std::string_view art;                    // '.' keeps the face's pixel; a digit is that value, 4 transparent
};
using ShouldersArt = std::array<ShouldersRow, 8>;
constexpr const ShouldersArt& shouldersArt(Shoulders who, ShouldersPose pose) noexcept;
constexpr ShouldersPixels shouldersFromFace(const ProfileIcon& face, Shoulders who, ShouldersPose pose) noexcept;
std::optional<ShouldersPixels> shouldersFromSheet(const retropp::LoadedImage& sheet, Shoulders who,
                                                  ShouldersPose pose);

// src/assets/winner_pictures.h
std::vector<std::uint8_t> winnerPicturePng(std::span<const std::uint8_t> pixels, int width, int height);
void ensureWinnerPicturesPresent();   // never throws
```

**The picture is made from the character's face**, the one the icon library offers, so no picture of the cartridge's is in a source file. Each of the picture's eight rows is one `ShouldersRow` of its art (`kMarioShouldersArt`, `kLuigiShouldersArt`, `kLuigiArmsUpShouldersArt`; `shouldersArt` picks one): the face row it starts from, with the face's dark shade drawn in the light one, and then the pixels drawn over it, a character a pixel, `.` keeping the face's pixel and a digit that value, `4` being `kTransparentPixel`. A row with no face row (`kNoFaceRow`) names every pixel. A `static_assert` (`shouldersArtIsWhole`) checks each table: sixteen characters a row, a `.` only on a row with a face row, every other character a digit from 0 to 4.

| Picture | Rows 0 to 3 | Then |
|---|---|---|
| Mario's | transparent | the face's rows 11, 13, 14 and 15 |
| Luigi's standing | three rows of the lightest shade | the face's rows 11 to 15 |
| Luigi's with his arms up | the same | the same, the bottom row's two outer pixels transparent |

`shouldersFromFace` makes the picture `who` wears in `pose`; Mario wears his one picture in both. `shouldersFromSheet` reads the face off a decoded gameplay sheet with `faceFromSheet` and makes the picture from it, and answers nothing when the sheet holds no face.

**The game saves the three pictures itself**, beside the extracted art: `assets/gfx/default/mario-shoulders.png`, `assets/gfx/default/luigi-shoulders.png` and `assets/gfx/default/luigi-shoulders-arms-up.png`. `main()` calls `ensureWinnerPicturesPresent` once the extracted art is there, before the engine is built. It makes whichever picture is missing from `gameplaySheet()`, read once for all three, and writes it through the asset root's file store, so a first start makes them right after the extraction, and an installation from before them makes them on its next start. Nothing waits on them: a picture that cannot be made or written is logged as a warning and left missing, and the game starts. `winnerPicturePng` saves an indexed PNG, eight bits a sample, whose palette is the four shades as greys, darkest first (`kWinnerPicturePaletteGreys`), and a fifth entry with no alpha for `kTransparentPixel` (`writeIndexedPng`, [tile-graphics.md](tile-graphics.md)).

`uploadTileAtlas` loads them into `TileAtlas::marioShoulders`, `luigiShoulders` and `luigiArmsUpShoulders`, each one 16 × 8 asset with `kTransparentPixel` its one hole. A picture that is missing or will not decode is logged and left out, and the winner wears no shoulders in the poses it is for.

**Where and when they are drawn.** `WinnerShoulders` draws them whenever `WinnerIcon` draws the icon. They go through the same palette, at the icon's x and `kShouldersBelowIcon` (8) under its top, so their top half is under the icon's bottom half. The icon stands `kMarioHeadDrop` (4) below the top of Mario's head tiles and `kLuigiHeadDrop` (0) below Luigi's. They are keyed `2p-shoulders-winner-<y>`, so they arrive at each end of a jump with the icon. Their picture and depth follow the pose:

| Pose | Shoulders | Icon |
|---|---|---|
| standing (`JUMPING_LARGE_MARIO_1`, `JUMPING_LARGE_LUIGI_1`) | the character's, at `kWinnerShouldersZ` (40), over every object | `kWinnerIconZ` (41) |
| Mario's arms up (`JUMPING_LARGE_MARIO_2`) | Mario's, at `kWinnerUnderArmsZ` (23), under the big winner's sixteen objects, so the raised arms are drawn over them | `kWinnerIconZ` (41) |
| Luigi's arms up (`JUMPING_LARGE_LUIGI_2`) | Luigi's arms-up picture, at `kWinnerUnderArmsZ` (23) | `kWinnerIconZ` (41) |

**The cartridge's head is left out under the icon.** The big winner's head is four objects, the upper and lower tile of the column beside the middle in each of its two halves: entries 1, 3, 9 and 11 of the object buffer, in every pose of either body. While the icon is drawn - the conditions `WinnerIcon` draws under, and the player's sheet uploaded - `winnerHeadObjects` names them, and the host leaves them out of the frame's objects through `composeSprites`'s `hidden` ([rendering.md](rendering.md)), so the head never shows through the icon's transparent pixels. It names nothing otherwise, and the head is drawn as the cartridge has it.

The host passes `iconWearsShoulders(library, profile.icon)` as `wearsShoulders`, so under one of the library's two faces no shoulders, raised hands or raised arms are drawn:

```cpp
const bool wearsShoulders = kirpich::render::iconWearsShoulders(library, profile.icon);
add(kirpich::render::WinnerShoulders(game, own, wearsShoulders, tiles, paletteIndex));
add(kirpich::render::WinnerRaisedHands(game, own, wearsShoulders, tiles, paletteIndex));
add(kirpich::render::WinnerRaisedArms(game, own, wearsShoulders, tiles, paletteIndex));
add(kirpich::render::WinnerIcon(game, own, ownIcon, tiles, paletteIndex));
```

### The winner's raised hands

With its arms up, the big Mario's hand is the work of two objects: the tile beside the head draws most of it, and the head's lower tile draws its inner edge. With the head left out under the icon, that edge goes with it. So while Mario's arms are up beside an icon that wears shoulders, a picture of the whole hand is drawn in place of the hand's own object, on both sides.

```cpp
// src/render/sheet_tile.h
using SheetTile = std::array<std::uint8_t, 64>;   // one 8 x 8 tile, a shade a pixel
std::optional<SheetTile> linkCableTile(const retropp::LoadedImage& sheet, std::uint8_t index);
std::optional<retropp::LoadedImage> linkCableSheet();

// src/render/raised_hand_pixels.h
using RaisedHandPixels = std::array<std::uint8_t, 128>;   // 16 x 8, a shade a pixel or kTransparentPixel
constexpr RaisedHandPixels raisedHandFromTile(const SheetTile& tile) noexcept;
std::optional<RaisedHandPixels> raisedHandFromSheet(const retropp::LoadedImage& sheet);
```

**A tile off the link-cable sheet.** `linkCableTile` reads the tile the game names `index` while the link-cable art is loaded (`locateTile` with `TileSheet::MULTIPLAYER_BURAN`), an index past the lightest shade reading as the lightest. It answers nothing when the image is not indexed or holds fewer indices than pixels, when it is narrower than a tile or too short for this one, or when the tile is not on the link-cable sheet. `linkCableSheet` reads and decodes `assets/gfx/default/multiplayerandburan.png` on every call, and answers nothing, with a warning logged, when it cannot.

**The picture is made from the hand's own tile**: the third part of `JUMPING_LARGE_MARIO_2`, on the link-cable sheet extracted from the player's cartridge, so no picture of the cartridge's is in a source file. `raisedHandFromTile` starts with every pixel transparent, gives the left eight columns the tile's pixels that are not its lightest shade, the one an object does not draw, and then draws over them the pixels `kMarioRaisedHandArt` names: a string a row, `.` keeping the pixel and a digit that value, `4` clearing a pixel of the tile's to `kTransparentPixel`. The glove inside the outline is the lightest shade, which the picture draws. `raisedHandFromSheet` reads the tile through `linkCableTile` and answers nothing when it does.

**It is saved and loaded as the shoulders are.** `ensureWinnerPicturesPresent` writes `assets/gfx/default/mario-raised-hand.png` when it is missing, from `linkCableSheet()`, read once for the hand and the arm, and `uploadTileAtlas` loads it into `TileAtlas::marioRaisedHand`, one 16 × 8 asset with `kTransparentPixel` its one hole. A picture that is missing or will not decode is logged and left out, and the hand's own object is drawn.

**Where and when they are drawn.** `WinnerRaisedHands` draws two sprites of that one picture, through the icon's palette: one at the body's left edge on the second row of its tiles, where the left hand's object is, and the same picture mirrored beside it, ending where the right hand's object does. Each takes the depth of the object it stands for, 37 and 29, so the icon is over them and the shoulders under. They are keyed `2p-hand-winner-left-<y>` and `2p-hand-winner-right-<y>`, so they arrive at each end of a jump with the body. `winnerHandObjects` names the two objects they stand for, entries 2 and 10 of the object buffer, and the host leaves them out with the head's. Both answer nothing with the arms down, on Luigi, when `wearsShoulders` is false, or with no picture loaded, and the cartridge's hands are drawn.

```cpp
std::vector<std::size_t> hidden = kirpich::render::winnerHeadObjects(game, own, ownIcon);
const auto hands = kirpich::render::winnerHandObjects(game, own, wearsShoulders, tiles);
hidden.insert(hidden.end(), hands.begin(), hands.end());
kirpich::render::composeSprites(game.engine, game.oamSources, game.display.sheet, simTicks, tiles, sprites,
                                paletteIndex, hidden);
```

### Luigi's raised arms

With his arms up, the lower part of the big Luigi's arm is on the head's lower tile, down its left edge beside the bottom of his face. With the head left out under the icon, that part of the arm goes with it. So while Luigi's arms are up beside an icon that wears shoulders, a picture of it alone is drawn where that tile was, on both sides. His hands are whole without the head's tiles.

```cpp
// src/render/raised_arm_pixels.h
using RaisedArmPixels = std::array<std::uint8_t, 64>;           // 8 x 8, a shade a pixel or kTransparentPixel
using RaisedArmMask   = std::array<std::string_view, 8>;       // '#' the arm's, '.' the face's
constexpr RaisedArmPixels raisedArmFromTile(const SheetTile& tile) noexcept;
std::optional<RaisedArmPixels> raisedArmFromSheet(const retropp::LoadedImage& sheet);
```

**The picture is made from the head's lower tile**: the fourth part of `JUMPING_LARGE_LUIGI_2`, on the link-cable sheet, so no picture of the cartridge's is in a source file; only which of its pixels are the arm is. `raisedArmFromTile` starts with every pixel transparent; a pixel `kLuigiRaisedArmMask` marks takes the tile's pixel, its dark shade drawn in the light one, and stays transparent where the tile holds its lightest shade. The mask marks 28 pixels: the left column down the tile, widening to the full width over its last two rows. `raisedArmFromSheet` reads the tile through `linkCableTile` and answers nothing when it does.

**It is saved and loaded as the hand is**: `assets/gfx/default/luigi-raised-arm.png`, loaded into `TileAtlas::luigiRaisedArm`, one 8 × 8 asset with `kTransparentPixel` its one hole. Without it that part of the arm is not drawn.

**Where and when they are drawn.** `WinnerRaisedArms` draws two sprites of that one picture, through the icon's palette: one at the icon's x on the second row of the body's tiles, where the left half's lower head tile is, and the same picture mirrored beside it, where the right half's is. Each takes the depth of the object it stands for, 36 and 28, so the icon is over them and the shoulders under. They are keyed `2p-arm-winner-left-<y>` and `2p-arm-winner-right-<y>`. The objects they stand for are among the head's four, which `winnerHeadObjects` already leaves out. `WinnerRaisedArms` answers nothing with the arms down, on Mario, when `wearsShoulders` is false, or with no picture loaded.

## Gotchas

- **Ask whether there is a name before reading it.** `PlayerProfile::name` is an optional, and `usernameText` takes the username inside it. A stored or written name goes through `usernameFrom`, so a name of spaces never counts as one.
- **The figures belong to the records.** Erasing the statistics or the achievements from the settings screen changes what the profile shows, and nothing in the profile's document does.
- **The figures on a card are the pairing's.** They are sent once, so a match that raises the other player's score does not move them until the two pair again.
- **Hidden one-player figures arrive as zeros.** Read `LinkedProfile::singlePlayerShown` before showing them; a zero on a profile that hides them is no count at all.
- **Hide My 1P Stats is read as the profile is sent.** Changing it while two copies are paired does not reach the other copy until the two pair again.
- **What is on the canvas is not the icon until `save`.** It is the screen's own state, so the reset chord and opening the editor again both discard it.
- **The canvas's palette is not the Palette setting.** It starts as the player's and is never written back.
- **Looking at the face does not make it an icon.** A canvas nobody has drawn on equals what the editor opened on, so `save` has nothing to do and `iconEdited` stays false.
- **`naming` means nothing outside `EDIT_PROFILE` and `USERNAME_REQUIRED`.** Ask `profileNaming`, which checks the state too.
- **A library icon is the player's own once taken.** `iconEdited` does not say whether an icon was drawn or chosen; `libraryHolds` does, by its pixels.
- **A set can be empty.** With no gameplay sheet to read the built-in set has nothing to offer, and the custom one has nothing until the player keeps an icon. An empty set's grid is one page with no icons and no brackets.
- **There is no limit, so there are pages.** The cursor is an index across every page, and the page drawn is the one that holds it; a page arrow click and Up and Down across a page's edge only move the cursor.
- **An import asks first over a canvas not saved, either way.** `icon editor` replaces the canvas, as a step, and `icon library` leaves the editor; both ask, as `exit` does, before what is on the canvas and not saved is replaced or left.
- **A drawing kept in the custom library is replaced without asking.** It can be taken back from there; only a drawing neither library holds is asked about.
- **Deleting a kept icon leaves the profile's icon alone.** The player keeps it; it is then a drawing no library holds, and a later pick over it asks first.
- **The file dialog is polled, never waited on, inside the run loop.** Waiting on it would stop the frame; the first-start picker waits only because nothing else is running yet.
- **An import is a step, and comes with the menu down.** `undo` takes it back from the canvas; the icon it kept stays in the library.
- **An exported icon's greys are not the winner pictures'.** `kIconFileGreys` is what a picture program shows; `kWinnerPicturePaletteGreys` is the game's.
- **A path typed without `.png` gets one.** `withPngSuffix` adds it to whatever else the name ends in, so `mine.gif` is written as `mine.gif.png`. A content URI is written as it is, since another name would be another document.
- **A chosen file is opened through SDL, never the standard library.** On Android the dialog answers with a content URI, which `std::ifstream` and `std::ofstream` cannot open.
- **The kept icons' sheets follow the icons, not the screens.** Every change to `CustomIcons` goes through the host's closure, which saves the document and calls `syncCustomIconSheets`; a change that skips it leaves the grid drawing stale sheets.
- **An icon's sheet has to be uploaded before a frame asks for it.** The two-player screens leave the face out when a side has an icon of its own, and `ProfileIcon` draws nothing with no upload, so the boxes would be empty. The host uploads the player's own when it is loaded or saved, and the other player's on the tick it arrives.
- **The document is a fixed length.** A change to its shape needs a new `kProfileSchemaVersion` and a migration from the one before, as the settings' does ([settings.md](settings.md#the-save-document)).
- **A transparent pixel is not the lightest shade.** The two look alike on a light background and nowhere else: the lightest covers what is under the icon, transparent shows it. Erasing on the canvas lays down transparent.
- **The shoulders are only worth drawing under an icon with transparent pixels.** The icon covers their top half, and an icon with none covers that half whole; their bottom half shows under it either way.
- **A deleted shoulders, raised-hand or raised-arm picture comes back on the next start**, made from the extracted art. Changing what one looks like is a change to `shouldersFromFace`, `raisedHandFromTile`, `raisedArmFromTile` or their tables, never to the saved file. A picture already saved is not made again, so delete it to see such a change.
- **The raised hands are Mario's and the raised arms Luigi's.** Luigi's hands are whole without his head's tiles; Mario's arms are.
- **Luigi wears a different picture of his shoulders with his arms up.** With no arms-up picture loaded he wears none in that pose, and his standing ones still stand.

## Where to change things

| To change | Edit |
|---|---|
| What a profile holds | `PlayerProfile`, `encodeProfile` / `decodeProfile` and the schema version in `src/state/player_profile.{h,cpp}` |
| What crosses to the other player | `LinkedProfile` and `linkedProfile` in the same files, and `ProfileFrame` in `src/systems/link_transport.{h,cpp}` with `kLinkWireVersion`, raised |
| What a player card shows | `PlayerCard` in `src/render/components/player_card.cpp`; where it stands, `kCardLayout` in `src/render/screens/connect/layout.h` |
| Where a username or an icon goes on the two-player screens | `src/systems/two_player_names.{h,cpp}` for the names in the map and every place, `src/render/two_player_names.{h,cpp}` for what is drawn |
| How long a username is | `kUsernameLength` in `src/state/player_profile.h`, which the document's length, the wire's frame, the name screen, the height screen's plates and the layouts' checks follow; raise the schema version and `kLinkWireVersion` with it |
| The characters a name takes | `kNameWheel` in `src/systems/text_field.h`, which a rotation's name shares, and `nameCharOf` in `src/state/player_profile.cpp`, which reads a stored one |
| Which figures a profile shows, or where they come from | `profileFigures` in `src/systems/profile_figures.cpp`, and each page's rows, `pageRows` in `src/render/screens/profile/screen.cpp` |
| The Profile screen's pages, or their order | `ProfilePage` and `profilePagePlace` in `src/render/screens/profile/profile_state.h`, and `pageWord` in its `layout.h` |
| What another player's profile shows | `subjectOf` in `src/render/screens/profile/screen.cpp`; which seat it is and the role's face, the profile branch in `src/main.cpp` |
| What another player's profile does, and when it returns to the Room menu | `openProfileOf` and `profileScreen` in `src/render/screens/profile/profile.cpp`, and `roomEventWaiting` in `src/render/screens/room/room_screens.cpp` |
| Which figures Hide My 1P Stats keeps back | `linkedProfile` in `src/state/player_profile.cpp`; the setting is `Settings::hideSinglePlayerStats` in `src/state/settings.h` |
| The words and positions, the notice's among them | `src/render/screens/profile/layout.h`; the connection menu's are in `src/render/screens/connect/layout.h` |
| The rows and what each press does | `EditProfileRow` in `src/render/screens/profile/profile_state.h`, and the dispatch tables in `src/render/screens/profile/profile.cpp`, `src/render/screens/icon_library/icon_library.cpp` and `src/render/screens/icon_editor/icon_editor.cpp` |
| When a username is asked for | the two-player branch of `handleTitleInput` in `src/systems/title_screens.cpp`, and the query in `src/main.cpp` |
| Where a finished name goes | `leaveNaming` in `src/render/screens/profile/profile.cpp` |
| Which icons the built-in library holds | `libraryIcons` in `src/render/icon_library.cpp` |
| How many icons a page shows, and where they and the page arrows stand | `kLibraryColumns`, `kLibraryRows` and the constants after them in `src/render/screens/icon_library/layout.h`, which the mouse is read through too; the arrows are placed from the grid by `kPageArrowGap`, and `kPageArrowReach` widens where a click finds them |
| The kept icons' document | `encodeCustomIcons` / `decodeCustomIcons` and `kCustomIconsSchemaVersion` in `src/state/custom_icons.{h,cpp}`; a change of shape raises the version and registers a migration in `loadCustomIcons` |
| The sets screen's rows and words | `kBuiltInWord`, `kCustomWord`, `setRowY` and `setRowAt` in the library's `layout.h`, which reads the edit profile menu's columns and pitch |
| Where an import goes, and the question's words | `importWhereFrame` in the editor's `icon_editor.cpp`; `kImportWhereLine`, `kImportToEditorWord` and `kImportToLibraryWord` in its `layout.h` |
| The editor menu's pages, and which rows are on each | `IconMenuRow`, `IconMenuPage` and `pageOf` in the editor's `icon_editor_state.h`; their words and places, `menuRowY` and the page arrows in its `layout.h` |
| What a tool does, or which tools there are | `applyIconTool` and `IconTool`; a new tool is also a `SidebarItem`, in the same order, with its art |
| Where the canvas and the sidebar stand, or how big a pixel of the icon is | `src/render/screens/icon_editor/layout.h`, which the mouse is read through too |
| What the controls page says | `kHelpRows` in the editor's `layout.h`, which checks that each row fits |
| The sidebar's pictures | `kPencilArt`, `kDropperArt`, `kFillArt`, `kPaletteArt`, `kGridArt` in `src/render/glyph_extras.h`; the parts that take a color are `kPaletteDots` and `kPaintSpans` in the editor's `layout.h`, which checks they cover no ink |
| How many steps can be undone | `kIconHistoryDepth` in the editor's `icon_editor_state.h`; each step kept is 256 bytes |
| How strong the pixel grid is | `kGridAlpha` in the editor's `layout.h`; its tile is `kGridTileArt` in `src/render/glyph_extras.h` |
| What the editor opens on for a player with no icon | `IconEditorWiring::unpaintedIcon` in `src/main.cpp` |
| Which menu rows are dimmed and stepped over | `connectMenuRowSelectable` in `src/render/screens/connect/connect.h`; the editor's menu dims and never steps over, through `iconMenuRowCanAct` in its `icon_editor.cpp` |
| The file dialogs' titles and file types | the `openFile` closure and `kIconFileFilters` (PNG alone) in `src/main.cpp` |
| How an icon is written and read as a PNG | `kIconFileGreys`, `iconPng` and `iconFromPng` in `src/assets/icon_file.{h,cpp}` |
| How the chosen file is opened, read and written | `readIconFile`, `writeIconFile` and `withPngSuffix` in `src/assets/icon_file.cpp` |
| The import notice's words | `kImportFailedLines` in the editor's `layout.h`, which checks that the first fits; where they stand is `WarningNotice`'s (`src/render/components/warning_notice.h`) |
| How a transparent pixel is shown on the canvas | `kTransparentCell`, `kCheckerSide` and `kCheckerColors` in `src/render/solid_cells.h`; the cursor's ring, `ringColor` in the editor's `canvas.cpp` |
| What the shoulders look like | `kMarioShouldersArt`, `kLuigiShouldersArt`, `kLuigiArmsUpShouldersArt` and `shouldersFromFace` in `src/render/shoulders_pixels.h`; which picture a pose wears, `shouldersArt` there and `WinnerShoulders` in `src/render/two_player_names.cpp`; the saved file's palette, `kWinnerPicturePaletteGreys` in `src/assets/winner_pictures.h` |
| What Mario's raised hand looks like | `kMarioRaisedHandArt` and `raisedHandFromTile` in `src/render/raised_hand_pixels.h` |
| What Luigi's raised arm looks like | `kLuigiRaisedArmMask` and `raisedArmFromTile` in `src/render/raised_arm_pixels.h` |
| Where the raised hands and arms stand, and when | `WinnerRaisedHands`, `winnerHandObjects` and `WinnerRaisedArms` in `src/render/two_player_names.cpp` |
| Where the shoulders and the icon stand on the winner, or how deep | `kMarioHeadDrop`, `kLuigiHeadDrop`, `kShouldersBelowIcon` and the three depths in `src/render/two_player_names.h` |
| Which icons wear no shoulders | `IconLibrary::wearsShoulders`, set in `loadIconLibrary` (`src/render/icon_library.cpp`) |

## Build and test

```
cmake --build build
ctest --test-dir build -R '^PlayerProfile\.|^CustomIcons\.|^ProfileScreens\.|^IconLibrary\.|^IconEditor\.|^IconFile\.|^ProfileIcon\.|^YesNoQuestion\.|^PlayerCard\.|^TwoPlayerNames\.|^WinnerShoulders\.|^WinnerRaisedHands\.|^WinnerRaisedArms\.'
```
