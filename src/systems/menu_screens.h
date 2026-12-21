#pragma once

// The pre-game selection screens: the config screen and the game-type, music-type, and difficulty
// pickers a player moves through before a round starts. Each screen is one game state — the frame
// dispatcher runs its handler once per frame — so these are free functions on GameContext, the same
// shape as the piece, line-clear, and scoring systems; they own no state of their own.
//
// The flow: the config screen (initConfigScreen) lays out the game-type and music-type cursors and
// hands off to game-type selection (selectGameType); Confirm there moves to music selection
// (selectMusicType), Start to the chosen difficulty screen. The Type A difficulty screen
// (initTypeADifficultyScreen -> selectTypeALevel) picks a starting level; the Type B one
// (initTypeBDifficultyScreen -> selectTypeBLevel -> selectTypeBHeight) picks a level and a starting
// garbage height. From a level/height picker, Start (and Confirm, on Type B) begins the game by
// entering the init-game state, and Back steps back through the flow. A handful of shared helpers do
// the repeated work: placing and blinking a cursor, loading a screen's cursor sprites, clearing the
// object buffer, and turning a music-type choice into an audio cue. The exact per-screen input laws,
// grid geometry, cursor placement, and transitions — with source line anchors — are in
// docs/contracts/menu-screens.md.
//
// What these do NOT do: draw anything. Loading tiles and tilemaps, turning the screen on, and
// compiling the cursor slots into the display are the renderer's job; the handlers only mutate the
// sprite-object slots, the object buffer, the audio cue mailbox, and the game-flow selections and
// state. The top-score refresh each difficulty screen performs is a seam (TopScoresRefresh) the
// top-score system fills through the installer.
//
// Every selection screen also takes the mouse, read off the joypad snapshot ahead of the buttons; what
// a click does is under § The mouse below.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

#include <kirpich/game_state.h>
#include <kirpich/music_type.h>
#include <kirpich/sprite_id.h>
#include <retropp/geometry.h>  // IntRect

#include "data/misc.h"           // SpriteCoordinate
#include "data/scene_sprites.h"  // SceneSprite
#include "state/sprite_renderer_state.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// The seam each difficulty screen calls to restage the on-screen top-score table
// (Update{TypeA,TypeB}TopScores). The rows it stages are consumed by the renderer, so a screen that
// leaves it empty still runs correctly; the top-score system installs the real refresh, one per game
// type, through installMenuScreenHandlers. Tests pass a probe to confirm it fires at the right point.
using TopScoresRefresh = std::function<void(GameContext&)>;

// ── Room for a third section ──────────────────────────────────────────────────────────────────────
//
// The config screen ships with two sections, game type and music type, and two blank rows between
// them. Moving the game-type box up a row and the music-type box down a row opens four, which is
// where a third one goes — a mode a player picks per round, alongside the two the cartridge offers.
//
// The section itself is drawn as SPRITES (src/render/config_section.h) and is never written into a
// map. A box in this screen's style is FIVE rows of art and the gap is four, so it is placed by pixel
// rather than by cell: half a row high, easing four pixels into the empty space above and below. A
// cell cannot do that — it sits on the grid and holds one tile.
//
// The layout below is the half of it the simulation owns, because moving the boxes moves the cursors
// that point into them.
//
// NOTHING INSTALLS THE SECTION TODAY. It is compiled and inert: no caller passes `showSection`, so it
// reads false everywhere, and nothing writes SELECT_MODE_OPTION, so its handler never runs. This is
// the SECTION only — the game-type grid below is a different thing and is live; see `showGrid`.
//
// A choice that wants the section wires four things:
//   1. a settings row that opens a mode screen (systems/mode_screen.h), for the enable;
//   2. a `showSection` seam passed to installMenuScreenHandlers, answering that enable;
//   3. three strings — a title and two labels — handed to render::configSectionSprites from the
//      render loop while the config screen is up;
//   4. whatever the choice means, read off ScreenUiState::modeOptionRight at the round's init.
//
// A choice between more than two game TYPES does not need any of it: that is the grid, which grows the
// game-type box into the same blank rows using background cells and the screen's own art.

// How far each box moves, in cells, and what that is worth in object coordinates — a cursor moves
// with the box it points into.
inline constexpr std::size_t  kConfigSectionShiftRows   = 1;
inline constexpr std::uint8_t kConfigSectionShiftPixels = 8;

// The rows the move opens, and the art that goes in them.
inline constexpr std::size_t kConfigSectionGapFirstRow = 6;
inline constexpr std::size_t kConfigSectionGapRows     = 4;
inline constexpr std::size_t kConfigSectionRows        = 5;

// Where the section's first row of art starts, in viewport pixels. Centred on the gap, which puts it
// half a row above the first blank row and half a row below the last.
inline constexpr int kConfigSectionTop =
    static_cast<int>(kConfigSectionGapFirstRow) * 8 -
    (static_cast<int>(kConfigSectionRows) - static_cast<int>(kConfigSectionGapRows)) * 8 / 2;

// Re-lay the config screen with room for the section: the game-type box a row up, the music-type box
// a row down, and the four rows between them left as the screen's own blank interior.
//
// The two boxes are copied from the stored screen rather than moved within the map, so the result is
// the same whether or not the map already held the vanilla layout.
void layOutConfigSection(BackgroundMap& map);

// ── State handlers ────────────────────────────────────────────────────────────────────────────────

// Three of these take `showSection`, read per frame through the installer's seam. With it false the
// screen and the walk are the cartridge's, cell for cell and state for state; with it true the screen
// grows the third section between its two boxes and the walk passes through it. It defaults to false,
// so a caller that wires nothing gets the cartridge's screen.

// GameState_08 — the config screen. Turns the cable off for one-player play - the serial interrupt
// disabled, the shift register emptied (LinkState) - and runs the shared body below.
void initConfigScreen(GameContext& game, bool showSection = false, bool showGrid = false);

// GameState_08 .loadTiles — the config-screen body: clear the object buffer, load the two cursors,
// place the music-type and game-type cursors, cue the music, and enter game-type selection. Split out
// because the demo-start and two-player paths enter here directly.
void loadConfigScreenBody(GameContext& game, bool showSection = false,
                          bool showGrid = false);

// GameState_0E — game-type selection. Left picks Type A, Right picks Type B; Confirm advances to the
// third section when there is one and to music selection otherwise, Start to the chosen difficulty
// screen.
void selectGameType(GameContext& game, bool showSection = false, bool showGrid = false);

// GameState_0F — music-type selection: a 2x2 grid over the four music choices. Start / Confirm advance
// like the game-type screen; Back steps back one section (one-player) or is inert (two-player).
// `showGrid` is the game-type box's shape, which a click on that box reads to find the type clicked.
void selectMusicType(GameContext& game, bool showSection = false, bool showGrid = false);

// GameState_10 — init the Type A difficulty screen: load the level cursor, place it at the current
// level, refresh the top scores, and enter level selection (or name entry if a top score was earned).
void initTypeADifficultyScreen(GameContext& game, const TopScoresRefresh& refresh = {});

// GameState_11 — Type A level selection: a 2x5 grid over levels 0-9. Start / Confirm begin the game;
// Back returns to the config screen (without unhiding the cursor — the Type B pickers differ).
void selectTypeALevel(GameContext& game, const TopScoresRefresh& refresh = {});

// INIT_TYPE_C_DIFFICULTY — init the Type C difficulty screen. The Type B screen with two words
// changed: it names Type C, and its right-hand box is labelled "rise". One digit cursor is loaded, for
// the level box; the rise box is walked by a render-layer highlight instead, because a rise is a
// two-glyph value and a cursor slot carries one glyph (src/render/type_c_difficulty.h).
void initTypeCDifficultyScreen(GameContext& game, const TopScoresRefresh& refresh = {});

// TYPE_C_LEVEL_SELECTION — Type C level selection: a 2x5 grid over levels 0-9, writing typeCLevel.
// Start begins the round, Confirm goes on to the rise picker, Back returns to the config screen.
void selectTypeCLevel(GameContext& game, const TopScoresRefresh& refresh = {});

// TYPE_C_RISE_SELECTION — Type C rise selection: a 2x3 grid over the six rise values, writing
// typeCRise as an index. Start / Confirm begin the round; Back returns to level selection.
void selectTypeCRise(GameContext& game, const TopScoresRefresh& refresh = {});

// ── Where the rise values go ──────────────────────────────────────────────────────────────────────
//
// The stored box's own compartments, in background cells: three across, two down. The Type C init
// blanks them, because the values that go there are two glyphs each and are drawn over the box by the
// render layer (src/render/type_c_difficulty.h), which reads these to place them.
inline constexpr std::size_t kRiseValueRows[] = {6, 8};
inline constexpr std::size_t kRiseValueCols[] = {13, 15, 17};

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────
//
// Every selection screen takes the mouse ahead of its buttons, and only on a frame its left button is
// pressed over the picture or its right button is pressed there; moving the mouse alone does nothing. A
// left click on a choice is the press that choice stands for:
//
//   - on a choice of the section the cursor is in but not on the cursor, it is that section's move to
//     it - the same write, the same TINK, the same top-score refresh and, on the music screen, the same
//     change of music;
//   - on the cursor's own choice, it does nothing on the one-player screens, whose way on is the forward arrow
//     (§ The arrows); on the two-player screens it is Start, as A is;
//   - on a choice of the screen's other section (the music box from the game type and back, the height
//     or rise box from the level and back), it goes to that section as Confirm or Back does and makes
//     the move there, so the cursor lands on the choice clicked;
//   - anywhere else, and on a wall or the game-type grid's empty cell, it does nothing.
//
// The right button is Back wherever B is Back: on every one-player screen, from the game type to the
// title screen included; on the two-player screens, where B does nothing, it does nothing. The one-player
// screens also have a back and a forward arrow (§ The arrows).
//
// A choice is found where its cursor would be drawn, so the screens carry no geometry of their own for
// the mouse: the coordinate tables the cursors are placed from, and the sprites they draw.

// The box a cursor sprite covers when it stands at `at`: every tile it draws, in pixels of the Game Boy's
// screen. A digit cursor covers its one cell; a label cursor (a game type, a music choice) its whole word.
[[nodiscard]] retropp::IntRect cursorArea(SpriteCoordinate at, SpriteId sprite);

// The choice among `coords` whose cursor - `sprite` standing on it - covers the pixel (x, y), or nothing.
// Every digit sprite has one shape and every label sprite another, so a table's first sprite serves for
// all of its choices.
[[nodiscard]] std::optional<std::uint8_t> cursorChoiceAt(std::span<const SpriteCoordinate> coords,
                                                         SpriteId sprite, int x, int y);

// The music choice whose cursor covers the pixel (x, y) on the config screen, or nothing. With the third
// section shown the music box is a row lower, and so is each choice.
[[nodiscard]] std::optional<MusicType> musicTypeAt(int x, int y, bool showSection = false);

// ── The arrows ────────────────────────────────────────────────────────────────────────────────────
//
// The one-player selection screens - the config screen's game-type and music boxes, and the difficulty screens'
// level, height and rise boxes - draw the shared back arrow at the top left and a forward arrow at the bottom
// right while the mouse is over the picture (SelectionScreensState::mouseHere, the back arrow's law,
// systems/back_button.h). The back arrow does what B does on the box being walked, as the right button does. The
// forward arrow is Start, with whatever the cursors are on - Type A and music A on a first visit, the boot's
// choices - and it grows and shrinks in place so the player sees it. On these screens a click on the cursor's own
// choice does nothing: the forward arrow is the way on. The two-player music and height screens draw neither
// arrow, and keep a click on the cursor's choice as their Start.

// Whether the one-player selection screens' arrows are up: one-player play, with the game-type, music, level,
// height or rise box being walked.
[[nodiscard]] bool selectionArrowsShown(const GameContext& game);

// The rise compartment under the pixel (x, y) on the Type C difficulty screen, as an index into
// kTypeCRiseValues, or nothing. Each compartment has the row its value is drawn on and the sixteen pixels
// its cell is centered in, which holds a two-digit value whole; neighbors share no pixel.
inline constexpr int kRiseChoiceLeftOfCell = 4;
inline constexpr int kRiseChoiceWidth      = 16;
[[nodiscard]] std::optional<std::uint8_t> riseChoiceAt(int x, int y);

// ── Where a difficulty screen names its mode ──────────────────────────────────────────────────────
//
// The heading in the screen's top-left corner. All three modes put it in the same six cells - the
// stored Type A and Type B screens hold "a-type" and "b-type" there, and the Type C init writes
// "c-type" over the screen it borrows - so the row, the column and the width serve any of them.
//
// The render layer reads these to place the heart-mode indicator beside the heading
// (src/render/heart_indicator.h) rather than against a number of its own.
inline constexpr std::size_t kDifficultyHeadingRow  = 1;
inline constexpr std::size_t kDifficultyHeadingCol  = 2;
inline constexpr std::size_t kDifficultyHeadingCols = 6;

// GameState_12 — init the Type B difficulty screen: two cursors (level and starting garbage height),
// each placed at its current value; then enter level selection (or name entry).
void initTypeBDifficultyScreen(GameContext& game, const TopScoresRefresh& refresh = {});

// GameState_13 — Type B level selection: a 2x5 grid over levels 0-9. Start begins the game, Confirm
// advances to the height picker, Back returns to the config screen.
void selectTypeBLevel(GameContext& game, const TopScoresRefresh& refresh = {});

// GameState_14 — Type B starting-height selection: a 2x3 grid over heights 0-5. Start / Confirm begin
// the game; Back returns to level selection.
void selectTypeBHeight(GameContext& game, const TopScoresRefresh& refresh = {});

// SELECT_MODE_OPTION — the third section, which sits between the game-type and music-type ones. Left
// and Right move between its two choices (ScreenUiState::modeOptionRight); Confirm goes on to music
// selection and Back returns to game-type selection, the sections either side of it; Start begins the
// game, as it does from either neighbour. The chosen label blinks, which is why nothing here draws —
// the section is a sprite layer and the blink is a flag the bridge reads.
void selectModeOption(GameContext& game);

// ── Shared helpers ──────────────────────────────────────────────────────────────────────────────

// PositionMusicTypeSprite — place the music-type cursor (slot 0) at the coordinate for the current
// music type and set its sprite to the music-type tile. playSfx cues the menu-move sound (the config
// and selection screens pass true; the two-player music screen's slave uses the no-cue entry). A music
// byte outside the four choices does nothing.
void positionMusicTypeSprite(GameContext& game, bool playSfx);

// SwitchMusic — map the music-type cursor value to a song cue (or the stop-all cue for "music off"). A
// music byte outside the four choices cues nothing.
void switchMusic(GameContext& game);

// UpdateDigitCursor — move a digit cursor (the given slot) to the coordinate for `index` and set its
// sprite to that digit. playSfx cues the menu-move sound (every selection and init caller passes true).
void updateDigitCursor(GameContext& game, std::size_t slot,
                       std::span<const SpriteCoordinate> coords, std::uint8_t index, bool playSfx);

// The blink half of ReadJoypadAndBlinkCursor: on the frames the frame timer reaches zero, toggle the
// cursor slot's visibility and reload the 16-frame blink interval. (The pressed snapshot the original
// reads in the same routine already lives on game.joypad.)
void blinkCursor(GameContext& game, std::size_t slot);

// LoadSprites — copy each scene record into consecutive sprite slots from slot 0, then hide the slot
// past the last (the terminator). All menu callers start at slot 0.
void loadSceneSprites(SpriteRendererState& renderer, std::span<const SceneSprite> sprites);

// ClearObjects — zero the whole 40-entry OAM staging buffer.
void clearOamObjects(GameContext& game);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install the twelve selection-screen handlers into their dispatch slots. The bare $09 slot keeps its
// default stub; the title and copyright states are installed by installTitleScreenHandlers
// (systems/title_screens.h).
//
// The three refresh seams are bound here because the eight handlers that take one are wrapped in this
// call. Each difficulty screen refreshes its own game type's table, the way the original binds them:
// `typeA` goes to the Type A init and level picker, `typeB` to the Type B init, level picker and
// height picker, `typeC` to the Type C init, level picker and rise picker. All three default to empty,
// so a build that installs only the menus still runs.
//
// `showSection` is asked once per frame by the three handlers that change with it. Absent reads as
// off, which is what leaves the cartridge's screen and its walk in place.
// `showGrid` is asked the same way, by the config screen, the game-type selector and the music selector
// (whose click on the game-type box finds the type clicked): with it on, the game-type box grows a second
// row of choices and the walk covers Type C. Absent reads as off, which
// leaves the cartridge's two-choice box and its left-right walk exactly as they are.
void installMenuScreenHandlers(GameStateDispatcher&           dispatcher,
                               const TopScoresRefresh&        typeA = {},
                               const TopScoresRefresh&        typeB = {},
                               const std::function<bool()>&   showSection = {},
                               const std::function<bool()>&   showGrid = {},
                               const TopScoresRefresh&        typeC = {});

}  // namespace kirpich::systems
