#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The user guide of the SET-MAKER firmware, as one document: docs/USER-GUIDE.md.

It is written for a person who has an FM-1 and has never opened the source. The narrative parts (what it is, install, the first
minute, everyday tasks, settings, trouble, licence) are in this file; every page of the panel is built from the same tables
tools/gen_buttons.py draws its pictures and its checks from, so the guide says what the page says and cannot drift from it.

    python3 tools/gen_userguide.py            write docs/USER-GUIDE.md
    python3 tools/gen_userguide.py --check    fail when the file is not what this makes
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_buttons as B  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "USER-GUIDE.md"


def version():
    m = re.search(r'#define SM_VERSION "([^"]+)"', (ROOT / "firmware" / "src" / "setui.h").read_text())
    if not m:
        sys.exit("gen_userguide: SM_VERSION not found in firmware/src/setui.h")
    return m.group(1)


# what each group of pages is, in a few words, before its pages
INTRO = {
    "Everywhere": "These two cards are not screens of their own. They say what holds on every page: how to move about, and what the keys, "
                  "the octave buttons and the transport do wherever you are.",
    "Make a set": "MAKE is where a set is made. PRESETS chooses the way (Control, Correction, Gathering or Ordering) and HOME shows that way's page. "
                  "Each way draws the boundary of the set differently, and each page has its own rows. SELECT moves between rows, ALGORITHM "
                  "changes the row under the cursor, and the four knobs are the first four rows. LABEL is what the set says about itself.",
    "Look at the rings": "Three ways to see the rings: the pitch map and the keyboard (HOME again, and again), and TONE with the pictures of one ring "
                         "(EDIT, and EDIT again to turn through them). Everything on them is worked out from the set and the sound, never typed in.",
    "Collect and play": "REC collects the set you are making into the exhibition. Four sets can be collected, one for each way. The exhibition "
                        "plays them together, TRACKS mixes them as a multitrack with a fifth track for the rings none of them kept, and LANES shows the loops side by side.",
    "Shape the sound": "The LFO button steps through six pages (VOICE, LFO, TOUCH, SCULPT, HANDS, then back to where you were). Hold the ARP button "
                       "for 0.7 seconds and it steps through ARP, STEPS, SHAPE and KEEP. None of them moves a ring's pitch in a set.",
    "Effects and settings": "FX has four effects. GLOBAL has three cards: the first is the FM-1's settings (MIDI, sync, tempo, exhibition mode, "
                            "the screen's sleep), the second is yours (how long rings stay, how lively the water is, the look, how long messages stay), "
                            "the third is NATURAL (how alive each strike sounds: off, light or full). Hold FX on the first card and everything goes back to basic, "
                            "to begin a new selection; hold FX on the third card and the bells go back to their original sound. HELP is the panel's own help, on the device: it opens on what each knob and button does on the page you came from.",
}

# a few lines for the glossary, in the words the pages use
GLOSSARY = [
    ("Ring", "One bell's sound. The pool holds 200: 60 measured on the Lurie Carillon and 140 synthetic."),
    ("Set", "The rings a way keeps. What it left out is part of what it says."),
    ("Way", "One of the four ways to make a set: Control, Correction, Gathering, Ordering."),
    ("Bank", "27 members of the current list, one for each key. A set of 200 rings is 8 banks. OCT- and OCT+ change the bank."),
    ("Pool", "All 200 rings. On the bowl picture it is also the still water the rings are struck into."),
    ("Partial", "One of the separate tones a ring is made of. A ring's own pitch partial is never retuned."),
    ("Shimmer", "A partial slowly swelling and fading, as the two close tones of a real bell's partial beat. Every partial has its own rate."),
    ("Tick", "The short, dull noise as a strike lands, the clapper meeting the bell."),
    ("Hardness", "How much a soft strike darkens a ring: its partials above the ring's pitch are held back, the more the higher they sit. While NATURAL is on, 0 is not none: every strike gets the natural amount (4 at full, 2 at light). With NATURAL off, 0 is none."),
    ("Natural", "How alive each strike sounds, for the whole instrument: off, light or full (GLOBAL's third card, K1). Off is the ring exactly as measured, the same every time. Light is about half of full. Full adds chance in loudness, decay and tuning, a slow shimmer, a soft tick as the strike lands, a darker soft strike and, by the speed of your hand, a key softer or harder. No step ever moves a ring's pitch."),
    ("Cent", "A hundredth of a semitone. Tolerances, ranges and cuts are in cents."),
    ("Cut", "In Correction, a ring outside the target's tolerance is retuned toward the target instead of being dropped. The page shows the cut in cents."),
    ("Label", "The seven lines the LABEL page writes about the set: Quotes, Fixed, Risked, Given, Chosen, Pays, Remainder."),
    ("Exhibition", "The four collected sets, one for each way."),
    ("Track", "One of the five lines of the multitrack: the four collected sets, and the rings none of them kept."),
    ("Tap and held", "A tap is a quick press. Held means 0.7 seconds."),
    ("Free mode", "On VOICE, the 27 keys become the semitones of one ring. It is the one place a key bends a pitch."),
]

TROUBLE = [
    ("The page says it cannot install", "Open the installer in Chrome or Edge on a computer. Safari and phones cannot."),
    ("Find my FM-1 finds nothing", "Check that the cable carries data (some only charge), switch the FM-1 on, close other tabs or apps that use it, and try again. "
                                  "If the FM-1 will not start at all, hold OCT- while you switch it on and try again."),
    ("The page asks for MIDI and I said no", "Allow MIDI for the page (the lock icon in the address bar) and try again."),
    ("The install stopped half way", "Unplug the USB cable, plug it in again and install again. If the FM-1 is in update mode, installing again finishes the write."),
    ("After installing, the FM-1 does not come back", "Switch it off and on again, and check which firmware it shows."),
    ("Only the first keys play", "A set keeps some rings, and the keys play the members of the current list from the first key. Control starts with 12 rings, so 12 keys "
                                 "carry one (a dim key has a ring, a key with its light out has none). OCT- and OCT+ together go back to the first bank."),
    ("Nothing plays any more", "The lowest and the highest key pressed together stop everything: every ring, loop and the clock. Press a key again. "
                               "If the screen is dark, it is asleep or in standby: any touch wakes it."),
    ("It plays by itself", "Exhibition mode is on (GLOBAL, ENV). After a minute of no touch it plays the collected sets. Any touch stops it. ENV on GLOBAL switches it off."),
    ("One key sounds like several bells", "First the status bar: x2 to x9 means HANDS (chord) or TRACKS (keys on all tracks) is striking more than one ring; "
                                          "set the chord to none, or switch \"keys on all tracks\" off. A key struck on the edge of its neighbour on a screen can sound both: strike it nearer the middle."),
    ("The colours changed", "That is LOOK on GLOBAL's second card. Hold ARP there and everything on the personal cards goes back as it came."),
    ("Messages go too quickly, or stay too long", "NOTICE on GLOBAL's second card: normal, or twice as long."),
    ("A change was not kept", "Settings are written to the FM-1's memory two seconds after a change, and only when nothing is sounding and the loops and the clock are stopped. "
                              "Holding GLO for standby saves first, once the sound has faded."),
    ("Crackling", "The bar at the right of the bottom row is how much of the sound engine's time is used, about 12% a segment (it turns dark at seven). "
                  "Four segments or fewer is comfortable. If it stays high when you hear crackles, stop the loops or the tracks and tell the project which page and settings you had."),
    ("I want the official firmware back", "Use Back to official V15 on the FM-1 Firmware Hub, or hold OCT- while you switch the FM-1 on for the USB rescue (no sound, only the updater)."),
]


def body():
    v = version()
    L = []
    w = L.append

    w("# SET-MAKER for the FM-1: the user guide\n")
    w("Firmware version %s. Made by `tools/gen_userguide.py`; the page sections are built from the same tables as `docs/FM1-BUTTONS.md`.\n" % v)
    w("Set-maker is firmware for the M-VAVE FM-1 synthesizer. Its keys play bell rings: 200 of them, 60 measured on the Lurie Carillon and 140 synthetic. "
      "You make a set by keeping some of those rings and leaving the rest out, one of four ways. The FM-1 plays what you kept, shows what you left out, "
      "and lets you hear both. The site, [set-maker.eu](https://www.set-maker.eu/), is the demo. This firmware is the instrument.\n")
    w("This guide needs no knowledge of code. It starts with putting the firmware on the FM-1, then the idea, the panel, every page, the tasks people do most, "
      "the settings that are yours, and what to do when something does not work. Every picture is a screen as the firmware draws it.\n")
    w("How far to trust it: the sentences were written from the firmware's own source and checked against its screens by tests on a computer. "
      "If a button on your FM-1 does something else than this guide says, that is a bug, and worth reporting.\n")

    w("## Contents\n")
    for t, a in (("Getting started", "getting-started"), ("The idea", "the-idea"), ("The panel at a glance", "the-panel-at-a-glance"),
                 ("Every page", "every-page"), ("What people do most", "what-people-do-most"), ("Your settings", "your-settings"),
                 ("Start-up, standby and saving", "start-up-standby-and-saving"), ("When something does not work", "when-something-does-not-work"),
                 ("Words used here", "words-used-here"), ("Licence and credits", "licence-and-credits")):
        w("- [%s](#%s)" % (t, a))
    w("")

    # ---------------------------------------------------------------- getting started
    w("## Getting started\n")
    w("### What you need\n")
    w("- An M-VAVE FM-1 and a USB cable that carries data (some cables only charge).")
    w("- A computer. To install in a browser, Chrome or Edge on that computer (Safari and phones cannot). To install from a terminal, a Mac or Linux computer.")
    w("- The latest release of the firmware, from the project's [releases page](https://github.com/nattanpp/set-maker-firmware/releases/latest).\n")
    w("### Try it in a browser first\n")
    w("The [site](https://www.set-maker.eu/) has the firmware itself, running in the page on a drawing of the FM-1, so you can hear it and press its buttons before you install anything. "
      "Open the page **Try the FM-1**. Sound starts when you first touch the panel.\n")
    w("- **Keys.** Click them, or play them with two rows of your computer's keyboard. The rows go by their place on the keyboard, whatever its layout: the home row plays the white keys "
      "from F3, and the row above it plays the black keys between them. On a French keyboard that is **Q S D F G H J K L M** for the white keys and **A Z E R T Y U I O P** above them "
      "(as on a piano, there is no black key between two of them, so T and I are left out, and so is the first A). On an English keyboard it is **A S D F G H J K L ;** and **Q W E R T Y U I O P**. "
      "Hold **Shift** for the octave above. The button under the panel, **Key letters**, shows the letters on the keys.")
    w("- **Click the screen.** On the pages that are lists (EXHIBITION, TRACKS, LANES, VOICE, LFO, TOUCH, HANDS, ARPEGGIO, EFFECTS, and MAKE on Ordering), click a row to put the cursor on it, "
      "click it again to step its value, and **Shift** and click, or a right click, to step it back. On GLOBAL, click an option to choose it. On HELP, click the right of the screen for the next card "
      "and the left for the one before. Nothing is drawn for this: it is the same as turning SELECT and ALGORITHM. The FM-1 itself has no touch screen, so this is for the page only.")
    w("- **French.** The page can show its own words in French. The FM-1's screens are the firmware's and stay in English.\n")
    w("### Before you install\n")
    w("Installing replaces the firmware that is on the FM-1, so save what you want to keep first. The way back is always there: the "
      "[FM-1 Firmware Hub](https://thefirmwarehub.com) offers **Back to official V15**, and holding **OCT-** while you switch the FM-1 on starts the USB rescue "
      "(no sound, only the updater). Installing is at your own risk.\n")
    w("### Install in a browser (nothing to set up)\n")
    w("1. Download `fm1-install-%s.html` from the release and open it in Chrome or Edge on your computer." % v)
    w("2. Switch the FM-1 on and connect it with the USB data cable.")
    w("3. Press **Find my FM-1**. The browser asks once for permission to use MIDI. Allow it.")
    w("4. Press **Install**. Keep the tab open and in front until the page says it is done. The page holds the package, and checks it before it sends anything.\n")
    w("If the page says the FM-1 did not come back, switch it off and on again.\n")
    w("### Install from a terminal (Mac or Linux)\n")
    w("Download `dinghy-%s.fwsc` from the same release, get the project's source (clone the repository or take the release's source archive), and run:\n" % v)
    w("```sh")
    w("sh tools/fm1_install.sh dinghy-%s.fwsc" % v)
    w("```\n")
    w("The first time, it makes its own small Python environment and asks before it writes anything. `sh tools/fm1_install.sh --info` tells you what runs on the connected FM-1. "
      "On Windows, or to do it by hand: `pip3 install mido python-rtmidi`, then `python3 tools/fm1_install.py dinghy-%s.fwsc`.\n" % v)
    w("### The first minute\n")
    w("At power-on the screen shows the start-up page for 1.8 seconds (a bell, SET-MAKER, the version, and a bar of eight segments that fills). Any touch ends it. "
      "Then you see MAKE with the Control way: 12 rings kept, and the spread of the set in cents.\n")
    w("1. Play the first key. It plays the first ring of the set.")
    w("2. Press **ARP** and play it again. The keys now play the rings the set left out. Press ARP again to go back.")
    w("3. Press **PRESETS** to go through the four ways, and **HOME** to see the pitch map and the keyboard.")
    w("4. Press **SAVE** for the label: the set, in words.")
    w("5. Press **PLAY** to play the set, and again to stop.\n")
    w("### Updating\n")
    w("Install the new version the same way, over the old one. Settings are kept in the FM-1's memory. A version that changes what is saved starts from the defaults once, "
      "and says so in its changelog; version %s keeps the saved format of 3.6.\n" % v)

    # ---------------------------------------------------------------- the idea
    w("## The idea\n")
    w("**A set is what it leaves out.** Of the 200 rings in the pool, a set keeps some and leaves the rest. Pitch is the given: in a set a ring is never transposed and a key "
      "never bends it. What you work is the tone, and what you choose is where the boundary falls. The four ways draw it differently:\n")
    w("| Way | The boundary is drawn by | Keeps (as it starts) |")
    w("| --- | --- | --- |")
    w("| Control | a target pitch and a tolerance in cents | 12 rings |")
    w("| Correction | the same, and the rings outside it are cut (retuned toward the target) rather than dropped | 40 rings, 34 of them cut |")
    w("| Gathering | sixteen chips: origin, register, length, overtones, section | 60 rings |")
    w("| Ordering | a ladder: order, scale, origin, register, ring length, duplicates, gap | 200 rings, in order |")
    w("")
    w("Everything on the screen is worked out from the set you made: the counts, the spread in cents, the seven lines of the label, and what the set leaves out "
      "(the rings, the sources the pool was drawn from, the bowls a maker made). Nothing is typed in.\n")
    w("**One key, one bell, and no two strikes alike.** A key strikes one ring (more only when you ask: HANDS chord, or the TRACKS switch \"keys on all tracks\"; the status bar then "
      "shows x2 to x9). The rings are played so that a key sounds as the note it is: in a measured bell a partial that is not an octave of the pitch can outweigh the pitch "
      "partial by 25 dB, and then the key rings as another note, as if two bells were struck; here none may outweigh it by more than about 3 dB. "
      "And no strike repeats exactly: each varies a little in loudness, in the level and decay of every partial and in the tuning of every partial but the pitch; "
      "every partial swells and fades slowly, at its own rate, as the two close tones of a real bell's partial beat; and the strike lands with a short, dull tick. "
      "None of it moves a ring's pitch.\n")
    w("**Harder is brighter.** A bell struck softly is darker as well as quieter: the partials above its pitch fall away faster than the low ones. Every strike now does this "
      "(the TOUCH page's hardness does not go under 4: a row at 0 reads AUTO and does the same). The partials above the ring's own pitch are held back, the more the higher they sit and the softer the strike: "
      "against the pitch partial, by about 0.6 dB at a velocity of 100, 1.8 dB at 64 and 3 dB at 30 on average for the partials above the pitch, and never by more than 12 dB (4.1 halved the darkening: it was twice that, and bells lost their ring). "
      "The pitch partial and anything below it are not held back, so the key still sounds as its note. A hard strike (127) is the ring as measured. "
      "A darker strike is not made quieter: what is held back is made up, so a ring is as loud as its velocity says, as before (at a velocity of 100 every ring is within 1.6 dB of what it was), and only its colour moves. "
      "The FM-1's own keys feel no velocity, so the speed of your hand gives it (TOUCH, dynamics: at 0 it still counts a little, "
      "as 3, from about 88 for a key after a pause to 111 in a roll); a keyboard with velocity, MIDI, the loops you keep and the accent of a rhythm bring their own.\n")

    w("The one exception to the pitch rule is the free mode, which you switch on yourself on VOICE: the 27 keys become the semitones of one ring. "
      "The other is the Correction cut, which is that way's whole point.\n")

    # ---------------------------------------------------------------- panel at a glance
    w("## The panel at a glance\n")
    w("| Control | What it does |")
    w("| --- | --- |")
    for row in (
        ("Keys", "Play the members of the current list, lowest to highest, 27 to a bank. In a set a key never transposes."),
        ("OCT- and OCT+", "The previous or next bank. Both together: back to the first bank. In the free mode they are the octave. On GLOBAL they set when the screen sleeps."),
        ("PRESETS", "The way: Control, Correction, Gathering, Ordering. Going back to a way keeps what you made there."),
        ("HOME", "MAKE. Again: the pitch map. Again: the keyboard. Held with SELECT turned: the page picker."),
        ("SAVE", "LABEL, the set in words."),
        ("EDIT", "TONE, one ring's tone. Again: the next picture of the ring. Held: the scope."),
        ("SEQ", "EXHIBITION. Again: TRACKS. Again: LANES. Held: the lanes."),
        ("GLO", "GLOBAL. Again: back to MAKE. Held: standby."),
        ("LFO", "VOICE. Again: LFO, TOUCH, SCULPT, HANDS, then back. Held: HELP, which opens on what each knob and button does on the page you came from, then the panel, what is hidden, the symbols, about."),
        ("ARP", "Tap: the rings the set left out. Held: the ARP page, then STEPS, SHAPE, KEEP, then back."),
        ("REC", "Collect the set into the exhibition. On GLOBAL it is tap tempo."),
        ("PLAY", "Play the set; again to stop. On GLOBAL it starts and stops the clock."),
        ("ENV", "Play the set as one. On the bowl picture it clears every bell. Its job changes page by page (see below)."),
        ("FX", "EFFECTS. Held 0.7 s: reset the page you are on."),
        ("SEL", "Its job changes page by page (see below)."),
        ("SELECT and ALGORITHM", "Move between rows, and change the row under the cursor."),
        ("K1 to K4", "The four knobs. Each page says what they do, and a row of small chips above the bottom bar shows it."),
        ("F3 and G5 together", "The lowest and the highest key: silence. Every ring, loop and the clock stop."),
    ):
        w("| %s | %s |" % row)
    w("")
    w("A tap of HOME, EDIT, SEQ, GLO and (on some pages) SEL acts when the button is let go, a few tens of milliseconds later, because held, each of them means something else.\n")

    # ---------------------------------------------------------------- every page
    w("## Every page\n")
    w("Each page below has the screen as the FM-1 draws it, and beside it each control with what it does there.\n")
    by = {c[0]: c for c in B.CARDS}
    seen = set()
    for gt, ids in B.GROUPS:
        w("### %s\n" % gt)
        w(INTRO[gt] + "\n")
        for pid in ids:
            c = by[pid]
            seen.add(pid)
            slug, title, lit, rows = c[0], c[1], c[4], c[5]
            extra = c[6] if len(c) > 6 else None
            w("#### %s\n" % title)
            w("![%s: the screen, and what each control does](fm1-buttons/%s.png)\n" % (title, slug))
            w("| Control | What it does |")
            w("| --- | --- |")
            for ctrl, _g, text in rows:
                w("| %s | %s |" % (ctrl, text))
            w("")
            for x in (lit, extra):
                if x:
                    w("Lights: %s\n" % x)
    missing = [c[0] for c in B.CARDS if c[0] not in seen]
    if missing:
        sys.exit("gen_userguide: pages that no group holds: %s" % ", ".join(missing))

    # ---------------------------------------------------------------- what people do most
    w("## What people do most\n")
    w("### Make a set and hear what it left out\n")
    w("1. Press **PRESETS** to choose the way.")
    w("2. On MAKE, press **SELECT** to move between rows and **ALGORITHM** (or a knob) to change them. Control and Correction need a target and a tolerance; Gathering "
      "needs chips switched on or off with **SEL**; Ordering is a ladder of rows.")
    w("3. Play the keys. Press **ARP** to hear the rings the set left out, and **ARP** again to come back.")
    w("4. Press **SAVE** to read the label of the set, and **HOME** for the pitch map and the keyboard.")
    w("5. Hold **FX** for 0.7 s to put the way back to its start.\n")
    w("### Collect four sets and play them together\n")
    w("1. Make a set in a way and press **REC**. It goes into the exhibition's slot for that way.")
    w("2. Do the same in the other ways you want. The exhibition counts the sets made (\"n of 4\").")
    w("3. Press **SEQ** for EXHIBITION. **ALGORITHM** or **K1** chooses how they are played: play concert, all as one, layered, in sequence, in dialogue. **PLAY** plays all of them.")
    w("4. Press **SEQ** again for TRACKS: each collected set is a track with a level, a mute and a solo, and a fifth track plays the rings none of them kept. "
      "**PLAY** starts the loops. **SEQ** again shows them as LANES.\n")
    w("### Send a set to the site, or get one from it\n")
    w("A set code is one way's settings as a few bytes, written as text that starts with SM1- (for example `SM1-AEAAA-HD2UA-ABT3O-G`). It is the same on the FM-1 and on the site, "
      "so a set made on one can be made on the other. It carries no pitch and never moves a ring. On a Make page of the site, the Set code section has Copy, Paste a code, "
      "and, in Chrome or Edge with the FM-1 connected by USB, Send to the FM-1 and Get from the FM-1. The FM-1 says \"Code in\" or \"Code out\" for two seconds.\n")
    w("### Leave it playing in a room\n")
    w("1. Collect at least one set.")
    w("2. On GLOBAL, press **ENV** to switch exhibition mode on. It is saved.")
    w("3. Leave the FM-1 alone. After a minute with no key, button, knob or MIDI message, it plays the collected sets in the exhibition's listening modes, one piece after another, on the bowl picture and on the sand.")
    w("4. The first touch of any kind stops it and gives the page back that you were on. A key still sounds. It never begins over something you started.\n")
    w("### Play with the hands\n")
    w("- **Keep a note ringing:** LFO until HANDS, then K1 or SEL for hold. A key let go keeps ringing; the next press of the same key lets it go. ENV lets every kept note go.")
    w("- **More than one ring a key:** HANDS, K2 for chord. In a set the extra rings are the ones next to the key's own ring in the list, each exactly as measured.")
    w("- **Arpeggio:** hold ARP for 0.7 s for the ARP page, press ARP again to switch it on, and hold keys. The first key held starts the clock if it is stopped. It is always off when the FM-1 starts.")
    w("- **Sixteen steps:** hold ARP again for STEPS. SEL accents the step under the cursor, ENV makes it a rest, REC writes the keys you strike into it, and a tap of ARP throws the dice.")
    w("- **Chance, Euclid spacing and rolls:** hold ARP again for SHAPE.")
    w("- **Record a take and loop it:** hold ARP again for KEEP. REC waits for your first key, takes what you play, and loops it when you press REC again. There are eight slots (ENV keeps the take in the chosen slot).\n")
    w("### Clear every bell\n")
    w("On the bowl picture (EDIT until you see the pool), press **ENV** (its chip says STOP). Every ring stops, the pool empties, and the water stills.\n")
    w("### Put a page back as it came\n")
    w("Hold **FX** for 0.7 s on any page. Each page's card above says what that resets. On GLOBAL's second and third cards, hold **ARP** instead (see Your settings).\n")
    w("### Start a new selection from scratch\n")
    w("On GLOBAL's first card, hold **FX** for 0.7 s (the card's title says FX HELD: BASIC). Everything goes back to basic at once, instantly: the four ways' own settings and the way (Control), what is heard, the voice, TOUCH and SCULPT, HANDS, the arpeggio, the steps and the shape, the effects and the tracks. "
      "A notice says BACK TO BASIC. It keeps what you made and the instrument's own: the sets you collected in the exhibition and the keep slots, and the MIDI channel, tempo, sync, click, link, level, exhibition mode, start page, sleep, your personal settings and NATURAL. There is no question and no undo, but nothing collected is touched. A tap of FX still opens the FX page.\n")
    w("### Get the original bell sound back\n")
    w("On GLOBAL's third card, hold **FX** for 0.7 s (the card's title says FX HELD: ORIGINAL BELLS). The bells go back to the sound they were measured at, at once: NATURAL goes off, and everything that shapes a ring after it is struck goes back to nothing: what is heard, the decay and the damping, the envelope, the filter and the LFOs (VOICE and LFO), TOUCH and SCULPT, and the effects. "
      "A notice says ORIGINAL BELLS. It keeps how you play and what you made: the free mode's ring and octave, the sets and the way, HANDS, the arpeggio, the steps and the shape, the tracks, and the instrument's own settings. There is no question and no undo. The other hold, FX on the first card, is bigger: it starts a whole new selection.\n")
    w("### Ask the device what a knob does\n")
    w("Hold **LFO** for 0.7 s. HELP opens on the controls of the page you came from: each knob and button on a plate, and in a line or two what it does there (one screen, or two or three on a page with many). SELECT or ALGORITHM turn to the next screen, then the four picture cards: the panel, what is hidden, the symbols, about. Hold LFO again to go back to MAKE.\n")

    # ---------------------------------------------------------------- your settings
    w("## Your settings\n")
    w("GLOBAL has three cards. **ARP** turns to the next (a tap on GLOBAL), and after the last back to the first. The first holds the FM-1's settings: MIDI channel, sync, tempo, click, VIBE LINK, "
      "exhibition mode (ENV), the page it opens on (START, SELECT) and when the screen sleeps (SLEEP, OCT- and OCT+). The second and the third are yours, and they work on the whole instrument:\n")
    w("| Setting | Choices | What it does |")
    w("| --- | --- | --- |")
    w("| STAY (K1) | short, auto, long, hold | How long a struck ring stays shown, on the bowl pool and on the bars. Short is 30 dB down, auto 40 dB, long 60 dB; hold keeps it until you clear it with ENV on the bowl picture. The decay picture always shows the ring's real time. |")
    w("| WAVES (K2) | calm, normal, strong, wild | How lively the water and the sand are. |")
    w("| LOOK (K3) | teal, ink, sand | The colours of every screen of every page. |")
    w("| NOTICE (K4) | normal, long | How long a note stays on the hint line, on every page: 1.8 seconds, or twice as long. |")
    w("| NATURAL (K1, third card) | off, light, full | How alive each strike sounds. Off is the ring exactly as measured, the same every time. Light is about half of full. Full (the default) adds chance, a slow shimmer, a soft tick and a darker soft strike, and a key struck faster is harder. A ring's pitch is never moved. |")
    w("")
    w("All five are saved. **Hold ARP for 0.7 s on the second or the third card** and all five go back as they came (SETTINGS RESET; NATURAL back to full). On the first card, a held ARP still opens the ARP page.\n")
    w("The page GLOBAL: the three looks, above, shows them side by side. Teal is the site's own: white paper, ink and one teal. Ink is white paper and greys, with nothing coloured. Sand is a warm paper with a brown. "
      "The whole screen changes at once, the tabs, the page and the status line, and the contrast of every look was measured on every screen, so text stays readable in all three.\n")

    # ---------------------------------------------------------------- start-up, standby, saving
    w("## Start-up, standby and saving\n")
    w("**Start-up.** The start-up page shows for 1.8 seconds, or until any touch. Then the page you left is drawn.\n")
    w("**Standby.** The FM-1 cannot tell when it is switched off, so the off screen is one you call: hold **GLO** for 0.7 s. Every sound, loop, rhythm and the clock stop, "
      "the lights go out and the screen goes dark (on the FM-1 the backlight is switched off too). A change you made is saved first, once the sound has faded. "
      "Any new touch wakes it, and only wakes it: a key, a button, a knob turned, or a MIDI note or controller (the clock does not). Standby is not saved: a new power-on always starts as usual.\n")
    w("**Sleep.** The screen can also sleep by itself. On GLOBAL, OCT- and OCT+ make the time shorter or longer.\n")
    w("**Saving.** The four ways' state, the collected sets, the tone, the tracks, the effects and the MIDI settings are written to the FM-1's memory two seconds after a change, "
      "when nothing is sounding and the loops and the clock are stopped. Rhythm modes are always off at power-on, so a saved set never wakes up playing, and "
      "the TRACKS switch \"keys on all tracks\" is not saved, so every start is one bell to a key.\n")

    # ---------------------------------------------------------------- trouble
    w("## When something does not work\n")
    w("| What you see | What to try |")
    w("| --- | --- |")
    for a, b in TROUBLE:
        w("| %s | %s |" % (a, b))
    w("")
    w("When the installer program (not the page) stops, it says why and exits with a number: 3 the FM-1 was not found, 4 the connection was lost, 5 it timed out, 6 it is not the model this "
      "package is for. Nothing is written to the FM-1 for 3 or 6.\n")
    w("To report something, open an issue on the project's page on GitHub, and say the firmware version, the page you were on and what you did.\n")

    # ---------------------------------------------------------------- words
    w("## Words used here\n")
    w("| Word | Meaning |")
    w("| --- | --- |")
    for a, b in GLOSSARY:
        w("| %s | %s |" % (a, b))
    w("")

    # ---------------------------------------------------------------- licence
    w("## Licence and credits\n")
    w("The firmware is a fork of [Dinghy](https://github.com/zvenson/dinghy) (GPL-3.0). The update path, the USB rescue, MIDI, USB audio, the panel and the screen driver are Dinghy's; "
      "the app on top is new. The whole is GPL-3.0-only: whoever gets this firmware gets its source, in the project's repository. The ring measurements are from the Lurie Carillon "
      "(CC BY 4.0); the credit is in `LICENSING.md`.\n")
    return "\n".join(L) + "\n"


def check():
    ok = True
    t = body()
    for i, ch in enumerate(t):
        if ch in "\u2013\u2014":
            print("gen_userguide: a dash in the text: %r" % t[max(0, i - 30):i + 30])
            ok = False
            break
    for slug in [c[0] for c in B.CARDS] + ["looks"]:
        if not (ROOT / "docs" / "fm1-buttons" / (slug + ".png")).exists():
            print("gen_userguide: the picture fm1-buttons/%s.png is missing: run python3 tools/gen_buttons.py" % slug)
            ok = False
    if not OUT.exists() or OUT.read_text() != t:
        print("gen_userguide: docs/USER-GUIDE.md is not what tools/gen_userguide.py makes: run it")
        ok = False
    if ok:
        print("gen_userguide: %d pages, %d lines, the file matches" % (len(B.CARDS), t.count("\n")))
    return ok


if __name__ == "__main__":
    if "--check" in sys.argv:
        sys.exit(0 if check() else 1)
    OUT.write_text(body())
    print("wrote %s" % OUT)
