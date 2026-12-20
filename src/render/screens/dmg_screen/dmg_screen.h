#pragma once

// The DMG screen's logic: which of its seven rows the cursor is on, what a press does to that and to
// the player's DMG settings, and where the preview's sliding piece is. It draws nothing and names no
// drawing type - the picture is a function of the screen's state and the settings, built by DmgScreen
// (screen.h beside this file).
//
// The screen opens from the Display screen's Down on its last row and returns to it, with the cursor
// on `aspect`, with Up on its first row or with B. Its rows, top to bottom:
//
//   enabled   the look's selection (DmgMode::enabled): Left and Right step it along `off`, `all` and
//             `custom`, stopping at either end. `custom` is offered only while the custom parts differ
//             from every part on (dmgCustomOffered, state/settings.h); otherwise `all` is the end.
//   tint      the handheld's green, a part of the look.
//   ghost     the trail behind whatever moves, a part of the look.
//   grid      the dot grid between the Game Boy's pixels, a part of the look.
//   shadow    each pixel's shadow a pixel down and to the right, a part of the look.
//   texture   the room's light on an unlit panel, with the backing's grain, a part of the look.
//   contrast  the wheel (DmgMode::contrast), 0 to 10: Left and Right step it by one, stopping at either
//             end. It applies at `all` and `custom` alike and never changes the selection.
//
// A part row reads what the look draws: every part on at `all`, the player's custom parts otherwise
// (dmgPartsSelected, state/settings.h). Left turns it off and Right on; the custom parts take what the
// rows read with that one changed, and the selection becomes `custom` - or `all`, when that leaves
// every part on, which also takes `custom` off the selection's walk. While the look is `off` the
// parts and the contrast are locked (dmgPartsLocked): each keeps the value it holds, and a press on its
// row changes nothing and cues nothing.
//
// The preview's sliding piece moves one pixel along its track every tick the screen is up, turning at
// either end, so the ghosting has something moving to trail behind. It advances here, in the handler,
// never in the render callback.
//
// Every row is a selector (systems/selector.h), its options what row_options.h beside this file says. The
// screen takes the mouse with no back arrow: the right button anywhere leaves as B does; a click on the up arrow
// leaves as Up on the first row does; moving onto a row puts the cursor there; and a click on a row is its
// selector's click - on an arrow a step that way, on its words the next option, from the last back to the first -
// a locked row takes no change.
//
// The buttons are one dispatch table, so what a button does is data a reader sees in one place. The screen's
// own state is GameContext::dmgScreen.

#include "render/screens/dmg_screen/dmg_screen_state.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::systems {

class GameStateDispatcher;

// Enter the screen: its state reset (the cursor on `enabled`, the sliding piece at the start of its
// track), the cursor shown and the shared blink armed. It writes no background map and no object
// buffer.
void openDmgScreen(GameContext& game);

// One frame: blink the cursor, move the sliding piece one pixel along its track - turning at either
// end - then the mouse, and, when the mouse took nothing, the input table. MenuUp and MenuDown move between the rows, with a menu-move cue on a
// move and nothing on an end stop; Up on the first row leaves. MenuLeft and MenuRight step the
// selection on its row, turn a part off and on on a part row, and step the contrast on its row, through
// changeSettings - so a press that lands on the value already held is an end stop. A part row or the
// contrast row while the look is off changes nothing and cues nothing. Back leaves. Leaving returns
// to the Display screen with its cursor on `aspect`, with the screen-change cue.
void dmgScreen(GameContext& game, const SettingsWiring& wiring);

// Install the screen's one handler into the DMG_SCREEN slot.
void installDmgScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring);

}  // namespace kirpich::systems
