#pragma once

// What the platform the game is built for is like, where a law of the game depends on it. Each fact is a constant
// fixed by the build, read by the laws that depend on it as a defaulted last parameter, so the suite checks either
// answer on any platform.

namespace kirpich {

// Whether the program's one window is the device's screen: true on Android, where the window cannot be sized and
// never leaves fullscreen, false on the desktop, where the player sizes the window and takes it fullscreen. While it
// holds, the display laws read the picture as fullscreen (fullscreenInForce, state/settings.h).
#ifdef __ANDROID__
inline constexpr bool kWindowIsTheScreen = true;
#else
inline constexpr bool kWindowIsTheScreen = false;
#endif

// Whether the pointer is a finger: true on Android, where the first finger on the screen drives the cursor and the
// left button, false on the desktop, where the mouse does. While it holds, every screen shows what it shows while
// the mouse is over the picture, from the frame it opens (mouseHereOnOpening, systems/back_button.h).
#ifdef __ANDROID__
inline constexpr bool kFingerIsThePointer = true;
#else
inline constexpr bool kFingerIsThePointer = false;
#endif

// Whether the Game Boy's buttons are drawn on the screen for a finger to press: true on Android, where a touchscreen
// may be the only control a player has, false on the desktop. While it holds, the frame covers the whole screen, so
// the buttons sit in the room below or beside the picture (the config's canvas, src/main.cpp), and the buttons are
// shown while a finger is the active device (touchControlsFor, systems/touch_controls.h).
#ifdef __ANDROID__
inline constexpr bool kControlsOnTheScreen = true;
#else
inline constexpr bool kControlsOnTheScreen = false;
#endif

}  // namespace kirpich
