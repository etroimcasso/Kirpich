# Serial protocol

**Date:** 2026-12-14 **Status:** Complete — the cable, connecting two copies, the setup screens, the round, the match and a dropped link are written; the opponent's field is two-player play's ([`multiplayer.md`](multiplayer.md))

## Concept

Two Game Boys play head to head over a link cable, and everything they agree on — who is the master, which music, whose starting height, the garbage and the pieces both boards start from, when the round begins — travels as single bytes in an order the game fixes. Kirpich keeps that protocol as the game has it and carries its bytes between two copies of the game over the engine's networking. The protocol is the game's own; the engine's link is the cable.

The request was: *"make sure you understand the game's original serial protocol for connections, because that needs to be implemented and sent over the network"*, and *"we do the original as the base, and add the opponent board on top"*. Read together: the handshake, the roles, the codes, the states and the barriers are written as the game runs them, and anything two-player play adds travels beside them without changing a byte they carry.

## What exists

- The cable: a transfer, the shift register, the serial interrupt's phases, the handshake that elects the master and the slave, the master's once-a-frame send, and the barrier.
- Connecting two copies: the connection menu, hosting and joining by address or on the local network, the pairing both players accept, and the handshake the host clocks ([`connecting.md`](connecting.md)).
- The title screen's two-player Start and its poll, and the attract demo's exit, which tells the other copy to leave its demo too.
- The music screen, the height screen, the round's own screen, the bulk transfer that gives the slave the master's starting garbage and piece list, and the preparation that ends at the round's first piece.
- The transport over the engine's link, and the beat that connects it to the frame.
- The round's status exchange, the attacks, the pause, the round's end and its barrier, the victory and defeat screens, the win tally and the rematch ([`multiplayer.md`](multiplayer.md), [`victory-defeat-screens.md`](victory-defeat-screens.md)).
- The round's rules, sent from the master to the slave: its heart rule, and the rules the host set for the game.
- The other copy leaving, and the notice it raises.

The opponent's field drawn beside the player's is two-player play's, on top of the protocol ([`multiplayer.md`](multiplayer.md)). The guide is [`../engine/two-player.md`](../engine/two-player.md).

## Design decisions

### A transfer is two messages

On the cable a transfer swaps one byte each way at once, started by the master's clock. A network has no such swap, so a transfer is a CLOCK from the master and a SHIFT back, carrying what the other side's shift register held. Each side runs its serial interrupt on the byte it received, exactly where the game runs it. The handlers never see the network: they read the transfer flag and the receive byte as the game's handlers do.

### The one-transfer lag is kept

The slave loads its shift register at the end of a transfer, for the next one, so what the master reads is always one transfer behind what the slave's game code last wrote. Every exchange in the game — the music screen, the height screen, the barriers — is written around that lag. The shift register is therefore a field of its own (`LinkState::staged`), and the reply goes out before the interrupt loads it. Getting this wrong puts every exchange one byte out of step.

### Arrivals at the frame boundary

The game holds its serial interrupt off while a round's frame runs and lets it through in the wait for the next frame, so in a round a transfer is always seen at a frame boundary. The port reads what arrived before each frame's dispatch and sends after it, which is that cadence rather than an approximation of it. The protocol polls its transfer flag everywhere, so a reply that arrives a tick late stretches an exchange and breaks nothing.

### The waits that held the game still now span ticks

Three places on the cartridge stop the whole game until the cable answers: the title screen's two-player Start, and the syncs and bytes of the round start's bulk transfer. A frame cannot stop, so each became a state that waits across ticks. The handshake waits about a second for its answer and then treats the cable as empty, which is what the game does with nothing plugged in.

### The bulk transfer moves its two runs whole

At a round's start the master sends its ten rows of starting garbage and its 256-entry piece list, one byte per transfer, with the game's screen still and nothing else running. Over a network that is 356 round trips at every round's start — seconds on a local network, longer across the internet. The port sends the hundred cells as one message and the 256 entries as one message, between the same three sync exchanges the game makes, the same bytes in the same order. Sending them one byte per transfer was the alternative; it differs only in how long the start of a round takes.

### Simultaneous Start: the copy that dialed is the master

If both players press Start on two players in the same instant, both Game Boys clock the MASTER code, both read it, both become the slave, and both wait on each other for good. The cable never had an answer to this. The port breaks the tie by which copy opened the link: a copy still waiting for its own handshake's answer that receives the other's clock gives way if it was dialed, and the copy that dialed stands as master. Nothing else about the handshake changes.

### A reset hangs up

The transport belongs to the host, not the game state. A soft reset returns both the game and the cable's state to boot, and hangs the link up from any screen. Two Game Boys stay cabled through a reset, and the link first did the same; but then two-player Start on either copy went straight into a new game with none of the connection screens, so the reset parts the two copies and both start again from the connection menu.

### A starts the round as Start does

On the height screen the cartridge starts the round on the master's Start alone, where the music screen before it takes A or Start. The port takes A there too: *"the screen right before you start the 2 player game requires a Start press. A Confirm press doesn't work. That needs to change"*.

### Plugging the cable in is the game's own

The cartridge has no step for finding the other Game Boy: the cable is plugged in or it is not. Over a network the two copies have to find each other first, which takes screens the cartridge never had — the connection menu, the host's setup pages, Game Rules page, waiting and approval screens, and the joiner's four. Pairing a joiner uses four messages of the port's own (HELLO, WELCOME, REFUSED, CONFIRM) before any of the game's bytes cross, and the host clocks the handshake once both players have accepted, so both copies reach the music screen with nobody going back to the title. The design is [`connecting.md`](connecting.md).

### A rematch goes straight to the round

The game reaches a rematch's round start through two jumps to unlabeled addresses. Walking the instruction sizes from the section origin places both: the difficulty init jumps into the height screen's round start just past its object clear, and that jumps into the round init just past its screen-off call. So on a rematch the difficulty init lays its brick row, the master lays its garbage, and both copies run the whole round init in the same frame. The height screen, the two faces, the music call and the tally clear are first-round only, and a rematch starts at once with the first round's heights and music and a piece list drawn fresh. The port does the same.

### The one-player config screen turns the cable off

The config screen a one-player game starts from disables the serial interrupt and empties the shift register. The end of every frame turns it back on whenever the two-player flag is set, and on the title screen that flag is the cursor's position, so a player who moves the cursor to two players has the cable listening again by the end of that frame. Between the two, a copy answers the other copy's clocks and reads nothing they carry. The port keeps the switch as a field (`LinkState::serialEnabled`) and both of the game's writes to it: the config screen's, and the frame's end, in `linkBeat`.

### The other copy leaving shows a notice

The cable could not tell that the other Game Boy had gone. The game reads a zero on the wire as the other side leaving only during the handshake, so a reset or an unplugged cable in the middle of a match leaves the other player waiting at whatever screen they were on. The request for the port was: *"I want the dropped connection to display a message saying it's happened before a confirmation press from the player proceeds back to the title screen or the soft reset, so they know what happened. Like a little message pops up letting them know, like our achievements dialog is."*

So a copy that sees the other leave — the connection falling, which is also what quitting a round to the title screen and the reset chord do, or a LEFT message over a connection that stays up — ends its round and its match as abandoned, returns the protocol to boot, and shows a notice with a warning icon and the words CONNECTION DROPPED; Confirm or Start goes to the title screen. The icon was described as *"take the arrow sprite we use in settings and have it face upward, take the outline, make the outline a little thicker, and then pop the "!" character inside the negative space inside the arrow's outline as the warning indicator"*, *"like how MacOS and Windows used to have little icons in their error windows"*. On the title screen or anywhere a role has not been elected, nothing is shown: a title screen with nobody on the other end looks the same as one with somebody on it, and the title screen's cursor stays where it was. After the connection falls, they connect again from the connection menu. A reset falls under it — *"yes, always hang up on reset"* — so the reset chord hangs up from any screen, where a cable would have stayed plugged in through it.

### Heart crosses the link

The request was that *"2P should get heart stats too."* A two-player round plays at the master's heart setting: the master sends its rule in a RULES message at the end of the tick that lays the round, before the bulk transfer's first sync, and the slave takes it before anything moves. Both copies then play at one gravity and record the round under one heart flag. Each copy using its own setting was the alternative; it would let two players in one match play at different speeds and record one round two ways.

### The host's rules cross beside it

The host sets rules for the game it hosts, and every player in it plays by them ([`multiplayer.md`](multiplayer.md#the-hosts-rules-level-the-field)). They cross twice: the WELCOME gives them to the joiner as it is accepted, and the RULES message restates them at every round's start beside the heart rule. A reset leaves them standing while the two copies stay linked, so whichever copy starts the next match, it is still the host's game.

### The music screen's first exchange

The slave's first exchange on the music screen reads whatever its receive byte held — the handshake latched nothing there — so for one exchange its music is a byte outside the four choices. The game's own next byte corrects it. The port keeps the exchange as it is, and the music cursor and the music cue do nothing with a byte outside the four.

## Implementation details

| What | Where |
|---|---|
| The wire codes | `include/kirpich/serial_code.h` |
| The cable's state | `src/state/link_state.h` (`LinkState`, a member of `GameContext` beside `multiplayer`) |
| The exchange model, the handshake, the barrier, the link beat | `src/systems/serial_link.{h,cpp}` |
| The thirteen messages, the pairing and the transport | `src/systems/link_transport.{h,cpp}` |
| Connecting: the connect screens, the text field, the announce | `src/render/screens/connect/`, `src/systems/text_field.{h,cpp}`, `src/systems/link_discovery.{h,cpp}` |
| The setup screens | `src/systems/two_player_setup.{h,cpp}` |
| The round, the match | `src/systems/two_player_round.{h,cpp}`, `src/systems/two_player_victory.{h,cpp}` |
| The other copy leaving, and the notice | `src/systems/link_notice.{h,cpp}`, `src/render/screens/link_notice/` |
| The title screen's poll and Start, the demo's exit, the config screen's switch | `src/systems/title_screens.cpp`, `src/systems/demo.cpp`, `src/systems/menu_screens.cpp` |
| The beat in the frame | `src/main.cpp`, around `dispatcher.tick` |
| Tests | `tests/test_serial_link.cpp`, `tests/test_two_player_setup.cpp`, `tests/test_two_player_round.cpp`, `tests/test_two_player_victory.cpp`, `tests/test_two_player_match.cpp`, `tests/test_link_notice.cpp`, `tests/test_link_transport.cpp`, `tests/test_connect_screens.cpp` |

The handshake waits `kHandshakeWaitTicks` (60) ticks. A CLOCK, SHIFT, LEFT, REFUSED, PAUSE or CONFIRM is four bytes on the wire, a RULES or WELCOME five, a HELLO 20, a PROFILE 86, the garbage block 103, a field 199 and the piece list 259.

## Open questions / future work

None.
