# Player profile

**Date:** 2026-12-16
**Status:** Complete

## Concept

A player has a profile: a name they go by, an icon they draw or choose, and a few figures from their own records. It is what another player sees of them — *"so you *know* when you're gonna lose"* — and what a room of several players needs before it can show who is in it. It comes ahead of the room and is useful without one: *"we should work on the profiles and the user icon pixel editor first"*.

The request: *"so we'll need in the profile a Username, the icon, and then stats pulled from their stats, with the primary one being "All-time score" and "Total Achievements" to start"*, and then *"maybe total playtime should be another one there, ALL TIME PLAY TIME"*.

A player writes the name and draws or chooses the icon from the connection menu's **User** group, and two-player play asks for a name before it starts. Two players who connect see each other's card, and the game they play names them by their usernames and shows their icons where MARIO and LUIGI and their faces would be.

The guide is [`../engine/player-profile.md`](../engine/player-profile.md).

## Design decisions

### A third group on the connection menu

*"The 2P page will gain a third header for (User) with the items Profile and Settings"*. The menu two-player Start opens has **Connect**, **Host** and **User**, each a heading over its rows. **Settings** stood dimmed until it had something behind it: *"keep a space for the settings option, but don't display it at the moment. So I guess that means place a dimmed, disabled Settings item under Profile"*. That is the rule every unfinished row on the menu follows ([`connecting.md`](connecting.md#the-menu-three-groups-and-rows-for-later)), and the cursor steps over them all.

The first thing to go behind **Settings** was **Hide My 1P Stats**, on a screen of its own: *"use the Settings thing in User on the 2P screen, with one option for now: Hide 1P Stats, default off"*. Built, it read better on the profile itself: *"I think the "Settings" thing might be better under "Edit Profile""*, as *"its own row"*, and the menu's row went: *"just remove the settings thing there for now"*, off the menu rather than dimmed. **User** holds **Profile** alone, and the setting is a row of the Edit Profile menu ([below](#hide-my-1p-stats)).

The profile screens, the icon editor, the icon library and the notice that asks for a username are two-player screens: they are centered in two-player play's wider picture with black margins, as the connection menu is ([`multiplayer.md`](multiplayer.md#the-opponents-field-in-a-wider-picture)).

### The Profile screen shows, and one row edits

*"the top header is "Profile" then the profile image, centered. If it's not been edited, it's the Mario face. Then there's Username, the two stats I mentioned, and then at the bottom of the page, always, is "Edit Profile," which then brings you to a screen with a menu: Username / User Icon / Exit"*. Everything on the page but **Edit Profile** is there to be read, so it is the one row the cursor stands on. The menu has grown since under its own heading ([below](#user-icon-is-a-heading)); **Exit** is its last row, and B goes back too.

A profile needs no creating. A player who has never opened it has one, with no username set.

### A username is eight characters, on the name wheel

*"we will also allow usernames of up to 8 letters"*. It is written in the game's one text field, by the pad and the keyboard at once, and takes the characters a saved rotation's name does: letters, digits, a period, a hyphen and a space. The two names share one wheel, so a press means the same thing in each. Every empty place shows an underscore, as the address and password fields do, so the screen says a name can be eight long. A name of nothing but spaces sets no username.

### Not having a username is a state, and looks like one

*"if the player hasn't set a usernmae, it should be a special state that says it's not set, so the UI knows"*. The profile holds either a username or nothing, rather than a blank name a screen would have to recognize. While there is none the profile reads **PLAYER**, and its picture is a question mark: *"the user icon is a question mark, and the user name is just "Player""*. The figures show either way.

### The figures are read, never stored

The score, the achievements and the time played come from the statistics and the achievements each time the screen is drawn. Keeping copies in the profile was rejected: the profile, the statistics pages and the records would be three places that could disagree. The time is the time played in rounds, pauses left out, rather than the time the program has been open, because it says how much a player has played.

### Short labels, with the figure at the right

`ALL-TIME SCORE` is fourteen characters and a score can be ten digits, which is wider than the twenty-character screen. Two shapes fit: the full label on a line with its figure on the next, or a short label and its figure on one line. The second was chosen — *"short labels right-aligned"* — because it is how the All Time statistics pages already read. A page's figures stand under its word, centered, with the title screen's underline a pixel below the letters, so the words are still on the screen.

### Three pages: Single Player, All-Time, Multiplayer

Rooms bring the two-player record to the profile, and the profile grew pages to hold it: *"the All-Time thing has arrows next to its name, so < All-Time > and the other one will be < Multiplayer > and its MP stats"*, then *"a Single Player one would be good to the left? Multiplayer is > , SP is <, with stats there too"*. **All-Time** is in the middle and the screen opens on it; Left and Right step the page, and a click on either arrow does too. Each page is four rows, *"value under, rows stand"*: Single Player its **Rounds**, **Score**, **Lines** and **Tetrises** over the three game types; All-Time its **Score**, **Achievements** and **Play Time**, and the won-lost record — *"add the W/L Ratio to the All-Time part too"*; Multiplayer its **Matches**, **Won**, **Lost** and **Rounds**. The pages were drawn as a mock-up first and approved as drawn.

The record reads won, a hyphen, lost — `12-7` — not as a rate: *"won-lost is better. Win rate has no actual meaning"*.

Another player's profile is the same screen: *"when the other players view another's profile card, it's this same profile screen, without the edit button"*. Their pages come from the profile their copy sent. A on a player's card in a room's **Room** menu opens it, and B returns to the menu ([`rooms.md`](rooms.md#the-room-menu)).

### Hide My 1P Stats

*"use the Settings thing in User on the 2P screen, with one option for now: Hide 1P Stats, default off"*, and *"if the user has SP stats view disabled for 2P viewers, the < arrow doesn't display"*. With it on, the profile another copy receives carries the one-player figures as zeros and says they are hidden, so another player sees no Single Player page and All-Time has no left arrow. The player's own screen always shows every page. The other figures cross either way. The row reads **Hide My 1P Stats** — *"the settings should say "Hide My 1P Stats""* — with its value, **Off** or **On**, on the line under it and one arrow on the side it can step to, in the columns Game Options puts a rule's value. It stands on the Edit Profile menu above **Exit** ([above](#a-third-group-on-the-connection-menu)). It is the selector every option row in the game is: A or a click on its words gives it its other value, Left turns it off and Right on, a click on the arrow steps it and a click where no arrow is drawn does nothing, and it is saved with the settings, so it is the player's own on this machine. It is read as the profile is sent, so a change reaches the other copy when the two next pair.

### The face stands in until there is an icon

On the Profile screen a player with no icon of their own has Mario's face, once the player has a username. In a two-player game it is the face of the player's role: *"role's face if the icon has never been edited"*. Mario's face for everyone was the alternative, and it would have put Mario in Luigi's box.

### The icon is shades, not colors

The icon is 16 × 16, the size of the two faces it takes the place of, in the four shades every palette has. It stores which shade each pixel is, so it is drawn in the palette of whoever is looking at it.

### A pixel can be transparent, and a blank icon is

An icon was at first a solid square: every pixel one of the four shades, the lightest where nothing was drawn. On the victory screen that hid what the icon stood over, the winner's shoulders among it: *"the lack of transparency in the profile images makes the shoulders not even visible"*. So a pixel can be transparent too, and *"the background color for the icons transparent by default, so a blank canvas with no additions is transparent"*. Transparent is a fifth choice beside the four shades, on the same B, and erasing is drawing in it. The canvas shows it as a grey-and-white checkerboard, which is how a picture editor usually shows a pixel with nothing in it, and the pencil's tip, the dropper and the bucket's paint show it in the same grey and white, a pixel at a time. They showed nothing at first, and the toolbar is where a player looks to see what a press lays down: the icons in the toolbar *"are supposed to show the current color"*. The checkerboard was first drawn in the palette's two light shades, and those are close in most palettes: *"transparent color is NOT clear *at all*, it just looks like the lightest shade still"*. Its own grey and white, the same in every palette, was the first of three remedies tried; the palette's dark and lightest shades, and an effect over transparent pixels, were the other two.

An icon saved before this had no transparent pixels, and keeps none, so it looks as it did. One that had never been made the player's own is blank, so it becomes transparent.

### The tools stand beside the canvas

*"the dpad moves the cursor, A paints, B cycles the shade, select moves between the editor and the tool selector, tools are pencil, erase, and paint bucket / fill"*. The tools could have had a screen of their own, with the canvas larger; a sidebar was chosen — *"sidebar it is, 16 by 16 icons with 8 px gaps to start, see how it looks"* — so the drawing stays in view while a tool is picked. A pixel of the icon is eight on the screen, which is one tile, and leaves the sidebar the 32 pixels its icons need.

Picking a tool puts the player back on the canvas with it. A line under the bucket sets the tools apart from the two options below them; the palette is stepped with Left and Right, and A does nothing on it.

### The cursor carries the shade, and the mouse moves the same one

*"The cursor for drawing needs to retain the current shade, and the editor needs to allow for mouse-based cursor movement AND controller movement"*. There is one cursor, drawn in the shade a press would lay down, with a ring of the opposite shade inside it so it never disappears into the drawing. The pencil's tip and the paint the bucket pours are in that shade too: *"the color the paint bucket is pouring should match the currently selected palette color as well, and the tip of the pencil should too"*. Whichever of the pad and the mouse moved last places it. A drag fills in the pixels between, because a hand moves faster than a pixel a frame.

### The palette preview is the canvas's alone

*"the editor should allow you to change the palette it's currently being viewed in *without* changing the global palette colors"*. An icon is seen in other players' palettes, so the palette item steps the canvas through every palette the player has, starting from their own. The rest of the screen keeps the player's palette, and the Palette setting is never written. While DMG mode's tint is drawn every palette is the handheld's green, so the item is locked and reads **DMG**, as the Palette screen does. The item's own icon shows which: *"have 4 of the dots each be one of the colors of the palette"*. The lightest one has a ring, because its color is often the background's.

### Steps can be taken back

*"add to the start menu two headings now: "Edit" and "File" … Edit will have Undo, and Redo functionality, with 8 bits of history depth"*. That is 256 steps. A step is a stroke rather than a pixel, so one undo takes back one movement of the hand. The menu covers the canvas, so **Undo** and **Redo** put it away to show what changed, and it opens again on the row it was left on: Start and A repeat either one. **Revert** is a step like any other and can be undone.

*"the Edit menu in the Icon Editor needs a "Clear" option that clears the canvas to all transparent, and is gated with a yes/no that, as with the others, is mouse-capable"*. **Clear** stands under **Redo**, the third of the Edit rows, and asks *erase the canvas* before it does. It is a step like **Revert**, so it can be undone. Answered yes, it returns to the canvas, which shows what was cleared, as **Undo** and **Redo** do: *"when you click on "Clear" in the icon editor and select yes to "clear canvas," it should return you to the canvas"*. It is dimmed while every pixel is already transparent. To fit a third Edit row on the screen, the File and Help groups each moved up closer to the group above them.

### The grid is there when it is wanted

*"the editor needs a button to show / hide a pixel grid, put it below the palette icon, and have it dimmed when not enabled"*. Its lines are drawn faintly over the canvas, each pixel's in the opposite end of the palette from its own shade, so they show on every color without hiding the drawing.

### The editor opens on the face it replaces

A player who has drawn nothing starts from Mario's face rather than an empty canvas. The face is the game's art, so its pixels are read from the sheet extracted from the player's own cartridge and are in no file of this repository.

### Nothing is kept until it is saved

*"you leave the editor from a Start menu that asks if you want to Save, Revert, Or Exit (which then has the yes / no confirmation the palette editors do when you try to leave without saving first). Revert has the same confirmation"*. Saving on the way out, with no menu, was the alternative, and it would have made a drawing nobody wanted the player's icon. **Save** and **Revert** are dimmed while there is nothing to save, and **Exit** asks only when there is. The heading carries an asterisk while the drawing is not saved, as the palette and rotation editors' do.

The question is one component, its picture and its buttons together: *"the confirmation dialog should already be a reusable component, but if not ,it needs to be"*. The palette editor, the rotation editor and the Controls screen ask through the same one.

### The mouse can reach the menu and the history

*"In the header bar, at the top left, there needs to be a menu button that only appears when the mouse is in the window, that opens the Start menu, and on the right, above the pencil, an undo and a redo arrow set"*. The menu button would mean nothing to a player with no mouse, so it comes and goes with one. The arrows stay, because dimmed or not they show whether there is a step to take.

*"the Start menu needs to be mouse aware too. As doe the confimration stuff screens and controls screen"*. A menu the mouse can open and not use is worse than no button, so its rows, its questions and the controls page take a click, and it has a back arrow *"in the same spot as the menu button on the editor screen"*. The question is shared, so every yes-or-no question in the palette and rotation editors, the Controls screen and the Edit Profile menu takes one too. The settings screen's dialogs, its resets and **Exit Game**, had been written before it and kept a copy of their own, so they did not: *"they should *all* get mouse support automatically, like literally *all* two choice dialogs should get it automatically"*. They ask through the shared one now, which can also carry answers of a screen's own, like **Title** and **Desktop**.

The icon library, the username's screen and the Profile screen have the same arrow: *"give the icon library that back icon the editor has when the mouse is over the window"*, and then *"make it a component that's reusable"*, and *"the username entry page needs one too"*, and *"the profile page needs the arrow as well, as well as "Edit profile" being clickable"*. So it is one component, its picture and its click together, in one place on every screen that has it.

The Edit Profile menu takes the mouse the same way: *"the edit profile page needs to also support mouse"*, and later its back arrow, *"ALSO the edit profile screen needs that mouse-only back button"*. The editor and the library it opens both do, so a player drawing with the mouse does not have to let go of it to get there and back. The rest of the game's menus are to follow: *"the whole interface should get the mouse treatment tbh but that comes *later*"*.

### A username is required for two-player play

*"you *have* to set up a profile first. Just a name is required, icon is optional"*. It is asked for where it is first needed: *"when someone first selects 2P, it'll bring up a little menu that says "A username is required for online play but also makes mention of the icon" and then takes them to the username editor, they can enter it, then it takes them to the COnnect / Host screen"*. The notice reads **A username is required for online play. An optional icon can be selected or created in the profile editor**.

Asking when the game first opens was the alternative, and it would stop players who never play with anyone. One-player play asks for nothing, and a player who has a username is not asked.

The player ends where they were going: a finished name opens the connection menu, as two-player Start would have. B on the notice goes back to the title screen, and backing out of the name screen goes back to the notice, as every screen goes back to the one it came from. A name left empty is no name, so it goes back to the notice too. A username can still be cleared from the Edit Profile menu, and the player is then asked again the next time.

The notice takes the mouse: *"left clicking on that notice page is what should bring it forward as well, so basically clicking anywhere but on the "B Back" thing should move it forward"*. A click on **B Back** returns to the title screen, as B does, and a click anywhere else raises the name screen, as A does.

The name screen has **Confirm** and **Cancel** under the name, and it is one screen shared by everything that asks for a name — the username and a saved rotation: *"this needs to be a shared component then, so all usage of it has Confirm, Exit, and mouse support"*, the two words then settled as *"Confirm and Cancel"*. Tab or Select takes the cursor from the name to **Confirm**; Up and Down walk the two and go back up into the name. The mouse clicks either, and clicks the name's places and the arrows over and under the picked one, as on the connect screens' fields. Being one screen, it looks the same wherever it is: every empty place of the name shows an underscore, a saved rotation's name as much as the username. Left and Right, on the pad and the keyboard, step through the name without changing it: *"I want to be able to step through the text!"* The name is a field among the screen's rows, as the connect screens' fields are, and behaves as they do because it is the same code: the mouse brings the cursor to it, and a press or a click enters it — *"on the connection screen and the other 2P screens, the text input has the cursor appear on mouse hover, but activation still requires the press. We need that on the username screen too"*, and *"that needs to be shared behavior that's part of the component"*. So the screen opens on the name's row with the name not entered, and the name's ways out (B on the first letter, Escape, Backspace in an empty name, a right click) leave it for its row rather than leaving the screen.

### User Icon is a heading

*"a new heafer in the edit profile that says "Icon" where Edit Icon currently is, and its items are "Icon Editor" and "Icon Library""*, and then *"yeah the header is "User Icon""*. Once there were two ways to get an icon, one row could not open both. **Reset Icon** joined them, being about the same thing: *"get rid of tools, Reset Icon can go in User Icon now"*, and was later taken out ([An icon can be put back](#an-icon-can-be-put-back)). The **Tools** heading it stood under is kept in the layout and not drawn, for a row that belongs there: *"actually wait keep the tools heading, but have it inert in code, as it will be useful later"*.

### Icons to choose, not only to draw

Not every player wants to draw. *"for now, the icon library has Mario, Luigi, and we'll have to figure out a few more"*. It looks like *"a 2x(however many icons we can fit horizontally with padding) grid of available icons to choose, the existing corner pieces we have to select the toolbar items in the icon editor and the pieces in the achievements screen"*. Six icons fit across at the editor sidebar's gap. The two rows became as many as fit too: *"this icon library page can hold a loooooot more than 2 rows"*. That is four under the heading, twenty-four to a page.

The two faces are read from the art extracted from the player's own cartridge, as the one the editor opens on is, and are in no file of this repository.

A chosen icon becomes the player's own, exactly as a drawn one does, so choosing one and then changing it in the editor works. The library asks before it replaces an icon that was drawn, because a drawing cannot be had back, and replaces one of its own at once, because that can be chosen again.

### An icon can be kept

A drawing does not have to be lost when the player draws another: *"a new feature for the icon editor whereby you can 1. Save your icon to the icon library, in a new "Custom Icons" section of the library, and 2. Import / Export user icons into and out of that user library"*. The editor's **Save To Library** keeps the canvas as it stands, in a document of its own beside the profile's, and the icon library offers it from then on. It keeps an icon once: one the library already holds, pixel for pixel, is not kept again, and the row is dimmed while the canvas is one of them. A cleared canvas, every pixel transparent, is nothing to keep, so the row is dimmed then too, as **Clear** is: *"i was able to save a cleared canvas as an icon. That's a problem"*. It asks nothing, as **Save** does, and the menu stays up.

At first the kept icons stopped at what the library's grid showed, twenty-four: two ways were on the table for a full library, dim **Save To Library** at the cap or give the library pages, and the cap was taken. Asked later what **Import Icon** should do at the cap, the answer took the cap away: *"The libraries (our presets and the customs) aren't supposed to be limited, it's supposed to be paged like the rest of the application, with the up and down arrows framing the content that is scrolling"*. Neither set has a limit, and nothing is dimmed for a full one ([Two sets, a screen to choose them](#two-sets-a-screen-to-choose-them)).

Getting icons in and out as files is the other half of the request, **Import Icon** and **Export Icon** ([An icon travels as a PNG](#an-icon-travels-as-a-png)).

### Two sets, a screen to choose them

The first words were *"a new "Custom Icons" section of the library"*: one grid with a heading over each part. A selector was taken next: *"I'm thinking the page should gain a selector below the header that lets you select which library to look through: Built-in or Custom"*, and built, under the **Icon Library** heading, the grid below showing the chosen library alone.

With no limit the grid pages, and the arrows that page it stand over and under the icons: *"up arrow frames the *content,* so it needs to go above and below the icons"*. That made the choice of set worth a screen of its own: *"this also means the interface needs to be clearer with the selection of different sets, so the "Icon Library" menu option needs to go to a second screen that has the options "Built-in" and "Custom""*. The selector gave way to it. **Icon Library** opens a screen of two rows, **Built-In** and **Custom**, standing as the Edit Profile menu's rows do; A on one opens that set's grid, headed with the set's name, four rows of six to a page, an arrow over the icons while a page lies above and one under them while one lies below. Both were drawn and approved before they were built, and so was the instruction that came with the approval: *"don't forget the mouse capabilities and the back arrow"*. The two screens take the mouse - a row, an icon, a page arrow - and both carry the back arrow.

The sets screen opens on the set that holds the player's icon, the built-in one first; a grid opens on the player's icon when its set holds it. Down from a page's bottom row turns to the next page and Up from its top row to the one before, as a click on an arrow does. B on a grid returns to the sets screen.

A drawing the player has kept can be taken back, so a pick over it does not ask, as a pick over one of the faces does not. Only a drawing neither set holds is asked about.

### The menu's second page

The editor's Start menu had three groups and no room for a fourth. The first form asked for was *"a second page that you access by pressing the RIGHT direction on the start screen. The pages will show the arrow like they do for the up / down page changing elsewhere, just left / right ehre"*, then a heading whose contents page instead, *"so it'll be like File (1/2) >  then < File (2/2)"*. Both were drawn, and the first was taken: *"I editor start menu should have a right arrow that takes you to a second page of stuff it can do, yeah"*. Right turns from the first page to the second and Left back, and an arrow on the heading's line says where the other page lies: after the heading on the first, before it on the second.

The second page's heading was asked: *"what grouping does the icon stuff take"*. **Library**, over **Save To Library**, **Import Icon** and **Export Icon**: *"ok library works"*.

Each page keeps its own cursor, and the menu opens on the page and the row it was left on, as it always opened on the row.

### A kept icon can be deleted

While the custom library had a cap, a full one with no way out would have been full for good. Three places a removal could live were weighed: a row on the library's screen, a press on a kept icon with a question, or a row on the editor's second page. The press was taken: *"pressing start on a highlighted custom icon will bring up a "Delete icon?" yes / no page, with no selected"*. Start on a kept icon asks **Delete Icon?** through the shared question, the cursor on **No**; **Yes** takes it out. Start on one of the faces stays what it was, a pick. The mouse has no delete: the press is what was asked for.

Deleting a kept icon leaves the player's own icon as it is, even when it was that one. It is still theirs; it is only no longer in a library, so a pick over it asks first.

### An icon can be put back

*"on the "Edit Profile" menu page, under "Exit" give it a header "Tools" and one item for now -- Reset Icon. It resets the icon to the unedited state, so it just shows Mario again and they can edit mario's face as a start once again"*. Without it a player who had drawn anything could never get the face back as a starting point. It asked first, as everything that erases does, and moved under [**User Icon**](#user-icon-is-a-heading).

Once icons could be kept, it was taken out: *"remove the "Reset Icon" menu thing. It's redundant now, with the clear icon and icon library combos"*. The face is one pick away in the built-in library, and a blank canvas is one **Clear** away in the editor, so the menu's rows under **User Icon** are **Icon Editor** and **Icon Library**, and the rows below them close up. A player who has an icon of their own keeps one: a new one replaces it, and nothing makes it undrawn again.

### An icon travels as a PNG

**Export Icon** writes the canvas as a 16 × 16 PNG and **Import Icon** reads one, so an icon can be drawn in any picture program, shared, and brought back. A format of the game's own was the other way, and was not taken: no other program could open it, and it would buy nothing a PNG does not. An exported icon's four shades are greys spread evenly from black to white and its transparent pixels are transparent, so a program shows it as it looks in the game's grayscale palette, and the game reads it back pixel for pixel. A picture made elsewhere is read by its colors: a mostly transparent pixel is transparent, and every other takes the nearest of the four shades by its brightness. A name typed without `.png` gets it.

Two kinds of grayscale picture that carry transparency, one with an alpha channel and one with a transparent grey, cannot be read yet without losing which pixels are transparent. Three ways were weighed: refuse them, read them as plain grey, or hold import back until they can be read. They are refused, with the notice below: *"Refuse + engine request"*, the request being for the decoder to carry their transparency, after which they read with nothing changing on screen.

### One dialog, polled

Both rows open the platform's own file dialog over the game's window, the same one the first start uses to ask for the ROM, so it looks like every other file dialog on that machine. The first start's dialog waits for its answer with nothing else running; the editor cannot, because the game would stop drawing, so the dialog is opened and asked each frame whether it has an answer, and the editor takes no press while it is up. The two are one dialog, shared, rather than one blocking and one not.

### A failed import says so

A file that holds no icon the game can read - not a PNG, not 16 × 16, or a kind it does not read - shows a notice: the warning icon of the dropped-link notice, with **Could Not Read** over **That Icon** beside it, and any press or click returns to the menu. Logging it and leaving the menu as it was would have told the player nothing. A failed export shows nothing; it is logged.

### An import asks where it goes

*"Import / Export user icons into and out of that user library"* was first read as both at once: into the custom library, as **Save To Library** keeps the canvas, and onto the canvas as a step. At the hand check it became a choice: *"import icon then needs to go to a yes / no screen with the question "Import where?" and answers "Icon Editor / Icon Library," the answer takes you to where you decided"*. A file that reads raises **Import Icon** / **Import Where?**; **Icon Editor** puts the icon on the canvas as a step **Undo** takes back and keeps it nowhere, and **Icon Library** keeps it and opens the library's **Custom** grid on it. It is asked after the file is read, so a file that cannot be read goes straight to its notice, and each answer goes to one place, which is what was chosen over keeping it either way. The two answers are too long to stand side by side, so they stand one above the other, as drawn and approved. **Icon Library** leaves the editor, and a canvas not saved would be lost with it: *"then it needs a confirmation about unsaved icons"*. While the canvas is not saved it asks first, the editor's own **Your Icon Is Not Saved**, titled **Import Icon**; **No** returns to **Import Where?**. **Icon Editor** asks too: *"both of those optins should have the confirmation, not jhust the library"*.

### The controls are a page, shown once unasked

*"We need a page that tells you the controls, and have it be at the very bottom of the STart menu under the new "Help" heading, and it shows up the first time you ever load the icon editor, and requires an A press to close that first time"*. The editor has more buttons than any other screen and a mouse besides. Only A closes it that first time, so a stray press does not lose it, and that it was closed is kept with the profile. A shoulder is named as it is printed on the controller in hand.

### An eyedropper, not an eraser

The first tools were a pencil, an eraser and a fill. *"since there are only 4 shades, I think the eraser should be replaced with an eye dropper"*: erasing is drawing in transparent, which is at most four presses of B away, while matching a shade already on the canvas had no tool at all. It is for one use, and then gives way to the tool it was picked up from: *"it should return to the last used tool once you've used it"*. The dropper fills with what it picked up, as the pencil's tip and the bucket's paint do.

### The mouse needs no click to take over

A first version gave the toolbar the focus on a click and gave it back on a click, and the cursor did not follow the mouse in between: *"if I click in the toolbar, i have to click back in the editor for the cursor to follow"*. The focus goes where the mouse moves instead. The right button turns the shade, except over the palette, where the left button steps it on and the right steps it back. Escape opens the menu, and a controller's shoulders undo and redo: *"L1 = Undo, R1 = Redo"*.

### A card says who the other player is

While two players connect, each sees the other's card: their icon, their name, their all-time score and their won-lost record. It is on the host's alert, on the joiner's screen while it waits for the host's answer, and on the joiner's confirm screen. A player with no username has the question mark and the name **PLAYER**, and their score all the same. A named player with no icon of their own has the face of the role they are about to take: Mario's for the host, who clocks the first press, and Luigi's for the joiner.

The card was to carry all three figures. The room between the heading and the two presses is a hundred pixels, a card of four rows takes sixty of them, and the confirm screen's words run to seven lines, so the two did not fit together. *"what if we restrict the player card to name, icon and total score only, so it's just two rows? I want it so the notice and the card basically take up half the usable space each"*. The card keeps one place on all three screens, so it does not move as the joiner goes from one to the next; the words above it close up to eight pixels a line; and an address longer than two lines is cut there. The other two figures cross the link with the rest, for the screens that will show them.

The record joined it for the rooms: *"a Win/Lose ratio in the cards now, if it fits"*, and *"won-lost is better"*. It fits as a third row under the score, the card eight pixels taller and still clear of the presses, as the card mock-up drew it.

### The profiles cross before anyone has answered

The joiner's profile goes out right behind its request to join, and the host's comes back as soon as the host has let the joiner in to wait. Sending the host's along with its yes would have been one message fewer, and would have left the joiner's waiting screen with nobody on it. Nothing in a profile is private — a name the player chose, a picture they drew, their figures, the one-player ones only while the player shows them — so a host may hold one it goes on to refuse.

It is a message of its own, the same one in both directions, rather than fields added to the request and to the yes.

The figures are the ones that stood when the two copies paired, and a match does not change them. What each copy knows of the other lasts as long as the link, through a match and through a reset of either copy, since a reset leaves two linked copies linked.

### The username replaces MARIO and LUIGI

*"the username in the profile replaces Mario and Luigi. If no one sets a username, their name stays either Mario or Luigi, depending on their role"*. That is every place the game writes either for a player: the plates and the title of the height screen, the plates of the victory and defeat screens, and the winner's line. The two characters still jump and cry as the game has them.

On the height screen a name is written into the screen itself, in the cells MARIO and LUIGI have, so it looks as they do. *"any overflow past 5 characters that are default extends one to the left and two to the right"*: a sixth letter goes to the left of where the name would start, and a seventh and an eighth to the right. The title keeps the game's own spacing, `MARIO VS.LUIGI`, and stays centered, so it is where the game has it when neither player has a name.

### A title that does not fit is stacked

Two long names are wider than the height screen's frame. *"when there's overflow, the Mario line shifts upward and the vs. Luigi line shifts down a tiny bit, so the lines are stacked and centered"*, *"with vs centered vertically between the two lines, so it rests on its own line between the two"*. Each name stands four pixels off the title's row, which keeps the lower one clear of the box under it, with **VS.** to their left on the row itself. The letters need white behind them to be read over the screen's pattern, so each name has a white plate its own width, as the one-line title's letters do.

### A long name on a result screen takes two lines

A plate there holds five letters. *"when there's overflow, the first line is shifted updward into the dark space above the name and the second one appears where the current line without overflow appears"*. The first five letters stood on the dark strip in the light shade at first, with the plate left as it was, and the two lines did not look like one name: *"that dashed area needs to cover the other letters too"*. So the plate grows by a line and holds them both, its dashed edge around the whole name.

The winner's line has room for eight letters, so a name is whole there. **WINS!** stays in the banner's own heavier letters beside a name in the game's font: the font has no exclamation mark, and the word is the game's.

### The icon stands where the face would

The icon is the size of the face, so it takes its place: *"what's the size of the sprites for mario and luigi in the 2P field? The icon should be that size"*. It is in the player's box on the height screen, where each player sees the other's too, and in the box beside the field during a round. A player with no icon of their own has the face of their role, name or no name. The icon comes and goes on the frames the face does.

The victory and defeat screens show a face for every round a player has won, and those are the player's too: *"the icon in those 4 squares there needs to be the user's"*. So is the winner's head: *"if you could replace the *face* on the winning sprite with the user's icon as well, that'd be awesome"*. The big winner's head is exactly as wide as an icon, so the icon stands on the shoulders and jumps with them. The small winner on the loser's screen is drawn from behind and has no face to replace.

### The winner keeps its shoulders under the icon

The big winner's head and shoulders are one piece of art, so the icon that stands for the head covered the shoulders too. A picture of the shoulders alone, Mario's and Luigi's, is drawn under the icon, *"there to replace the missing shoulders that are part of the head sprite that won't be there if you edit the icon"*. It is drawn only while the player has an icon of their own.

Where it stands and what it covers were settled over mock-ups of both characters in both poses. The shoulders sit under the icon's lower half, and Mario's icon stands two pixels lower than it did, so the two meet on either character. *"I need the mockup (and the code in the end) to have the shoulders above the arms sprites when they're just standing, but *below* the arms sprites when they're raised"*: standing, the shoulders are drawn over the body; with the arms up, under it, so the raised arms cross in front.

The pictures were drawn by hand from the faces the icon library offers, whose bottom rows are those same shoulders. They are not shipped as pictures: *"we gotta figure out how to take the sprites for the heads and turn them into the two pngs I created, so when they're 1. not detected in an existing installation or 2. a new installation, they end up created and the game is never blocked"*. The game makes each from the face on the art extracted from the player's own cartridge, with the pixels drawn over it kept in the source: Luigi's from the face's last five rows under three rows of the lightest shade, and Mario's from four of them under four transparent rows. It saves them beside the extracted art when they are missing, and a game that cannot make them starts anyway, its winner without shoulders.

With transparent pixels in the icon, the cartridge's head showed through them, *"*behind* it"*. So while the icon stands in for the head, the head's four tiles are not drawn, on Mario's victory screen and on Luigi's.

Mario's face and Luigi's in the icon library carry their own shoulders in their bottom rows, so they are marked to wear none: *"mark the two library icons derived from the existing game sprites as "do not display shoulders with these""*. A face the player has drawn on is their own icon, and wears them.

### Mario's raised hands, and Luigi's arms

Leaving the head's tiles out took a piece of Mario's raised hands with them, because the head's lower tile carries each hand's inner edge: *"I noticed on a narrow icon, the hands cut off"*. So the hands are drawn whole from a picture of their own, *"which you will show in place of the raised hand sprites ONLY on the unmarked sprites (unmarked meaning not marked as "has shoulders already")"*. The picture is one hand, sixteen pixels by eight: *"put it at the 2nd 8x8 tile from the top, and they'll be 16x8, so you'll have to mirror them and place them side-by-side"*. It stands on the second row of the body's tiles, and its mirror beside it is the other hand. It was checked over a mock-up with a narrow face for an icon, where the cut showed.

It is made as the shoulders are and not shipped as a picture: the hand's own tile from the art extracted from the player's cartridge, with the pixels drawn over it kept in the source. It is saved beside the extracted art when it is missing, and a game that cannot make it starts anyway and draws the cartridge's hands.

Luigi's raised hands are whole without his head's tiles, and were left as they are: *"Yeah luigi is fine"*. His raised arms are not, as the narrow face showed: the head's lower tile carries their lower part, beside the bottom of his face, and it went with the head. *"wait, it looks like there already *is* a sprite for this, you've just replaced the up arms with the shoulders"*: the arm is drawn from that tile, its face pixels left out, eight pixels square at the tile's own place and mirrored for the other arm. With his arms up his standing shoulders went away, *"when he raises his hands, the shoulders need to go away FOR HIM ONLY"*, and then came back as a picture of their own for that pose, *"the luigi arms up under arms mode (in the mockup) needs a special version of the shoulders"*: his standing shoulders with the two outer pixels of their bottom row see-through, under his arms as Mario's are.

Like the shoulders, both pictures are made by the game and not shipped: *"as with last time, make sure that these assets are generated and not packaged"*.

Mario's shoulders and his raised hand were then redrawn over a run of mock-ups, each showing the game's own body with the cartridge's hand tile left out, as the game leaves it out. His shoulders are see-through above their outline, which stands one row lower than before. His hand was reshaped, and its glove is the lightest shade, as Luigi's gloves are: on the cartridge the inside of a glove is the lightest shade, the one an object does not draw, so a glove in the light shade reads grey beside his.

## Implementation details

| What | Where |
|---|---|
| The profile and its document | `src/state/player_profile.{h,cpp}` — `PlayerProfile`, `Username`, `ProfileIcon`; document `"profile"`, version 2, 105 bytes, the controls page's flag among them, and `migrateProfileV1ToV2` from version 1 |
| The figures | `ProfileFigures` (`src/state/player_profile.h`); `src/systems/profile_figures.{h,cpp}` — `profileFigures`, over `lifetimeTotals`, `twoPlayerTotals` and `achievementsUnlocked` |
| The pages | `ProfilePage`, `profilePagePlace` and `profilePageAt` (`src/render/screens/profile/profile_state.h`); `pageRows` and the shared selector's picture (`screen.cpp`); `pageSelectorLayout` and `pageSelectorAt` (`layout.h`); `changePage` (`profile.cpp`), the shared selector's law |
| Another player's profile | `ProfileSubject`, `ownProfileSubject` and `subjectOf` (`src/render/screens/profile/screen.{h,cpp}`); opened from the Room menu by `openProfileOf`, the seat it shows `ProfileScreenState::viewingSeat` (`src/render/screens/profile/profile.h`, `profile_state.h`) |
| Hide My 1P Stats | `Settings::hideSinglePlayerStats` (`src/state/settings.h`), settings schema 12; `EditProfileRow::HIDE_STATS`, `kHideStatsLayout` and `ProfileWiring::settings` (`src/render/screens/profile/`); `linkedProfile`'s `showSinglePlayer` and `LinkedProfile::singlePlayerShown` |
| The menu's `user` group | `ConnectMenuRow::PROFILE`, `connectMenuRowSelectable`, `returnToConnectMenu` (`src/render/screens/connect/`) |
| The states | `PROFILE` (`$6C`), `EDIT_PROFILE` (`$6D`), `ICON_EDITOR` (`$6E`), `ICON_LIBRARY` (`$6F`) and `USERNAME_REQUIRED` (`$70`) in `include/kirpich/game_state.h` |
| The screens' logic | `src/render/screens/profile/profile.{h,cpp}` — `openProfile`, `openUsernameRequired`, the three handlers, `ProfileWiring`; their state, `ProfileScreenState`, is a member of `GameContext` |
| The pictures | `src/render/screens/profile/screen.{h,cpp}`, and `layout.h`, which holds every word and position; the faces, `RoleFace` (`src/render/components/role_face.{h,cpp}`) |
| Asking for a username | `UsernameSetQuery` (`src/systems/title_screens.h`), which two-player Start asks; the notice, `USERNAME_REQUIRED`, its words `kRequiredPassages` (`src/render/screens/profile/layout.h`) drawn by `NoticeLines` (`src/render/components/notice_lines.{h,cpp}`) |
| The profile as the other copy has it | `LinkedProfile` and `linkedProfile` (`src/state/player_profile.{h,cpp}`); `LinkState::opponentProfile` and `opponentIconPending` (`src/state/link_state.h`), kept through a reset by `softReset` (`src/systems/boot.cpp`) |
| Its crossing | `LinkMessage::PROFILE` and `ProfileFrame` (`src/systems/link_transport.{h,cpp}`), 151 bytes; `kLinkWireVersion` 13 |
| The card | `PlayerCard` and `wonLostText` (`src/render/components/player_card.{h,cpp}`) in a `BoxBorder` (`box_border.{h,cpp}`), placed by `kCardLayout` (`src/render/screens/connect/layout.h`), 152 × 32 |
| The names and icons on the two-player screens | `src/systems/two_player_names.{h,cpp}` — `twoPlayerSides`, `sideName`, the places, `writeHeightScreenNames`; `src/render/two_player_names.{h,cpp}` — `HeightScreenIcons`, `RoundIcon`, `StackedTitleNames`, `StackedTitlePlates`, `ResultNames`, `ResultIcons`, `WinnerIcon`, `WinnerShoulders`, `WinnerRaisedHands`, `WinnerRaisedArms` and when each is drawn; the profile, `TwoPlayerWiring::profile` and `installTwoPlayerVictoryHandlers` |
| The winner's shoulders | `shouldersFromFace`, `shouldersFromSheet`, `shouldersArt` and the three art tables (`src/render/shoulders_pixels.{h,cpp}`); `ensureWinnerPicturesPresent` and `winnerPicturePng` (`src/assets/winner_pictures.{h,cpp}`), over `writeIndexedPng` (`src/assets/png_writer.{h,cpp}`); `TileAtlas::marioShoulders`, `luigiShoulders` and `luigiArmsUpShoulders`; the library's mark, `IconLibrary::wearsShoulders` and `iconWearsShoulders` |
| Mario's raised hands | `raisedHandFromTile`, `raisedHandFromSheet` and `kMarioRaisedHandArt` (`src/render/raised_hand_pixels.{h,cpp}`), over `linkCableTile` and `linkCableSheet` (`src/render/sheet_tile.{h,cpp}`); `TileAtlas::marioRaisedHand`; `WinnerRaisedHands` and `winnerHandObjects` (`src/render/two_player_names.{h,cpp}`) |
| Luigi's raised arms | `raisedArmFromTile`, `raisedArmFromSheet` and `kLuigiRaisedArmMask` (`src/render/raised_arm_pixels.{h,cpp}`), over the same tile reader; `TileAtlas::luigiRaisedArm`; `WinnerRaisedArms` (`src/render/two_player_names.{h,cpp}`) |
| The icon editor | `src/render/screens/icon_editor/` — `IconEditorState` (a member of `GameContext`), `IconEditorWiring`, `openIconEditor`, the tools in `applyIconTool`, and its canvas, sidebar and tool icons |
| The icon library | `src/render/screens/icon_library/` — `IconLibraryState` (a member of `GameContext`) with `IconLibraryView`, `IconLibraryChoice` and `IconLibraryQuestion`, `IconLibraryWiring`, `openIconLibrary`, `openCustomIconsAt`, `libraryHolds`, the sets screen's rows, the paged grid and its arrows, and its screen; the built-in icons, `libraryIcons` and `loadIconLibrary`, and the kept icons' sheets, `syncCustomIconSheets` (`src/render/icon_library.{h,cpp}`) |
| The icons a player keeps | `src/state/custom_icons.{h,cpp}` — `CustomIcons`, `addCustomIcon`, `removeCustomIcon`, `customIconsHold`; document `"custom-icons"`, version 2, 96 bytes an icon, with `migrateCustomIconsV1ToV2` from version 1's count byte |
| The editor's second page | `IconMenuPage`, `pageOf` and the rows `SAVE_TO_LIBRARY`, `IMPORT`, `EXPORT` (`src/render/screens/icon_editor/icon_editor_state.h`); the page arrows and `menuPageArrowAt` (its `layout.h`); `IconEditorWiring::customIcons` and `saveCustomIcons` |
| Import and export | `IconFileState` (`icon_editor_state.h`); `IconFileRequest`, `IconFileAnswer`, `IconEditorWiring::openFile`, `pollFile` and `openCustomIconsAt` (`icon_editor.h`); the question `import where?`, `StackedChoiceQuestion` and `stackedChoiceFrame` (`render/components/yes_no_question.h`, `systems/yes_no_question.h`); the notice's words `kImportFailedLines` (its `layout.h`), drawn by `WarningNotice` (`src/render/components/warning_notice.{h,cpp}`); the PNG, `iconPng`, `iconFromPng`, `withPngSuffix`, `writeIconFile` and `readIconFile` (`src/assets/icon_file.{h,cpp}`); the dialog, `FileDialog` (`src/assets/file_dialog.{h,cpp}`), shared with the first start |
| The icon's picture | `ProfileIcon` (`src/render/components/profile_icon.{h,cpp}`) over an `IconSheet` (`src/render/icon_sheet.{h,cpp}`) |
| The canvas's tiles and colors | `TileAtlas::solid` (`src/render/solid_cells.h`), its checkerboard `kTransparentCell` among them, `TileAtlas::preview` and `updatePreviewPalette` (`src/render/tile_atlas.{h,cpp}`) |
| The faces as pixels | `gameplaySheet`, `faceFromSheet` and `marioFacePixels` (`src/render/face_pixels.{h,cpp}`) |
| The mouse | `PointerState` and `pointerState` (`src/systems/input.{h,cpp}`), through `GameStateDispatcher::tick` |
| The back arrow | `src/systems/back_button.h`, with its picture in `src/render/components/back_button.{h,cpp}` |
| The question | `src/systems/yes_no_question.{h,cpp}`, with its picture in `src/render/components/yes_no_question.{h,cpp}` |
| The name's wheel | `kNameWheel` in `src/systems/text_field.h`, which a rotation's name shares |
| Typed text | `profileNaming`, joined by `textFieldFocused` (`src/systems/text_input.h`) |
| The host | `src/main.cpp` — the loads, the icon's upload and the other player's, the profile the link sends, the library's load and the kept icons' sheets, the three wirings and their saves, the icon editor's file dialog, the title screen's query, the profile two-player play reads, the screens' frames |
| Tests | `tests/test_player_profile.cpp`, `tests/test_custom_icons.cpp`, `tests/test_profile_screens.cpp`, `tests/test_icon_editor.cpp`, `tests/test_icon_file.cpp`, `tests/test_icon_library.cpp`, `tests/test_profile_icon.cpp`, `tests/test_yes_no_question.cpp`, `tests/test_player_card.cpp`, `tests/test_two_player_names.cpp`, `tests/test_winner_shoulders.cpp`, `tests/test_winner_hands.cpp`, `tests/test_winner_arms.cpp`, the name and icon cases in `tests/test_two_player_setup.cpp`, `tests/test_two_player_victory.cpp` and `tests/test_two_player_match.cpp`, the username cases in `tests/test_title_screens.cpp`, the profile cases in `tests/test_link_transport.cpp` and the notices' in `tests/test_connect_screens.cpp` |

## Open questions / future work

- **Which icons join the library.** The seven pieces are the first idea. There is room for twenty-two more.
- **Grayscale pictures with transparency.** Read once the engine's decoder carries their transparency; refused until then.
