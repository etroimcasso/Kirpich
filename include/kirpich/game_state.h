#pragma once

// The main loop's state ID. Every frame, MainLoop reads this byte and jumps through a 55-entry
// pointer table to the handler for the current state; the handler runs one frame's worth of that
// state and may write a new value here to transition. The first 54 values below are the labeled
// handlers (upstream GameState_00..GameState_35, contiguous $00..$35); the values from $40 are the
// port's own screens, which the cartridge has no counterpart for.
//
// The values are transcribed from the dispatch table; the names are port-authored from the
// upstream jump-table comments, because the disassembly labels carry no name beyond their hex
// index. A handful of states the disassembler could not explain keep an index-based name
// (STATE_09_UNUSED, STATE_0C_UNKNOWN). tests/test_core_enums.cpp drift-checks these values against
// the parser-scanned fixture (tests/fixtures/core_enums_expected.h).
//
// The pointer table has a 55th slot at index $36 that holds a raw address ($27EA), not a handler.
// It is a dispatch over-read, not a state, and has no enumerator here.

#include <cstdint>

namespace kirpich {

enum class GameState : uint8_t {
    NORMAL_GAMEPLAY          = 0x00,  // Normal gameplay
    INIT_GAME_OVER           = 0x01,  // Init game over
    BURAN_LIFTOFF            = 0x02,  // Buran liftoff
    BURAN_RISING             = 0x03,  // Buran rising
    GAME_OVER_SCREEN         = 0x04,  // Game over screen
    TYPE_B_VICTORY_JINGLE    = 0x05,  // Type B victory jingle
    INIT_TITLE_SCREEN        = 0x06,  // Init title screen
    TITLE_SCREEN             = 0x07,  // Title screen
    INIT_TYPE_SELECTION      = 0x08,  // Init Game Type / Music Type selection screen
    STATE_09_UNUSED          = 0x09,  // upstream: "just points to a random RET... what?"
    INIT_GAME                = 0x0A,  // upstream: "Init game?"
    INIT_TYPE_B_SCOREBOARD   = 0x0B,  // Init Type B scoreboard
    STATE_0C_UNKNOWN         = 0x0C,  // upstream: "?"
    GAME_OVER_CURTAIN        = 0x0D,  // Game over curtain
    SELECT_GAME_TYPE         = 0x0E,  // Select Game Type
    SELECT_MUSIC_TYPE        = 0x0F,  // Select Music Type
    INIT_TYPE_A_DIFFICULTY   = 0x10,  // Init Type A difficulty selection
    TYPE_A_LEVEL_SELECTION   = 0x11,  // Type A level selection
    INIT_TYPE_B_DIFFICULTY   = 0x12,  // Init Type B difficulty selection
    TYPE_B_LEVEL_SELECTION   = 0x13,  // Type B level selection
    TYPE_B_HEIGHT_SELECTION  = 0x14,  // Type B start height selection
    ENTER_TOP_SCORE          = 0x15,  // Entering topscore for either game type
    INIT_2P_DIFFICULTY       = 0x16,  // Init 2P game difficulty selection
    SELECT_2P_HEIGHT         = 0x17,  // Select 2P game start height
    INIT_2P_GAME             = 0x18,  // Init 2P game
    INIT_2P_GAME_2           = 0x19,  // Init 2P game (2x)
    TWO_PLAYER_GAME          = 0x1A,  // 2P game
    TWO_PLAYER_END_JINGLE    = 0x1B,  // 2P end of game jingle?
    PREPARE_GARBAGE          = 0x1C,  // Prepare garbage?
    INIT_2P_VICTORY          = 0x1D,  // Init 2P victory screen?
    INIT_2P_DEFEAT           = 0x1E,  // Init 2P defeat screen?
    INIT_2P_GAME_3           = 0x1F,  // Init 2P game (3x)
    TWO_PLAYER_VICTORY       = 0x20,  // 2P victory screen
    TWO_PLAYER_DEFEAT        = 0x21,  // 2P defeat screen
    INIT_TYPE_B_BONUS        = 0x22,  // Init Type B bonus ending
    DANCERS                  = 0x23,  // Dancers
    INIT_COPYRIGHT           = 0x24,  // Init copyright screen
    COPYRIGHT_SCREEN         = 0x25,  // Copyright screen
    INIT_BURAN               = 0x26,  // Init Buran
    PREPARE_BURAN_LAUNCH     = 0x27,  // Prepare Buran launch
    BURAN_IGNITION           = 0x28,  // Buran ignition
    BURAN_IGNITION_2         = 0x29,  // Buran ignition "for real this time"
    INIT_2P_MUSIC_SELECTION  = 0x2A,  // Init 2P music selection?
    SELECT_2P_MUSIC          = 0x2B,  // 2P select music
    PRINT_CONGRATULATIONS    = 0x2C,  // Print congratulations
    CONGRATULATIONS          = 0x2D,  // Congratulations
    INIT_ROCKET_LAUNCH       = 0x2E,  // Init rocket launch
    ROCKET                   = 0x2F,  // Rocket
    ROCKET_IGNITION          = 0x30,  // Rocket ignition
    ROCKET_LIFTOFF           = 0x31,  // Rocket liftoff
    ROCKET_MAIN_ENGINE_FIRE  = 0x32,  // Rocket main engine fire
    END_OF_BONUS_SCENE       = 0x33,  // End of bonus scene
    GAME_OVER_TO_BONUS       = 0x34,  // Game over screen leading to bonus ending
    COPYRIGHT_SCREEN_SKIPPABLE = 0x35,  // Copyright screen, but skippable

    // ── The port's own states ──────────────────────────────────────────────────────────────────
    // Screens the cartridge never had. The byte holds 0..255 and the cartridge names 54 of them, so
    // the rest are free; these start at $40 rather than at the first unused value so that "from $40
    // up" is all anyone has to remember about where the port's own range begins.
    INIT_SETTINGS         = 0x40,  // Lay out the settings screen
    SETTINGS              = 0x41,  // Settings screen
    INIT_RESET_CONFIRM    = 0x42,  // Lay out the erase-scores confirm
    RESET_CONFIRM         = 0x43,  // Erase-scores confirm
    INIT_MODE_SCREEN      = 0x44,  // Lay out a mode's own settings screen
    MODE_SCREEN           = 0x45,  // A mode's own settings screen
    SELECT_MODE_OPTION    = 0x46,  // The config screen's third section
    INIT_TYPE_C_DIFFICULTY = 0x47,  // Lay out the Type C level selection
    TYPE_C_LEVEL_SELECTION = 0x48,  // Type C level selection
    INIT_FIXES_SCREEN      = 0x49,  // Lay out the fixes carousel
    FIXES_SCREEN           = 0x4A,  // The fixes carousel
    INIT_GHOST_SCREEN      = 0x4B,  // Lay out the ghost piece's own screen
    GHOST_SCREEN           = 0x4C,  // The ghost piece's own screen
    TYPE_C_RISE_SELECTION  = 0x4D,  // Type C rise selection
    INIT_STATS_SCREEN      = 0x4E,  // Lay out the statistics toggle's own screen
    STATS_SCREEN           = 0x4F,  // The statistics toggle's own screen
    INIT_STATS_MENU        = 0x50,  // Lay out the statistics and achievements chooser
    STATS_MENU             = 0x51,  // The statistics and achievements chooser
    INIT_STATS_PAGE        = 0x52,  // Lay out a page of statistics
    STATS_PAGE             = 0x53,  // A page of statistics
    // 0x54 and 0x55 are unassigned.
    INIT_ACHIEVEMENTS      = 0x56,  // Open the achievements screen
    ACHIEVEMENTS           = 0x57,  // The achievements screen
    ACHIEVEMENT_NOTICE     = 0x58,  // What a finished round just earned, one badge at a time
    DISPLAY_SETTINGS       = 0x59,  // The window's settings: fullscreen and size
    PALETTE_SETTINGS       = 0x5A,  // The palette, with the pieces drawn in it
    CONTROLS_SETTINGS      = 0x5B,  // The player's key and controller button for each Game Boy button
    PALETTE_EDITOR         = 0x5C,  // The player's own palette: its four shades and its presets
    PALETTE_ROTATION       = 0x5D,  // The rotation a round's palette follows, and the ten levels it gives
    ROTATION_EDITOR        = 0x5E,  // The player's own rotation: a palette for each of its ten levels, and its presets
    INIT_NAME_DIGITS_SCREEN = 0x5F,  // Lay out the name-digits screen
    NAME_DIGITS_SCREEN      = 0x60,  // The name-digits screen
    DMG_SCREEN              = 0x61,  // The DMG mode's screen: its selection, its five parts, its contrast, and a preview that carries the look
    LINK_DROPPED            = 0x62,  // The other copy has left the link; a notice says so until a press
    CONNECT_MENU            = 0x63,  // Connect: direct, search, tournament; Host: game, room, tournament; User: profile - where two-player Start leads with nobody linked
    CONNECT_DIRECT          = 0x64,  // Dial an address the player types
    CONNECT_SEARCH          = 0x65,  // Find a host on the local network and dial it
    HOST_SETUP              = 0x66,  // Open or password, the password, the port, set game rules
    HOST_WAITING            = 0x67,  // Listening for the other copy; the handshake is clocked when both have accepted
    GAME_RULES              = 0x68,  // The rules of the game or room a host is about to host, and start hosting; opened from either setup screen
    HOST_APPROVAL           = 0x69,  // A joiner has dialed in, and the host accepts or denies it
    JOIN_WAITING            = 0x6A,  // The joiner has dialed and waits for the host's answer
    JOIN_CONFIRM            = 0x6B,  // The host has accepted; the joiner sees the host and its rules, and accepts or denies
    PROFILE                 = 0x6C,  // The player's profile: the icon, the username, the figures on three pages, and edit profile
    EDIT_PROFILE            = 0x6D,  // Username; icon editor, icon library and reset icon; hide my 1p stats; exit. The username's name screen is a mode of this state
    ICON_EDITOR             = 0x6E,  // The pixel editor that draws the profile's icon
    ICON_LIBRARY            = 0x6F,  // A grid of icons to take as the profile's, in place of drawing one
    USERNAME_REQUIRED       = 0x70,  // The notice two-player Start shows while no username is set; its name screen is a mode of this state
    FIRST_LAUNCH            = 0x71,  // A first launch's question: purist, original or enhanced, ahead of the copyright screen
    HOST_ROOM_SETUP         = 0x72,  // Host Room's page: Host Game's rows with max players
    ROOM_LOBBY              = 0x73,  // A room between matches: who is seated, in queue order; the host starts a match here
    ROOM_RESULT             = 0x74,  // After a room's match or a Host Game's, by role: who won, who lost, and the next challenger's card
    ROOM_UPDATES            = 0x75,  // Room Updates: who has left the room since the last match ended
    ROOM_TIE_BREAK          = 0x76,  // A Series tied at its end: the tied players, and the host starts their tie-breaker
    ROOM_CHOICE             = 0x77,  // A room that has ended - a Series, a Knockout, or an Endless room its host ended: who won it, and the host plays again or closes the room
    GET_READY               = 0x78,  // The countdown before every two-player round: get ready 3, 2, 1
    SPECTATING              = 0x79,  // A seated player watching a room's match: the master's screen as relayed, the challenger's field beside it
    ROOM_MENU               = 0x7A,  // The Room menu: the seats' cards, and on the host the card menu and the room's own menu
    REMOVED_BY_HOST         = 0x7B,  // A room's host has removed this copy's player; a notice says so until a press
};

}  // namespace kirpich
