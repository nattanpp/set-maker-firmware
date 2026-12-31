# SET-MAKER for the FM-1: the user guide

Firmware version 4.1.0. Made by `tools/gen_userguide.py`; the page sections are built from the same tables as `docs/FM1-BUTTONS.md`.

Set-maker is firmware for the M-VAVE FM-1 synthesizer. Its keys play bell rings: 200 of them, 60 measured on the Lurie Carillon and 140 synthetic. You make a set by keeping some of those rings and leaving the rest out, one of four ways. The FM-1 plays what you kept, shows what you left out, and lets you hear both. The site, [set-maker.eu](https://www.set-maker.eu/), is the demo. This firmware is the instrument.

This guide needs no knowledge of code. It starts with putting the firmware on the FM-1, then the idea, the panel, every page, the tasks people do most, the settings that are yours, and what to do when something does not work. Every picture is a screen as the firmware draws it.

How far to trust it: the sentences were written from the firmware's own source and checked against its screens by tests on a computer. If a button on your FM-1 does something else than this guide says, that is a bug, and worth reporting.

## Contents

- [Getting started](#getting-started)
- [The idea](#the-idea)
- [The panel at a glance](#the-panel-at-a-glance)
- [Every page](#every-page)
- [What people do most](#what-people-do-most)
- [Your settings](#your-settings)
- [Start-up, standby and saving](#start-up-standby-and-saving)
- [When something does not work](#when-something-does-not-work)
- [Words used here](#words-used-here)
- [Licence and credits](#licence-and-credits)

## Getting started

### What you need

- An M-VAVE FM-1 and a USB cable that carries data (some cables only charge).
- A computer. To install in a browser, Chrome or Edge on that computer (Safari and phones cannot). To install from a terminal, a Mac or Linux computer.
- The latest release of the firmware, from the project's [releases page](https://github.com/nattanpp/set-maker-firmware/releases/latest).

### Try it in a browser first

The [site](https://www.set-maker.eu/) has the firmware itself, running in the page on a drawing of the FM-1, so you can hear it and press its buttons before you install anything. Open the page **Try the FM-1**. Sound starts when you first touch the panel.

- **Keys.** Click them, or play them with two rows of your computer's keyboard. The rows go by their place on the keyboard, whatever its layout: the home row plays the white keys from F3, and the row above it plays the black keys between them. On a French keyboard that is **Q S D F G H J K L M** for the white keys and **A Z E R T Y U I O P** above them (as on a piano, there is no black key between two of them, so T and I are left out, and so is the first A). On an English keyboard it is **A S D F G H J K L ;** and **Q W E R T Y U I O P**. Hold **Shift** for the octave above. The button under the panel, **Key letters**, shows the letters on the keys.
- **Click the screen.** On the pages that are lists (EXHIBITION, TRACKS, LANES, VOICE, LFO, TOUCH, HANDS, ARPEGGIO, EFFECTS, and MAKE on Ordering), click a row to put the cursor on it, click it again to step its value, and **Shift** and click, or a right click, to step it back. On GLOBAL, click an option to choose it. On HELP, click the right of the screen for the next card and the left for the one before. Nothing is drawn for this: it is the same as turning SELECT and ALGORITHM. The FM-1 itself has no touch screen, so this is for the page only.
- **French.** The page can show its own words in French. The FM-1's screens are the firmware's and stay in English.

### Before you install

Installing replaces the firmware that is on the FM-1, so save what you want to keep first. The way back is always there: the [FM-1 Firmware Hub](https://thefirmwarehub.com) offers **Back to official V15**, and holding **OCT-** while you switch the FM-1 on starts the USB rescue (no sound, only the updater). Installing is at your own risk.

### Install in a browser (nothing to set up)

1. Download `fm1-install-4.1.0.html` from the release and open it in Chrome or Edge on your computer.
2. Switch the FM-1 on and connect it with the USB data cable.
3. Press **Find my FM-1**. The browser asks once for permission to use MIDI. Allow it.
4. Press **Install**. Keep the tab open and in front until the page says it is done. The page holds the package, and checks it before it sends anything.

If the page says the FM-1 did not come back, switch it off and on again.

### Install from a terminal (Mac or Linux)

Download `dinghy-4.1.0.fwsc` from the same release, get the project's source (clone the repository or take the release's source archive), and run:

```sh
sh tools/fm1_install.sh dinghy-4.1.0.fwsc
```

The first time, it makes its own small Python environment and asks before it writes anything. `sh tools/fm1_install.sh --info` tells you what runs on the connected FM-1. On Windows, or to do it by hand: `pip3 install mido python-rtmidi`, then `python3 tools/fm1_install.py dinghy-4.1.0.fwsc`.

### The first minute

At power-on the screen shows the start-up page for 1.8 seconds (a bell, SET-MAKER, the version, and a bar of eight segments that fills). Any touch ends it. Then you see MAKE with the Control way: 12 rings kept, and the spread of the set in cents.

1. Play the first key. It plays the first ring of the set.
2. Press **ARP** and play it again. The keys now play the rings the set left out. Press ARP again to go back.
3. Press **PRESETS** to go through the four ways, and **HOME** to see the pitch map and the keyboard.
4. Press **SAVE** for the label: the set, in words.
5. Press **PLAY** to play the set, and again to stop.

### Updating

Install the new version the same way, over the old one. Settings are kept in the FM-1's memory. A version that changes what is saved starts from the defaults once, and says so in its changelog; version 4.1.0 keeps the saved format of 3.6.

## The idea

**A set is what it leaves out.** Of the 200 rings in the pool, a set keeps some and leaves the rest. Pitch is the given: in a set a ring is never transposed and a key never bends it. What you work is the tone, and what you choose is where the boundary falls. The four ways draw it differently:

| Way | The boundary is drawn by | Keeps (as it starts) |
| --- | --- | --- |
| Control | a target pitch and a tolerance in cents | 12 rings |
| Correction | the same, and the rings outside it are cut (retuned toward the target) rather than dropped | 40 rings, 34 of them cut |
| Gathering | sixteen chips: origin, register, length, overtones, section | 60 rings |
| Ordering | a ladder: order, scale, origin, register, ring length, duplicates, gap | 200 rings, in order |

Everything on the screen is worked out from the set you made: the counts, the spread in cents, the seven lines of the label, and what the set leaves out (the rings, the sources the pool was drawn from, the bowls a maker made). Nothing is typed in.

**One key, one bell, and no two strikes alike.** A key strikes one ring (more only when you ask: HANDS chord, or the TRACKS switch "keys on all tracks"; the status bar then shows x2 to x9). The rings are played so that a key sounds as the note it is: in a measured bell a partial that is not an octave of the pitch can outweigh the pitch partial by 25 dB, and then the key rings as another note, as if two bells were struck; here none may outweigh it by more than about 3 dB. And no strike repeats exactly: each varies a little in loudness, in the level and decay of every partial and in the tuning of every partial but the pitch; every partial swells and fades slowly, at its own rate, as the two close tones of a real bell's partial beat; and the strike lands with a short, dull tick. None of it moves a ring's pitch.

**Harder is brighter.** A bell struck softly is darker as well as quieter: the partials above its pitch fall away faster than the low ones. Every strike now does this (the TOUCH page's hardness does not go under 4: a row at 0 reads AUTO and does the same). The partials above the ring's own pitch are held back, the more the higher they sit and the softer the strike: against the pitch partial, by about 0.6 dB at a velocity of 100, 1.8 dB at 64 and 3 dB at 30 on average for the partials above the pitch, and never by more than 12 dB (4.1 halved the darkening: it was twice that, and bells lost their ring). The pitch partial and anything below it are not held back, so the key still sounds as its note. A hard strike (127) is the ring as measured. A darker strike is not made quieter: what is held back is made up, so a ring is as loud as its velocity says, as before (at a velocity of 100 every ring is within 1.6 dB of what it was), and only its colour moves. The FM-1's own keys feel no velocity, so the speed of your hand gives it (TOUCH, dynamics: at 0 it still counts a little, as 3, from about 88 for a key after a pause to 111 in a roll); a keyboard with velocity, MIDI, the loops you keep and the accent of a rhythm bring their own.

The one exception to the pitch rule is the free mode, which you switch on yourself on VOICE: the 27 keys become the semitones of one ring. The other is the Correction cut, which is that way's whole point.

## The panel at a glance

| Control | What it does |
| --- | --- |
| Keys | Play the members of the current list, lowest to highest, 27 to a bank. In a set a key never transposes. |
| OCT- and OCT+ | The previous or next bank. Both together: back to the first bank. In the free mode they are the octave. On GLOBAL they set when the screen sleeps. |
| PRESETS | The way: Control, Correction, Gathering, Ordering. Going back to a way keeps what you made there. |
| HOME | MAKE. Again: the pitch map. Again: the keyboard. Held with SELECT turned: the page picker. |
| SAVE | LABEL, the set in words. |
| EDIT | TONE, one ring's tone. Again: the next picture of the ring. Held: the scope. |
| SEQ | EXHIBITION. Again: TRACKS. Again: LANES. Held: the lanes. |
| GLO | GLOBAL. Again: back to MAKE. Held: standby. |
| LFO | VOICE. Again: LFO, TOUCH, SCULPT, HANDS, then back. Held: HELP, which opens on what each knob and button does on the page you came from, then the panel, what is hidden, the symbols, about. |
| ARP | Tap: the rings the set left out. Held: the ARP page, then STEPS, SHAPE, KEEP, then back. |
| REC | Collect the set into the exhibition. On GLOBAL it is tap tempo. |
| PLAY | Play the set; again to stop. On GLOBAL it starts and stops the clock. |
| ENV | Play the set as one. On the bowl picture it clears every bell. Its job changes page by page (see below). |
| FX | EFFECTS. Held 0.7 s: reset the page you are on. |
| SEL | Its job changes page by page (see below). |
| SELECT and ALGORITHM | Move between rows, and change the row under the cursor. |
| K1 to K4 | The four knobs. Each page says what they do, and a row of small chips above the bottom bar shows it. |
| F3 and G5 together | The lowest and the highest key: silence. Every ring, loop and the clock stop. |

A tap of HOME, EDIT, SEQ, GLO and (on some pages) SEL acts when the button is let go, a few tens of milliseconds later, because held, each of them means something else.

## Every page

Each page below has the screen as the FM-1 draws it, and beside it each control with what it does there.

### Everywhere

These two cards are not screens of their own. They say what holds on every page: how to move about, and what the keys, the octave buttons and the transport do wherever you are.

#### Every page: moving about

![Every page: moving about: the screen, and what each control does](fm1-buttons/everywhere-pages.png)

| Control | What it does |
| --- | --- |
| HOME | MAKE. Again: PITCH MAP, again: KEYBOARD. It acts when it is let go. Held, with SELECT turned: the page picker, and letting go goes to the page shown. |
| SAVE | LABEL. |
| EDIT | TONE. Again: the next picture (bars, bowl, decay, spectrum, sand, scope, waterfall, orbit). The bowl picture is a pool of still water: every ring that sounds puts its bowl in it and ripples cross the whole pool; the decay picture gets a cursor that runs along its time. Held 0.7 s: the scope; held again: back to the bars. |
| SEQ | EXHIBITION. Again: TRACKS, again: LANES. Held 0.7 s: LANES; held again: back to EXHIBITION. |
| FX | Tap: EFFECTS, and back to where you were. Held 0.7 s: reset the page you are on (each card says what that does). |
| LFO | Tap: VOICE; again: LFO; again: TOUCH; again: SCULPT; again: HANDS; again: back to where you were. It acts when it is let go. Held 0.7 s: HELP, four cards (the panel, what is hidden, the symbols, about; SELECT or ALGORITHM turns them); held again: back to MAKE. |
| GLO | Tap: GLOBAL; again: back to MAKE. It acts when it is let go. Held 0.7 s: the STANDBY: the sound and the clock stop, the lights go out and the screen goes dark (on the FM-1 its backlight too); the next touch of any kind, a key, a button, a knob or a MIDI message, wakes it, and only wakes it. |
| PRESETS | The way: Control, Correction, Gathering, Ordering. On GLOBAL it also returns to MAKE. |

Lights: HOME lit on MAKE, PITCH MAP and KEYBOARD; SAVE on LABEL; EDIT on TONE; SEQ on EXHIBITION, TRACKS and LANES; FX on its page and while any effect is on; LFO on VOICE, LFO, TOUCH, SCULPT, HANDS, ARP and STEPS, and while an LFO is going somewhere; GLO on GLOBAL.

#### Every page: the sound

![Every page: the sound: the screen, and what each control does](fm1-buttons/everywhere-sound.png)

| Control | What it does |
| --- | --- |
| Keys | Each key plays its ring. SEL held and a key: the cursor goes to that ring (TONE, PITCH MAP, KEYBOARD). |
| F3 + G5 | The lowest and the highest key together: silence. Every ring, loop and the clock stop. |
| OCT- OCT+ | The bank of 27 keys, down or up: the keys play the next 27 rings. Both together: the first bank. In the free mode (VOICE) they are the octave instead, and both together are the middle. |
| PLAY | Play the set, or stop. EXHIBITION: all four sets together. TRACKS and LANES: the loops. GLOBAL: the clock. |
| ARP | Tap: hear the rings the set left out; again: back to the set (on GLOBAL it is the second card instead). On the ARP page: the arpeggio on or off; on the STEPS page: the dice. Held 0.7 s: the ARP page; held again: STEPS; held again: SHAPE; held again: KEEP; held again: back to where you were. |
| REC | Collect this way's set in the exhibition. On GLOBAL: tap the tempo. On STEPS: write. On KEEP: record. |
| K3 | The brightness, which is the filter's cutoff (the same one VOICE shows), on every page except FX (echo), VOICE (cutoff itself), LFO (the second LFO's rate), TOUCH (bloom), SCULPT (the light's depth), HANDS (glide), ARP (range), STEPS (gate) and GLOBAL (tempo). Each turn says BRIGHTNESS and the percent. From fully open, turn it down to close a low-pass; turn it up to open it again. It is never the volume: the panel's MASTER knob is that, and the software level is on GLOBAL (ALGORITHM). |

Lights: OCT- and OCT+ lit while there is a bank (or, in the free mode, an octave) that way; ARP lit while you hear what the set left out, while the arpeggio runs, and on the ARP, STEPS, SHAPE and KEEP pages; REC lit when this way's set is collected (on KEEP: while a take or an overdub is recorded); PLAY lit while sound plays and blinking on the beat while the clock runs; each key glows where it has a ring and brightly while that ring sounds.

### Make a set

MAKE is where a set is made. PRESETS chooses the way (Control, Correction, Gathering or Ordering) and HOME shows that way's page. Each way draws the boundary of the set differently, and each page has its own rows. SELECT moves between rows, ALGORITHM changes the row under the cursor, and the four knobs are the first four rows. LABEL is what the set says about itself.

#### MAKE: Control

![MAKE: Control: the screen, and what each control does](fm1-buttons/make-control.png)

| Control | What it does |
| --- | --- |
| SELECT | The target, from ring to ring. |
| ALGORITHM | The target, in cents. |
| K1 | Tolerance, in cents (0 to 300): how far from the target a ring may be and stay. |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| ENV | Play the set as one, all rings at once; again: stop. |
| FX | Held: the way back to where it started. |

Lights: ENV lit while the set plays as one.

#### MAKE: Correction

![MAKE: Correction: the screen, and what each control does](fm1-buttons/make-correction.png)

| Control | What it does |
| --- | --- |
| SELECT | The target, from ring to ring. |
| ALGORITHM | The target, in cents. |
| K1 | Tolerance, in cents (5 to 200). |
| K2 | Range, in cents (40 to 400): how far a ring may be cut to reach the target. |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| SEL | Tap: cut every ring that needs it. Held 0.7 s: take every cut back (HOLD SEL: UNDO is on the screen while there are cuts). |
| ENV | Play the set as one, all rings at once; again: stop. |
| FX | Held: take every cut back. |

Lights: ENV lit while the set plays as one.

#### MAKE: Gathering

![MAKE: Gathering: the screen, and what each control does](fm1-buttons/make-gathering.png)

| Control | What it does |
| --- | --- |
| SELECT | The cursor, over the sixteen chips. |
| ALGORITHM | The cursor, as SELECT. |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| SEL | Switch the chip under the cursor on or off. |
| ENV | Play the set as one, all rings at once; again: stop. |
| FX | Held: every chip back to where it started. |

Lights: ENV lit while the set plays as one.

#### MAKE: Ordering

![MAKE: Ordering: the screen, and what each control does](fm1-buttons/make-ordering.png)

| Control | What it does |
| --- | --- |
| SELECT | The cursor, over the nine rows. |
| ALGORITHM | The value of the row under the cursor. |
| K1 | Duplicate width, in cents (0 to 100): rings this close count as duplicates. |
| K2 | Gap, in cents (50 to 400): a jump wider than this is a gap. |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| SEL | Flip the direction of the order. |
| ENV | Play the set as one, all rings at once; again: stop. |
| FX | Held: the order back to where it started. |

Lights: ENV lit while the set plays as one.

#### LABEL

![LABEL: the screen, and what each control does](fm1-buttons/label.png)

| Control | What it does |
| --- | --- |
| SELECT | The field of the label (eleven of them). |
| ALGORITHM | Scroll a long field. |
| K3 | Brightness (no chip: the label has none). |
| ENV | Play the set as one, all rings at once; again: stop (no chip). |

### Look at the rings

Three ways to see the rings: the pitch map and the keyboard (HOME again, and again), and TONE with the pictures of one ring (EDIT, and EDIT again to turn through them). Everything on them is worked out from the set and the sound, never typed in.

#### PITCH MAP

![PITCH MAP: the screen, and what each control does](fm1-buttons/map.png)

| Control | What it does |
| --- | --- |
| SELECT | The cursor: the next ring, or the one before. |
| ALGORITHM | The cursor, ten rings at a time. |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| SEL | Tap: strike the ring under the cursor. Held with a key: the cursor goes to that key's ring. Held 0.7 s: pin the ring (again: let it go); the map then says, for the ring under the cursor, its interval to the pinned one and the beat between the two (in Hz: how often a second their nearest loud partials wobble against each other; the symbol goes grey when none are within 20 Hz). |
| ENV | Play the set as one, all rings at once; again: stop. |

Lights: SEL lit while the ring under the cursor sounds.

#### KEYBOARD

![KEYBOARD: the screen, and what each control does](fm1-buttons/keys.png)

| Control | What it does |
| --- | --- |
| SELECT | The cursor: the next key, or the one before. |
| ALGORITHM | The cursor, nine keys at a time. |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| SEL | Tap: strike what the key under the cursor reaches. Held 0.7 s: pin that ring (again: let it go); the key under the cursor then shows its interval to it and the beat between the two, in Hz. |
| ENV | Play the set as one, all rings at once; again: stop. |

Lights: SEL lit while the key's ring sounds.

#### TONE

![TONE: the screen, and what each control does](fm1-buttons/tone.png)

| Control | What it does |
| --- | --- |
| SELECT | The ring: next, or before. On the bowl picture the title and the numbers under the pool are the ring under the cursor's; every ring that sounds, whichever it is, has its bowl in the pool. |
| ALGORITHM | The ring, ten at a time. |
| K1 | Partials heard (1 to 8). |
| K2 | Decay: how long the ring is left to fade (x0.25 to x4). |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| K4 | Damping, on or off. |
| SEL | Tap: strike the ring. Held with a key: the cursor goes to that ring. Held 0.7 s: pin it (again: let it go). |
| ENV | On the bowl picture: clear every bell (every bowl leaves the pool, every ring is silenced, the water stays and stills; the chip says STOP). On the other pictures: play the set as one; again: stop. |
| EDIT | Again: the next picture. Held 0.7 s: the scope. |
| FX | Held: partials, decay and damping back to where they started. |

Lights: SEL lit while the ring under the cursor sounds; ENV lit while the set plays as one.

#### TONE: scope and tuner

![TONE: scope and tuner: the screen, and what each control does](fm1-buttons/scope.png)

| Control | What it does |
| --- | --- |
| SELECT | The ring: next, or before. |
| K1 | Partials heard (1 to 8). |
| K2 | Decay (x0.25 to x4). |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| K4 | Damping, on or off. |
| SEL | Strike the ring (held 0.7 s: pin it). A pinned ring is what the tuner measures against, within 10 cents; without a pin it is the way's target. |
| ENV | Freeze the trace to read it; again: let it run. Leaving the page lets it run. |
| EDIT | Held 0.7 s: back to the bars. |

Lights: SEL lit while the ring sounds; ENV lit while the trace is frozen.

#### TONE: waterfall

![TONE: waterfall: the screen, and what each control does](fm1-buttons/waterfall.png)

| Control | What it does |
| --- | --- |
| SELECT | The ring: next, or before. |
| K1 | Partials heard (1 to 8). |
| K2 | Decay (x0.25 to x4). |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| K4 | Damping, on or off. |
| SEL | Strike the ring (held 0.7 s: pin it). The picture is the spectrum of everything that sounds, one row every 50 ms, the newest at the top and four seconds in all: a struck ring is a line that thins as its partials die. |
| ENV | Freeze the picture to read it; again: let it run. Leaving the page lets it run. |
| EDIT | Again: the next picture. Held 0.7 s: the scope. |

Lights: SEL lit while the ring sounds; ENV lit while the picture is frozen.

#### TONE: orbit

![TONE: orbit: the screen, and what each control does](fm1-buttons/orbit.png)

| Control | What it does |
| --- | --- |
| SELECT | The ring: next, or before. |
| K1 | Partials heard (1 to 8). |
| K2 | Decay (x0.25 to x4). |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| K4 | Damping, on or off. |
| SEL | Strike the ring (held 0.7 s: pin it). The wheel is the pitch of everything that sounds: one orbit for each octave, the highest outside, and round it the note, C at the top. Each partial is a dot, larger and darker the louder it is, and it fades for about a second after it is gone. |
| ENV | Play the set as one; again: stop. |
| EDIT | Again: back to the bars. Held 0.7 s: the scope. |

Lights: SEL lit while the ring sounds.

### Collect and play

REC collects the set you are making into the exhibition. Four sets can be collected, one for each way. The exhibition plays them together, TRACKS mixes them as a multitrack with a fifth track for the rings none of them kept, and LANES shows the loops side by side.

#### EXHIBITION

![EXHIBITION: the screen, and what each control does](fm1-buttons/exhibition.png)

| Control | What it does |
| --- | --- |
| SELECT | The way (four rows). |
| ALGORITHM | The listening mode: concert, all as one, layered, in sequence, in dialogue. |
| K1 | The listening mode, as ALGORITHM. |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| SEL | Play the selected way's set; again: stop. Not made yet: a notice says so. |
| ENV | Edit that set in the workshop: it opens on MAKE. |
| PLAY | All four sets together, in the chosen mode. Until all four are made, a notice counts them (n of 4). |
| FX | Held: clear the selected set. |

Lights: SEL and ENV lit when the selected way's set is made.

#### TRACKS

![TRACKS: the screen, and what each control does](fm1-buttons/tracks.png)

| Control | What it does |
| --- | --- |
| SELECT | The track (five: the four sets and, last, the rings none of them kept, played as they were measured; it sounds once a set is collected, and is empty when the sets between them keep all 200). |
| ALGORITHM | The selected track's level. |
| K1 | The selected track's level. |
| K2 | The loops' speed (three steps). |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| K4 | What the keys play: the working set, or every track that sounds (one key strikes that ring on each track). |
| SEL | Mute the track, or let it play. |
| ENV | Solo the track, or let the others play. |
| PLAY | Start the loops, or stop them. |
| FX | Held: levels, mutes and solos back to where they started. |

Lights: SEL lit while the track is muted; ENV lit while it is soloed.

#### LANES

![LANES: the screen, and what each control does](fm1-buttons/lanes.png)

| Control | What it does |
| --- | --- |
| SELECT | The track (five, the last one the rings none of the four sets kept). |
| ALGORITHM | The selected track's level. |
| K1 | The selected track's level. |
| K2 | The loops' speed (three steps). |
| K3 | Brightness: the filter's cutoff (see VOICE). |
| K4 | What the keys play: the working set, or every track that sounds (one key strikes that ring on each track). |
| SEL | Mute the track, or let it play. |
| ENV | Solo the track, or let the others play. |
| PLAY | Start the loops, or stop them. |
| FX | Held: levels, mutes and solos back to where they started. |

Lights: SEL lit while the track is muted; ENV lit while it is soloed.

### Shape the sound

The LFO button steps through six pages (VOICE, LFO, TOUCH, SCULPT, HANDS, then back to where you were). Hold the ARP button for 0.7 seconds and it steps through ARP, STEPS, SHAPE and KEEP. None of them moves a ring's pitch in a set.

#### VOICE

![VOICE: the screen, and what each control does](fm1-buttons/voice.png)

| Control | What it does |
| --- | --- |
| SELECT | The row (eight): the mode, the ring, attack, sustain, release, the filter's type, cutoff, resonance. |
| ALGORITHM | The value of the row under the cursor. |
| K1 | Attack: how long a key takes to come up, from none to 2.5 seconds. |
| K2 | Release: how long a let-go key takes to fade, from the quick damp to 10 seconds. Set, it beats the damping. |
| K3 | The filter's cutoff, from 100 Hz to 16 kHz. The other pages' K3 turns this same cutoff, as a brightness. |
| K4 | The filter's resonance (0 to 7). |
| SEL | SET (a key plays the set's ring as measured, nothing bends it) or FREE (the keys are semitones of one ring, the wheel bends it). The mode row's value picks how far the wheel reaches: 2, 7 or 12 semitones. |
| ENV | Hold (sustain at its top: a held key does not die away) or let it ring as the ring does. Sustain between: the decay slows by that much while the key is held. |
| OCT- OCT+ | In the free mode: the octave of the keys (seven of them); both together: the middle one, where C4 (the eighth key) plays the ring as measured. |
| PLAY | Play the set, to hear it. |
| FX | Held: the whole voice back to where it started (the set mode, no envelope, no filter). |

Lights: SEL lit in the free mode; ENV lit while a held key holds (sustain at its top).

#### LFO

![LFO: the screen, and what each control does](fm1-buttons/lfo.png)

| Control | What it does |
| --- | --- |
| SELECT | The row (eight): for each of the two LFOs, its rate, depth, shape and where it goes. |
| ALGORITHM | The value of the row under the cursor. A rate is 0.05 to 20 Hz, or on the beat (a bar, 2 beats, 1, a half, a quarter) at the tempo of the clock. |
| K1 | The first LFO's rate. |
| K2 | The first LFO's depth (0 to 8). |
| K3 | The second LFO's rate. |
| K4 | The second LFO's depth. |
| SEL | Where the LFO under the cursor goes: nowhere, the level (a tremolo), the cutoff, the pitch (free mode only: a vibrato of up to a semitone) or the sweep (the light of SCULPT moves along the partials, up to eight either way). |
| ENV | The shape of that LFO: sine, triangle, square, falling saw, steps (a new level each cycle). |
| PLAY | Play the set, to hear it. |
| FX | Held: both LFOs back to where they started (no depth). |

Lights: SEL lit while the LFO under the cursor goes somewhere.

#### TOUCH

![TOUCH: the screen, and what each control does](fm1-buttons/touch.png)

| Control | What it does |
| --- | --- |
| SELECT | The row (four): dynamics, hardness, bloom, life. |
| ALGORITHM | The value of the row under the cursor (0 to 7). The strip below shows the last key's strike and the eight partials as they sound now. |
| K1 | Dynamics: how much the speed of your playing matters. The FM-1's keys are switches, with no pressure, so a roll of keys is struck hard and slow single keys softly. At 0 it is not none while NATURAL is on: the speed of your hand still counts a little (full as 3: a key after a pause about 88, a roll about 111; light as 2: 92 to 107; against 70 to 127 at 7). With NATURAL off, 0 is none (every key 100). A keyboard with velocity or MIDI brings its own. |
| K2 | Hardness: how much a soft strike darkens the ring, by holding back the partials above the ring's own pitch, the more the higher they sit; the pitch and anything below it are never held back. A hard strike (127) is the ring as measured. 0 is not none while NATURAL is on: every strike already gets the natural amount (4 at full, 2 at light), and a row at 0 shows AUTO on the screen. With NATURAL off it is none, and shows OFF. |
| K3 | Bloom: how slowly a held key opens. The partials come in one after another from the ring's own pitch upward, a step taking 17 ms to 1.4 s. |
| K4 | Life: how much each strike differs from the last, in loudness and decay of each partial and in the tuning of every partial but the ring's own pitch, which is never moved. 0 is not none while NATURAL is on: every strike already varies a little (about the size of 3 at full, 2 at light), 7 is a lot. |
| SEL | STRUCK: a mallet that feels the speed of the hand (dynamics 4, hardness 4, bloom off, life 3). |
| ENV | BOWED: a held key that opens slowly and stays (dynamics 0, hardness 0, bloom 5, life 2, and on VOICE an attack of 3 and the sustain at its top). |
| PLAY | Play the set, to hear it. |
| FX | Held: dynamics, hardness, bloom and life back to 0 (the natural floor of each while NATURAL is on). |

Lights: SEL lit while a hard strike is on (dynamics and hardness both above 0); ENV lit while the bloom is above 0.

#### SCULPT

![SCULPT: the screen, and what each control does](fm1-buttons/sculpt.png)

| Control | What it does |
| --- | --- |
| SELECT | The drawbar (eight): one for each of a ring's eight partials, the first being the ring's own pitch, the rest in the order the ring's data lists them, roughly the strongest first. |
| ALGORITHM | That drawbar's level, 0 to 10: 0 mutes it, 8 is the ring as measured, 10 is 6 dB up. It acts at once, on a ring that is ringing, and glides. Only loudness moves: the pitch is the ring's. |
| K1 | Slope (minus 8 to 8): tilts the whole ring. The higher a partial, the more it is lowered or lifted, up to 14 dB at the eighth. |
| K2 | The light: a spotlight that stands on one place along the partials, in quarter steps. The LFO's sweep destination moves it for you. |
| K3 | The light's depth (0 to 7): the partials inside it stand up and the others sit down, by up to 10 dB. |
| K4 | The light's width, in four steps, from one partial either side to four. |
| SEL | Mute the drawbar under the cursor, or bring it back. |
| ENV | That drawbar alone, every other muted; again: all back. |
| PLAY | Play the set, to hear it. |
| FX | Held: the drawbars, the slope and the light back to where they started (TOUCH's four stay). |

Lights: SEL lit while the drawbar under the cursor is muted; ENV lit while it sounds alone.

#### HANDS

![HANDS: the screen, and what each control does](fm1-buttons/hands.png)

| Control | What it does |
| --- | --- |
| SELECT | The row (four): hold, chord, glide, keys. |
| ALGORITHM | The value of the row under the cursor. |
| K1 | Hold: off, or latch. With latch on, a key let go keeps ringing, and the next press of the same key lets it go. With VOICE's sustain at its top a kept ring never dies: a drone. Turning hold off lets everything go. |
| K2 | Chord (0 to 7): one key sounds more rings. In the set mode they are the rings next to it in the set's own list (the key's own, then one, two or three further up), each exactly as measured, so a chord never moves a ring's pitch; the picture shows where they sit. In the free mode, where pitch moves, they are semitones above the key: off, a fifth, an octave, major, minor, suspended, major seventh, minor seventh. |
| K3 | Glide (0 to 7): in the free mode only, a key slides to its pitch from the note before it, if that was struck in the last two and a half seconds; the higher, the slower, from about a thirtieth of a second to about two seconds. The set mode never glides: a ring's pitch is given. |
| K4 | Keys: SET, the keys play the set under its own first keys and the rest stay silent; WHOLE (the default), every key past the set's end plays the set again from its start, each ring exactly as measured, so the whole piano is playable. |
| SEL | Hold on, or off. |
| ENV | LET GO: every kept note. |
| PLAY | Play the set, to hear it. |
| FX | Held: hold, chord and glide back to off, and keys back to WHOLE. |

Lights: SEL lit while HOLD is on; ENV lit while a note is kept.

#### ARPEGGIO

![ARPEGGIO: the screen, and what each control does](fm1-buttons/arp.png)

| Control | What it does |
| --- | --- |
| SELECT | The row (six): mode (off, arpeggio, steps), pattern, rate, range, gate, swing. |
| ALGORITHM | The value of the row under the cursor. |
| K1 | Pattern: up, down, up and down, as played, random. The keys you hold are the notes it walks; let go of them and it stops, unless hold is on. |
| K2 | Rate, from the clock: a quarter, an eighth, an eighth triplet, a sixteenth, a sixteenth triplet, a thirty-second. The first key held starts the clock if it is stopped, and it stops again when the arpeggio does. |
| K3 | Range (1 to 4). In the set mode each step up the range is two rings further up the set's own list, each exactly as measured, so no ring's pitch moves. In the free mode it is an octave each. |
| K4 | Gate: how long a note rings, from open (it rings out) to 8/8 of its step. |
| SEL | Swing: straight, then four steps of late off-beats. |
| ENV | Hold on or off. On: the arpeggio keeps playing after you let go of the keys; the next keys replace it. |
| PLAY | Play the set, to hear it. |
| ARP | Tap: arpeggio on or off. Held 0.7 s: the STEPS page. |
| FX | Held: pattern, rate, range, gate and swing back to where they started. |

Lights: SEL lit while swing is on; ENV lit while hold is on; ARP lit while the arpeggio runs.

#### STEPS

![STEPS: the screen, and what each control does](fm1-buttons/steps.png)

| Control | What it does |
| --- | --- |
| SELECT | The step under the cursor (16). |
| ALGORITHM | The place the step plays: up the set's own list (in the free mode, in semitones). The key you hold, or the first key if none, is where the pattern starts. |
| K1 | Length of the pattern, 1 to 16 steps. |
| K2 | Rate, from the clock, as on the arpeggio page. |
| K3 | Gate, as on the arpeggio page. |
| K4 | Swing, as on the arpeggio page. |
| SEL | The step under the cursor: accented, or not (louder). |
| ENV | The step under the cursor: a rest, or a note again. |
| REC | Write on or off. On: each key you strike writes the step under the cursor (its place in the bank) and the cursor moves on. |
| PLAY | Run or stop the pattern. Running it starts the clock if it is stopped. |
| ARP | Tap: the dice, a new pattern. Held 0.7 s: the SHAPE page. |
| FX | Held: the pattern back to the default. |

Lights: SEL lit while the step under the cursor is accented; ENV lit while it is a rest; ARP lit while the pattern runs.

#### SHAPE

![SHAPE: the screen, and what each control does](fm1-buttons/shape.png)

| Control | What it does |
| --- | --- |
| SELECT | The step under the cursor (16), as on STEPS. |
| ALGORITHM | The chance of the step under the cursor: always, 3 in 4, half, 1 in 4. Turned up it sounds more often. |
| K1 | Euclid: this many hits spread as evenly as they can go over the pattern's length (0: off, the steps as drawn on STEPS). The places and the rests you drew stay: the hits play, the rest stay silent. |
| K2 | Spin: turns the Euclid ring round, 0 to 15 places. |
| K3 | The roll: how many strikes a rolling step makes (2, 3 or 4). Each one is softer. |
| K4 | An accent every 2 to 9 steps (off). It counts on its own, so it drifts against the notes. |
| SEL | The step under the cursor: rolls, or not (it strikes again inside its own length). |
| PLAY | Run or stop the pattern. Running it starts the clock if it is stopped. |
| ARP | Tap: the dice, a new pattern. Held 0.7 s: the KEEP page. |
| FX | Held: hits, spin, rolls, the accent and every chance back to nothing. |

Lights: SEL lit while the step under the cursor rolls; ENV lit while it does not sound now (a rest on STEPS, or no hit in the Euclid pattern); ARP lit while the pattern runs.

#### KEEP

![KEEP: the screen, and what each control does](fm1-buttons/keep.png)

| Control | What it does |
| --- | --- |
| SELECT | The slot (eight): a filled box holds a take, a framed one is chosen. |
| K1 | How loud the loop plays, from a tenth to the whole of the velocity you played. The take itself does not change. |
| REC | Press: it waits for the first key and takes the keys from there; press again: the take ends, and it plays as a loop at once. Pressed while it loops: more notes go into the loop where you play them; again: back to the loop. What is kept is when, how long and how hard you played; the sound is whatever the FM-1 plays now. |
| PLAY | Stop the loop, or start it again from the top. |
| ARP | Tap: the last pass of notes you added goes (once). Held 0.7 s: back to where you were. |
| FX | Held: the take is forgotten. |
| SEL | Load the chosen slot as the take, stopped. A take not kept yet asks you to press again. |
| ENV | Keep the take in the chosen slot. It waits until nothing sounds, because the flash erases; a slot that holds a take asks you to press again. |

Lights: REC lit while a take or an overdub is recorded (blinking while it waits for the first key); PLAY lit while the loop plays; SEL lit while the chosen slot holds a take; ENV lit while the take has not been kept in a slot yet; ARP lit.

### Effects and settings

FX has four effects. GLOBAL has three cards: the first is the FM-1's settings (MIDI, sync, tempo, exhibition mode, the screen's sleep), the second is yours (how long rings stay, how lively the water is, the look, how long messages stay), the third is NATURAL (how alive each strike sounds: off, light or full). Hold FX on the first card and everything goes back to basic, to begin a new selection; hold FX on the third card and the bells go back to their original sound. HELP is the panel's own help, on the device: it opens on what each knob and button does on the page you came from.

#### EFFECTS

![EFFECTS: the screen, and what each control does](fm1-buttons/fx.png)

| Control | What it does |
| --- | --- |
| SELECT | The row (eight): the boundary (off, leaves out above, leaves out below), its pitch, drive, echo mix, echo time, repeats, room mix, size. |
| ALGORITHM | The value of the row under the cursor. |
| K1 | The boundary's pitch, from 100 Hz to 16 kHz. |
| K2 | Drive (0 to 7). |
| K3 | Echo mix (0 to 8). |
| K4 | Room mix (0 to 8). |
| SEL | Bypass all four effects, or bring them back. |
| PLAY | Play the set, to hear them. |
| FX | Tap: back to the page you came from. Held: every effect off. |

Lights: SEL lit while the effects are bypassed.

#### GLOBAL

![GLOBAL: the screen, and what each control does](fm1-buttons/global.png)

| Control | What it does |
| --- | --- |
| ALGORITHM | The software level, 0 to 11 (8 is the sound as it is, 11 is 1.9 times); the bar beside the click. It is the only place the level is. The panel's MASTER knob is the volume. |
| SELECT | START: the page the FM-1 opens on at power-on (any of the twenty of the page picker; MAKE as it comes). It is on the last row, beside SLEEP. |
| OCT- OCT+ | SLEEP: how long it is left alone before the screen goes to the standby by itself (off, 1, 2, 5, 10 or 30 minutes). Any touch wakes it, and only wakes it. It does not begin while anything plays, sounds or the exhibition runs. They are the keys' banks on every other page. |
| K1 | The MIDI channel: Omni (all sixteen), then 1 to 16. |
| K2 | Tempo from here (INT), or from the clock that comes in (AUTO). |
| K3 | The tempo, 40 to 240 BPM. |
| K4 | The click, on or off. |
| ARP | Tap: the next card: the second is the personal settings, the third is NATURAL (the next pages of this guide); again: back to the first. Held on the second or the third card: all five settings back as they came. |
| SEL | The VIBE FM link: off; on (the FM-1 sounds and its panel also goes out as controls); control (only a controller for the VIBE FM, no sound of its own; OCT- and OCT+ held for a second come back). |
| ENV | Exhibition mode, on or off. On: left alone for a minute (no key, button, knob or MIDI), the FM-1 plays the collected sets, piece after piece, each in the next way of listening. The first piece (and every odd one) is on the bowl picture of TONE: the pool, with the bowl of each ring the piece strikes in it while it sounds, and the title on the ring struck last; the others are on the sand. Any touch stops it, and that touch only wakes it; the page you were on comes back. |
| REC | Tap the tempo. |
| PLAY | Start or stop the clock. |
| PRESETS | The way, and back to MAKE. |
| FX | Held 0.7 s: everything back to basic, at once, to begin a new selection: the four ways' own settings (and the way: Control), what is heard, the voice, TOUCH and SCULPT, HANDS, the arpeggio, the steps and the shape, the effects and the tracks. It keeps what you made and the instrument's own: the sets collected in the exhibition, the keep slots, and the MIDI channel, tempo, sync, click, link, level, exhibition mode, start page, sleep, the personal settings and NATURAL. The title says FX HELD: BASIC; a notice says BACK TO BASIC. Nothing is asked and there is no undo, but nothing collected is touched. Tap: the FX page, as everywhere. |

Lights: OCT- and OCT+ lit while the sleep can go shorter or longer; ARP lit on the second and third cards.

#### GLOBAL: personal settings

![GLOBAL: personal settings: the screen, and what each control does](fm1-buttons/global-settings.png)

| Control | What it does |
| --- | --- |
| ARP | Tap on GLOBAL: the next card (three in all: the first, this one, NATURAL), and after the last back to the first. Held for 0.7 s on this card or the next: STAY, WAVES, LOOK, NOTICE and NATURAL all back as they came (the reset). On the first card a held ARP still opens the ARP page. |
| K1 | STAY: how long a struck ring stays shown, on the bowl pool and on the bars: short (the ring 30 dB down), auto (40 dB), long (60 dB) or hold (until it is cleared with ENV on the bowl picture). The decay picture keeps the ring's real time. |
| K2 | WAVES: how lively the water and the sand are: calm, normal, strong or wild. |
| K3 | LOOK: the colours of every screen of every page: teal, ink or sand (the pictures of the next page). |
| K4 | NOTICE: how long a note stays on the hint line, on every page: normal (1.8 s) or long (3.6 s). |

Lights: ARP lit while this card shows.

#### GLOBAL: natural strike

![GLOBAL: natural strike: the screen, and what each control does](fm1-buttons/global-natural.png)

| Control | What it does |
| --- | --- |
| ARP | Tap: back to the first card. Held for 0.7 s on this card: the reset of all five personal settings, NATURAL back to full. |
| FX | Held 0.7 s on this card (the card's title says FX HELD: ORIGINAL BELLS): the bells back to their original sound, at once: NATURAL goes off (the ring exactly as measured) and everything that shapes a ring after it is struck goes back to nothing: what is heard, the decay and the damping, the envelope, the filter and the LFOs, TOUCH and SCULPT, and the effects. It keeps how you play and what you made: the free mode's ring and octave, the sets and the way, HANDS, the arpeggio, the steps and the shape, the tracks and the instrument's own settings. A notice says ORIGINAL BELLS. Nothing asks and nothing undoes it. |
| K1 | NATURAL: how alive each strike sounds, for the whole instrument: off, light or full (the default). Off is the ring exactly as measured, sample for sample: the same every time, nothing added, a key's hardness, life and dynamics at 0 mean none. Light is about half of full: less chance in loudness, decay and tuning, a shimmer and a tick half as strong, a soft strike a little darker (hardness 2, against 4), the speed of your hand worth dynamics 2 (against 3). Full adds chance, a slow shimmer of every partial, a soft tick as the strike lands, a soft strike darker and, by the speed of your hand, a key softer or harder. At no step is a ring's pitch moved. It is saved with the other settings; a set saved before 4.0 is full, as it was. |

Lights: ARP lit while this card shows.

#### GLOBAL: the three looks

![GLOBAL: the three looks: the screen, and what each control does](fm1-buttons/looks.png)

| Control | What it does |
| --- | --- |
| K3 | On the personal settings card, K3 turns LOOK. Teal is the website's own: white paper, ink, one teal. Ink is white paper and greys, with nothing coloured. Sand is a warm paper with a brown. The whole screen changes at once (the tabs, the page, the status line), the contrast of every look is tested, and the choice is saved. |
| ARP | Held on the personal settings card: LOOK goes back to teal, with the other four settings back as they came. |

#### HELP

![HELP: the screen, and what each control does](fm1-buttons/help.png)

| Control | What it does |
| --- | --- |
| SELECT | The next card, or the one before: first this page's controls (what each knob and button does here, in a line or two: one card, or two or three on a page with many), then the panel, what is hidden, the symbols, about. |
| ALGORITHM | The same. |
| LFO | Held 0.7 s on any page: HELP, opening on the controls of the page you came from. Held again on HELP: back to MAKE. |

## What people do most

### Make a set and hear what it left out

1. Press **PRESETS** to choose the way.
2. On MAKE, press **SELECT** to move between rows and **ALGORITHM** (or a knob) to change them. Control and Correction need a target and a tolerance; Gathering needs chips switched on or off with **SEL**; Ordering is a ladder of rows.
3. Play the keys. Press **ARP** to hear the rings the set left out, and **ARP** again to come back.
4. Press **SAVE** to read the label of the set, and **HOME** for the pitch map and the keyboard.
5. Hold **FX** for 0.7 s to put the way back to its start.

### Collect four sets and play them together

1. Make a set in a way and press **REC**. It goes into the exhibition's slot for that way.
2. Do the same in the other ways you want. The exhibition counts the sets made ("n of 4").
3. Press **SEQ** for EXHIBITION. **ALGORITHM** or **K1** chooses how they are played: play concert, all as one, layered, in sequence, in dialogue. **PLAY** plays all of them.
4. Press **SEQ** again for TRACKS: each collected set is a track with a level, a mute and a solo, and a fifth track plays the rings none of them kept. **PLAY** starts the loops. **SEQ** again shows them as LANES.

### Send a set to the site, or get one from it

A set code is one way's settings as a few bytes, written as text that starts with SM1- (for example `SM1-AEAAA-HD2UA-ABT3O-G`). It is the same on the FM-1 and on the site, so a set made on one can be made on the other. It carries no pitch and never moves a ring. On a Make page of the site, the Set code section has Copy, Paste a code, and, in Chrome or Edge with the FM-1 connected by USB, Send to the FM-1 and Get from the FM-1. The FM-1 says "Code in" or "Code out" for two seconds.

### Leave it playing in a room

1. Collect at least one set.
2. On GLOBAL, press **ENV** to switch exhibition mode on. It is saved.
3. Leave the FM-1 alone. After a minute with no key, button, knob or MIDI message, it plays the collected sets in the exhibition's listening modes, one piece after another, on the bowl picture and on the sand.
4. The first touch of any kind stops it and gives the page back that you were on. A key still sounds. It never begins over something you started.

### Play with the hands

- **Keep a note ringing:** LFO until HANDS, then K1 or SEL for hold. A key let go keeps ringing; the next press of the same key lets it go. ENV lets every kept note go.
- **More than one ring a key:** HANDS, K2 for chord. In a set the extra rings are the ones next to the key's own ring in the list, each exactly as measured.
- **Arpeggio:** hold ARP for 0.7 s for the ARP page, press ARP again to switch it on, and hold keys. The first key held starts the clock if it is stopped. It is always off when the FM-1 starts.
- **Sixteen steps:** hold ARP again for STEPS. SEL accents the step under the cursor, ENV makes it a rest, REC writes the keys you strike into it, and a tap of ARP throws the dice.
- **Chance, Euclid spacing and rolls:** hold ARP again for SHAPE.
- **Record a take and loop it:** hold ARP again for KEEP. REC waits for your first key, takes what you play, and loops it when you press REC again. There are eight slots (ENV keeps the take in the chosen slot).

### Clear every bell

On the bowl picture (EDIT until you see the pool), press **ENV** (its chip says STOP). Every ring stops, the pool empties, and the water stills.

### Put a page back as it came

Hold **FX** for 0.7 s on any page. Each page's card above says what that resets. On GLOBAL's second and third cards, hold **ARP** instead (see Your settings).

### Start a new selection from scratch

On GLOBAL's first card, hold **FX** for 0.7 s (the card's title says FX HELD: BASIC). Everything goes back to basic at once, instantly: the four ways' own settings and the way (Control), what is heard, the voice, TOUCH and SCULPT, HANDS, the arpeggio, the steps and the shape, the effects and the tracks. A notice says BACK TO BASIC. It keeps what you made and the instrument's own: the sets you collected in the exhibition and the keep slots, and the MIDI channel, tempo, sync, click, link, level, exhibition mode, start page, sleep, your personal settings and NATURAL. There is no question and no undo, but nothing collected is touched. A tap of FX still opens the FX page.

### Get the original bell sound back

On GLOBAL's third card, hold **FX** for 0.7 s (the card's title says FX HELD: ORIGINAL BELLS). The bells go back to the sound they were measured at, at once: NATURAL goes off, and everything that shapes a ring after it is struck goes back to nothing: what is heard, the decay and the damping, the envelope, the filter and the LFOs (VOICE and LFO), TOUCH and SCULPT, and the effects. A notice says ORIGINAL BELLS. It keeps how you play and what you made: the free mode's ring and octave, the sets and the way, HANDS, the arpeggio, the steps and the shape, the tracks, and the instrument's own settings. There is no question and no undo. The other hold, FX on the first card, is bigger: it starts a whole new selection.

### Ask the device what a knob does

Hold **LFO** for 0.7 s. HELP opens on the controls of the page you came from: each knob and button on a plate, and in a line or two what it does there (one screen, or two or three on a page with many). SELECT or ALGORITHM turn to the next screen, then the four picture cards: the panel, what is hidden, the symbols, about. Hold LFO again to go back to MAKE.

## Your settings

GLOBAL has three cards. **ARP** turns to the next (a tap on GLOBAL), and after the last back to the first. The first holds the FM-1's settings: MIDI channel, sync, tempo, click, VIBE LINK, exhibition mode (ENV), the page it opens on (START, SELECT) and when the screen sleeps (SLEEP, OCT- and OCT+). The second and the third are yours, and they work on the whole instrument:

| Setting | Choices | What it does |
| --- | --- | --- |
| STAY (K1) | short, auto, long, hold | How long a struck ring stays shown, on the bowl pool and on the bars. Short is 30 dB down, auto 40 dB, long 60 dB; hold keeps it until you clear it with ENV on the bowl picture. The decay picture always shows the ring's real time. |
| WAVES (K2) | calm, normal, strong, wild | How lively the water and the sand are. |
| LOOK (K3) | teal, ink, sand | The colours of every screen of every page. |
| NOTICE (K4) | normal, long | How long a note stays on the hint line, on every page: 1.8 seconds, or twice as long. |
| NATURAL (K1, third card) | off, light, full | How alive each strike sounds. Off is the ring exactly as measured, the same every time. Light is about half of full. Full (the default) adds chance, a slow shimmer, a soft tick and a darker soft strike, and a key struck faster is harder. A ring's pitch is never moved. |

All five are saved. **Hold ARP for 0.7 s on the second or the third card** and all five go back as they came (SETTINGS RESET; NATURAL back to full). On the first card, a held ARP still opens the ARP page.

The page GLOBAL: the three looks, above, shows them side by side. Teal is the site's own: white paper, ink and one teal. Ink is white paper and greys, with nothing coloured. Sand is a warm paper with a brown. The whole screen changes at once, the tabs, the page and the status line, and the contrast of every look was measured on every screen, so text stays readable in all three.

## Start-up, standby and saving

**Start-up.** The start-up page shows for 1.8 seconds, or until any touch. Then the page you left is drawn.

**Standby.** The FM-1 cannot tell when it is switched off, so the off screen is one you call: hold **GLO** for 0.7 s. Every sound, loop, rhythm and the clock stop, the lights go out and the screen goes dark (on the FM-1 the backlight is switched off too). A change you made is saved first, once the sound has faded. Any new touch wakes it, and only wakes it: a key, a button, a knob turned, or a MIDI note or controller (the clock does not). Standby is not saved: a new power-on always starts as usual.

**Sleep.** The screen can also sleep by itself. On GLOBAL, OCT- and OCT+ make the time shorter or longer.

**Saving.** The four ways' state, the collected sets, the tone, the tracks, the effects and the MIDI settings are written to the FM-1's memory two seconds after a change, when nothing is sounding and the loops and the clock are stopped. Rhythm modes are always off at power-on, so a saved set never wakes up playing, and the TRACKS switch "keys on all tracks" is not saved, so every start is one bell to a key.

## When something does not work

| What you see | What to try |
| --- | --- |
| The page says it cannot install | Open the installer in Chrome or Edge on a computer. Safari and phones cannot. |
| Find my FM-1 finds nothing | Check that the cable carries data (some only charge), switch the FM-1 on, close other tabs or apps that use it, and try again. If the FM-1 will not start at all, hold OCT- while you switch it on and try again. |
| The page asks for MIDI and I said no | Allow MIDI for the page (the lock icon in the address bar) and try again. |
| The install stopped half way | Unplug the USB cable, plug it in again and install again. If the FM-1 is in update mode, installing again finishes the write. |
| After installing, the FM-1 does not come back | Switch it off and on again, and check which firmware it shows. |
| Only the first keys play | A set keeps some rings, and the keys play the members of the current list from the first key. Control starts with 12 rings, so 12 keys carry one (a dim key has a ring, a key with its light out has none). OCT- and OCT+ together go back to the first bank. |
| Nothing plays any more | The lowest and the highest key pressed together stop everything: every ring, loop and the clock. Press a key again. If the screen is dark, it is asleep or in standby: any touch wakes it. |
| It plays by itself | Exhibition mode is on (GLOBAL, ENV). After a minute of no touch it plays the collected sets. Any touch stops it. ENV on GLOBAL switches it off. |
| One key sounds like several bells | First the status bar: x2 to x9 means HANDS (chord) or TRACKS (keys on all tracks) is striking more than one ring; set the chord to none, or switch "keys on all tracks" off. A key struck on the edge of its neighbour on a screen can sound both: strike it nearer the middle. |
| The colours changed | That is LOOK on GLOBAL's second card. Hold ARP there and everything on the personal cards goes back as it came. |
| Messages go too quickly, or stay too long | NOTICE on GLOBAL's second card: normal, or twice as long. |
| A change was not kept | Settings are written to the FM-1's memory two seconds after a change, and only when nothing is sounding and the loops and the clock are stopped. Holding GLO for standby saves first, once the sound has faded. |
| Crackling | The bar at the right of the bottom row is how much of the sound engine's time is used, about 12% a segment (it turns dark at seven). Four segments or fewer is comfortable. If it stays high when you hear crackles, stop the loops or the tracks and tell the project which page and settings you had. |
| I want the official firmware back | Use Back to official V15 on the FM-1 Firmware Hub, or hold OCT- while you switch the FM-1 on for the USB rescue (no sound, only the updater). |

When the installer program (not the page) stops, it says why and exits with a number: 3 the FM-1 was not found, 4 the connection was lost, 5 it timed out, 6 it is not the model this package is for. Nothing is written to the FM-1 for 3 or 6.

To report something, open an issue on the project's page on GitHub, and say the firmware version, the page you were on and what you did.

## Words used here

| Word | Meaning |
| --- | --- |
| Ring | One bell's sound. The pool holds 200: 60 measured on the Lurie Carillon and 140 synthetic. |
| Set | The rings a way keeps. What it left out is part of what it says. |
| Way | One of the four ways to make a set: Control, Correction, Gathering, Ordering. |
| Bank | 27 members of the current list, one for each key. A set of 200 rings is 8 banks. OCT- and OCT+ change the bank. |
| Pool | All 200 rings. On the bowl picture it is also the still water the rings are struck into. |
| Partial | One of the separate tones a ring is made of. A ring's own pitch partial is never retuned. |
| Shimmer | A partial slowly swelling and fading, as the two close tones of a real bell's partial beat. Every partial has its own rate. |
| Tick | The short, dull noise as a strike lands, the clapper meeting the bell. |
| Hardness | How much a soft strike darkens a ring: its partials above the ring's pitch are held back, the more the higher they sit. While NATURAL is on, 0 is not none: every strike gets the natural amount (4 at full, 2 at light). With NATURAL off, 0 is none. |
| Natural | How alive each strike sounds, for the whole instrument: off, light or full (GLOBAL's third card, K1). Off is the ring exactly as measured, the same every time. Light is about half of full. Full adds chance in loudness, decay and tuning, a slow shimmer, a soft tick as the strike lands, a darker soft strike and, by the speed of your hand, a key softer or harder. No step ever moves a ring's pitch. |
| Cent | A hundredth of a semitone. Tolerances, ranges and cuts are in cents. |
| Cut | In Correction, a ring outside the target's tolerance is retuned toward the target instead of being dropped. The page shows the cut in cents. |
| Label | The seven lines the LABEL page writes about the set: Quotes, Fixed, Risked, Given, Chosen, Pays, Remainder. |
| Exhibition | The four collected sets, one for each way. |
| Track | One of the five lines of the multitrack: the four collected sets, and the rings none of them kept. |
| Tap and held | A tap is a quick press. Held means 0.7 seconds. |
| Free mode | On VOICE, the 27 keys become the semitones of one ring. It is the one place a key bends a pitch. |

## Licence and credits

The firmware is a fork of [Dinghy](https://github.com/zvenson/dinghy) (GPL-3.0). The update path, the USB rescue, MIDI, USB audio, the panel and the screen driver are Dinghy's; the app on top is new. The whole is GPL-3.0-only: whoever gets this firmware gets its source, in the project's repository. The ring measurements are from the Lurie Carillon (CC BY 4.0); the credit is in `LICENSING.md`.

