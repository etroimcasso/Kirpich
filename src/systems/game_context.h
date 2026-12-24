#pragma once

// The game's whole in-memory image as one aggregate: the game's mutable state structs, plus this
// tick's joypad snapshot. Every state handler the main loop dispatches to
// receives a GameContext& and reads or writes through it — it is the single argument that carries
// the game's state into and out of a frame.
//
// The aggregate owns its members by value: default construction is boot (each struct applies its own
// boot law), and value semantics make it trivial to snapshot and compare in tests. It holds only
// state — no engine types beyond the action set JoypadState already carries, no virtual machine, no
// renderer, no audio driver, no network link. Systems that need those receive them separately.
// The one audio member, audioCues, is the game's half of the game-to-driver interface (the cue
// mailbox a handler writes and the audio tick drains); the hosted sound driver's own working RAM has
// no member here by design — it lives on the VM side, not in the game's state image (see
// docs/contracts/audio-state.md).

#include <functional>

#include <kirpich/game_state.h>

#include "render/screens/connect/connect_state.h"
#include "render/screens/dmg_screen/dmg_screen_state.h"
#include "render/screens/first_launch/first_launch_state.h"
#include "render/screens/get_ready/get_ready_state.h"
#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/screens/icon_library/icon_library_state.h"
#include "render/screens/palette_editor/palette_editor_state.h"
#include "render/screens/palette_rotation/rotation_screen_state.h"
#include "render/screens/palette_settings/palette_settings_state.h"
#include "render/screens/profile/profile_state.h"
#include "render/screens/room/room_screen_state.h"
#include "render/screens/rotation_editor/rotation_editor_state.h"
#include "state/achievement_notice_state.h"
#include "state/achievement_state.h"
#include "state/achievements_screen_state.h"
#include "state/controls_screen_state.h"
#include "state/demo_state.h"
#include "state/display_settings_state.h"
#include "state/display_state.h"
#include "state/engine_state.h"
#include "state/game_flow_state.h"
#include "state/high_score_state.h"
#include "state/link_state.h"
#include "state/multiplayer_state.h"
#include "state/playing_field_state.h"
#include "state/room_state.h"
#include "state/screen_ui_state.h"
#include "state/selection_screens_state.h"
#include "state/sprite_renderer_state.h"
#include "state/stats_state.h"
#include "systems/audio_cues.h"
#include "systems/input.h"
#include "systems/oam_source.h"

namespace kirpich::systems {

struct GameContext {
    EngineState         engine;          // $C000 gameplay globals
    GameFlowState       flow;            // HRAM game-flow block (dispatch index, timers, selections)
    PlayingFieldState   field;           // $C800 board + $C400 attack row
    SpriteRendererState spriteRenderer;  // $C200 sprite-object array
    MultiplayerState    multiplayer;     // link-cable HRAM
    LinkState           link;            // the cable itself: shift register, interrupt enable, queued bytes
    DemoState           demo;            // attract-mode demo HRAM
    HighScoreState      highScores;      // top-score tables + entry bytes
    DisplayState        display;         // which tile art the background draws through
    ScreenUiState       screens;         // the port's own screens (no cartridge counterpart)
    StatsState          stats;           // what has been played, per difficulty combination
    AchievementState    achievements;    // what has been earned, and this round's observations

    // The achievements screen's own state - which section page is up, where its cursor is, which
    // badge is open. Its own struct rather than more fields on ScreenUiState: that screen owns its
    // whole state space in one place (see state/achievements_screen_state.h).
    AchievementScreenState achievementScreen;

    // The one-player selection screens' own state - whether the mouse is here, for their two arrows. The choices
    // themselves are the cartridge's, on `flow` (see state/selection_screens_state.h).
    SelectionScreensState selectionScreens;

    // The Display settings screen's own state - which of its rows the cursor is on. The settings it
    // edits are the player's and live outside the game state (see state/display_settings_state.h).
    DisplaySettingsState displaySettings;

    // The DMG screen's own state - which row the cursor is on and where the preview's slider is. The
    // switches it edits are the player's and live outside the game state (see
    // render/screens/dmg_screen/dmg_screen_state.h).
    DmgScreenState dmgScreen;

    // The Controls screen's own state - which cell the cursor is on and whether the screen is waiting
    // for a press. The bindings it edits are the player's and live outside the game state (see
    // state/controls_screen_state.h).
    ControlsScreenState controlsScreen;

    // The Palette settings screen's own state - whether the mouse is over the picture. The palette it chooses is the
    // player's and lives outside the game state (see render/screens/palette_settings/palette_settings_state.h).
    PaletteSettingsState paletteSettings;

    // The palette editor's own state - which row and channel the cursor is on, which preset the
    // actions name, whether a value is being entered, which question is up and whether the held
    // preview is showing. The palettes it edits
    // are the player's and live outside the game state (see
    // render/screens/palette_editor/palette_editor_state.h).
    PaletteEditorState paletteEditor;

    // The rotation screen's own state - which row the cursor is on, whether the held preview is up
    // and which level it shows. The rotations it chooses among are the player's and live outside the
    // game state (see render/screens/palette_rotation/rotation_screen_state.h).
    RotationScreenState rotationScreen;

    // The rotation editor's own state - which row and level cell the cursor is on, which preset the
    // actions name, whether a level's number is entered and where it stands, whether the name screen
    // is up and what has been typed, which question is up and whether the held preview has taken the
    // screen. The rotations it edits are the player's and live outside the game state (see
    // render/screens/rotation_editor/rotation_editor_state.h).
    RotationEditorState rotationEditor;

    // The connect screens' own state - which row each screen's cursor is on, the address and password
    // fields, the host's mode, what the screen is doing and the host a search found. The link itself is
    // the host's and lives outside the game state (see render/screens/connect/connect_state.h).
    ConnectState connect;

    // The room this copy is in - who is seated and where, this copy's own seat, the match starting or just
    // ended, and who has left. The room itself is the host's and lives outside the game state (see
    // state/room_state.h and systems/room/room.h).
    RoomState room;

    // A room's screens' own state - how far the lobby's roster is scrolled, how this copy's last match ended,
    // and where the next match's handshake stands (see render/screens/room/room_screen_state.h).
    RoomScreenState roomScreen;

    // The countdown before a two-player round - the number it shows and how long it has shown it (see
    // render/screens/get_ready/get_ready_state.h).
    GetReadyState getReady;

    // The profile screens' own state - which row the edit profile menu's cursor is on, whether the name
    // screen is up and what has been written on it, and whether the menu is asking to reset the icon. The
    // profile itself is the player's and lives outside the game state (see
    // render/screens/profile/profile_state.h).
    ProfileScreenState profileScreen;

    // The icon editor's own state - the canvas being drawn and what it held when last saved, where the
    // cursor is and the shade it carries, the tool, which side has the focus, the palette the canvas is
    // shown under, whether its pixel grid is drawn, the steps that can be undone and redone, and whether the
    // Start menu, one of its questions, a file row's dialog or notice, or the controls page is up, with the
    // page and row the menu is on. The icon it edits and the icons the player keeps are the player's and live
    // outside the game state, and so does the dialog itself (see render/screens/icon_editor/icon_editor_state.h).
    IconEditorState iconEditor;

    // The icon library's own state - which library the grid shows, whether the cursor is on the selector that
    // chooses it or on an icon, and the question the screen is asking, if any. The game's own faces are the
    // host's, and the icons the player has kept and the one a pick replaces are the player's; all of them live
    // outside the game state (see render/screens/icon_library/icon_library_state.h).
    IconLibraryState iconLibrary;

    // The first-launch screen's own state - which preset the cursor is on. What the preset sets is the
    // player's settings, which live outside the game state (see
    // render/screens/first_launch/first_launch_state.h).
    FirstLaunchState firstLaunch;

    // The end-of-round notice's own state - what a finished round just earned and has still to show,
    // and where it was going when the notice took the frame (see state/achievement_notice_state.h).
    AchievementNoticeState achievementNotice;

    JoypadState joypad;                // this tick's held/pressed snapshot
    AudioCues   audioCues;               // the frame's pending audio cues (game -> driver mailbox)

    // Not machine state: a record of what the renderer drew into each object-buffer entry, so the
    // render bridge can tell one frame's objects from the last frame's. See systems/oam_source.h.
    OamSourceTable oamSources;

    // Whole-image reset — every member returns to its own boot state. This is the cold-boot reset,
    // not the soft-reset chord: the original's soft reset preserves the top-score tables (its init
    // path enters below the work-RAM-bank-1 clear), so softReset (systems/boot.h) keeps what that
    // reset keeps around this one. The port also fills highScores from disk at startup after
    // construction (top scores persist across launches); that load is bootGame's, not part of this
    // reset.
    void reset() { *this = GameContext{}; }

    friend bool operator==(const GameContext&, const GameContext&) = default;
};

// Whether heart mode governs the round on screen. Heart mode is a persistent title-screen toggle in
// this port (the cartridge armed it transiently, by a held button at the moment of Start, so its
// attract demo never inherited it). The demo, though, runs the same round pipeline a player does, and
// its recordings assume normal gravity — playing them faster tops the field out, which loses a demo
// that is meant never to lose. So a round belongs to heart mode only when it is a real round, not an
// attract demo. The toggle itself is left set, so it survives a demo and greets the player as they
// left it; only the round's difficulty ignores it while a demo is running.
[[nodiscard]] inline bool heartModeActive(const GameContext& game) noexcept {
    return game.flow.heartMode != 0 && game.demo.activeDemo == ActiveDemo::NONE;
}

// How a finished round leaves. Called at the points a round truly ends - the game-over screen's exit
// and the rocket scene's exit - once the round's numbers are final and any bonus scene has run. It is
// handed the state the caller was about to go to and returns the state to go to instead, so a
// consumer can put a screen between the round and its destination without either handler knowing what
// that screen is. The achievement round-end check and the end-of-round notice hang off this; the host
// supplies the closure, and an unset seam sends the player to the destination unchanged.
using RoundExit = std::function<GameState(GameContext& game, GameState destination)>;

}  // namespace kirpich::systems
