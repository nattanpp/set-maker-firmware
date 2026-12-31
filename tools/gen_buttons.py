#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""What every button and knob does, page by page: docs/FM1-BUTTONS.md, and one picture card per page in docs/fm1-buttons/ (the
page's screen as the device draws it, and beside it each control with the symbol its chip carries).

  python3 tools/gen_buttons.py            writes docs/FM1-BUTTONS.md and the cards (needs build/ui from tests/setui_check.py, and Pillow)
  python3 tools/gen_buttons.py --check    checks docs/FM1-BUTTONS.md is what this makes, and that every card's chips (K1 to K4, SEL, ENV)
                                          are the ones firmware/src draws with ui_hint(): the words come from reading firmware/src/dinghy.c,
                                          the chips are checked against the screens' code
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import gen_glyphs  # noqa: E402  (importing it writes nothing)

MD = ROOT / "docs" / "FM1-BUTTONS.md"
CARDS_DIR = ROOT / "docs" / "fm1-buttons"
UI = ROOT / "build" / "ui"

# the plain words for each symbol (the help card's legend says the same on the device)
WORD = {
    "make": "make", "label": "label", "tone": "tone", "exhib": "exhibition", "fx": "effects", "global": "global", "help": "help",
    "map": "pitch map", "keys": "keyboard", "lanes": "lanes", "tracks": "tracks", "play": "play", "stop": "stop", "collect": "collect",
    "strike": "strike", "asone": "as one", "mute": "mute", "solo": "solo", "pin": "pin", "freeze": "freeze", "bypass": "bypass",
    "up": "up", "down": "down", "check": "tick", "tol": "tolerance", "range": "range", "cut": "cut", "level": "level", "damp": "damping",
    "bank": "bank", "midi": "MIDI", "sync": "sync", "tempo": "tempo", "click": "click", "link": "link", "pitch": "boundary pitch",
    "drive": "drive", "echo": "echo", "room": "room", "dup": "duplicates", "gap": "gap", "parts": "partials", "fade": "decay",
    "left": "left out", "all": "all", "scope": "scope", "beat": "beat", "demo": "exhibition mode",
    "voice": "voice", "lfo": "LFO", "free": "free mode", "attack": "attack", "sustain": "sustain", "release": "release",
    "flp": "low-pass", "fbp": "band-pass", "fhp": "high-pass", "cutoff": "cutoff", "reso": "resonance", "rate": "rate",
    "depth": "depth", "shape": "shape", "dest": "destination", "bend": "bend", "octave": "octave", "shsine": "sine",
    "shtri": "triangle", "shsq": "square", "shsaw": "falling saw", "shsteps": "steps",
    "touch": "touch", "sculpt": "sculpt", "dyn": "dynamics", "hard": "hardness", "bloom": "bloom", "life": "life", "slope": "slope",
    "sweep": "sweep", "hands": "hands", "hold": "hold", "chord": "chord", "glide": "glide",
    "arp": "arpeggio", "steps": "steps", "gate": "gate", "swing": "swing", "accent": "accent", "rest": "rest", "dice": "dice", "write": "write", "euclid": "Euclid", "roll": "roll",
    "keep": "keep", "rec": "record", "undo": "undo",
}

# A card: slug, title, the title's symbol, the screen it shows (a name in build/ui), what is lit, the rows.
# A row: the control, the symbol on its chip (or the panel's), and what it does.
# Where a page has the six chips (K1 to K4, SEL, ENV), the card's rows carry them, and --check finds the same six in the source.
H = "held 0.7 s"
CARDS = [
    ("everywhere-pages", "Every page: moving about", "make", "picker-4", None, [
        ("HOME", "make", "MAKE. Again: PITCH MAP, again: KEYBOARD. It acts when it is let go. Held, with SELECT turned: the page picker, and letting go goes to the page shown."),
        ("SAVE", "label", "LABEL."),
        ("EDIT", "tone", "TONE. Again: the next picture (bars, bowl, decay, spectrum, sand, scope, waterfall, orbit). The bowl picture is a pool of still water: every ring that sounds puts its bowl in it and ripples cross the whole pool; the decay picture gets a cursor that runs along its time. Held 0.7 s: the scope; held again: back to the bars."),
        ("SEQ", "exhib", "EXHIBITION. Again: TRACKS, again: LANES. Held 0.7 s: LANES; held again: back to EXHIBITION."),
        ("FX", "fx", "Tap: EFFECTS, and back to where you were. Held 0.7 s: reset the page you are on (each card says what that does)."),
        ("LFO", "voice", "Tap: VOICE; again: LFO; again: TOUCH; again: SCULPT; again: HANDS; again: back to where you were. It acts when it is let go. Held 0.7 s: HELP, four cards (the panel, what is hidden, the symbols, about; SELECT or ALGORITHM turns them); held again: back to MAKE."),
        ("GLO", "global", "Tap: GLOBAL; again: back to MAKE. It acts when it is let go. Held 0.7 s: the STANDBY: the sound and the clock stop, the lights go out and the screen goes dark (on the FM-1 its backlight too); the next touch of any kind, a key, a button, a knob or a MIDI message, wakes it, and only wakes it."),
        ("PRESETS", None, "The way: Control, Correction, Gathering, Ordering. On GLOBAL it also returns to MAKE."),
    ], "HOME lit on MAKE, PITCH MAP and KEYBOARD; SAVE on LABEL; EDIT on TONE; SEQ on EXHIBITION, TRACKS and LANES; FX on its page and while any effect is on; LFO on VOICE, LFO, TOUCH, SCULPT, HANDS, ARP and STEPS, and while an LFO is going somewhere; GLO on GLOBAL."),
    ("everywhere-sound", "Every page: the sound", "play", "make-playing", None, [
        ("Keys", None, "Each key plays its ring. SEL held and a key: the cursor goes to that ring (TONE, PITCH MAP, KEYBOARD)."),
        ("F3 + G5", "stop", "The lowest and the highest key together: silence. Every ring, loop and the clock stop."),
        ("OCT- OCT+", "bank", "The bank of 27 keys, down or up: the keys play the next 27 rings. Both together: the first bank. In the free mode (VOICE) they are the octave instead, and both together are the middle."),
        ("PLAY", "play", "Play the set, or stop. EXHIBITION: all four sets together. TRACKS and LANES: the loops. GLOBAL: the clock."),
        ("ARP", "left", "Tap: hear the rings the set left out; again: back to the set (on GLOBAL it is the second card instead). On the ARP page: the arpeggio on or off; on the STEPS page: the dice. Held 0.7 s: the ARP page; held again: STEPS; held again: SHAPE; held again: KEEP; held again: back to where you were."),
        ("REC", "collect", "Collect this way's set in the exhibition. On GLOBAL: tap the tempo. On STEPS: write. On KEEP: record."),
        ("K3", "cutoff", "The brightness, which is the filter's cutoff (the same one VOICE shows), on every page except FX (echo), VOICE (cutoff itself), LFO (the second LFO's rate), TOUCH (bloom), SCULPT (the light's depth), HANDS (glide), ARP (range), STEPS (gate) and GLOBAL (tempo). Each turn says BRIGHTNESS and the percent. From fully open, turn it down to close a low-pass; turn it up to open it again. It is never the volume: the panel's MASTER knob is that, and the software level is on GLOBAL (ALGORITHM)."),
    ], "OCT- and OCT+ lit while there is a bank (or, in the free mode, an octave) that way; ARP lit while you hear what the set left out, while the arpeggio runs, and on the ARP, STEPS, SHAPE and KEEP pages; REC lit when this way's set is collected (on KEEP: while a take or an overdub is recorded); PLAY lit while sound plays and blinking on the beat while the clock runs; each key glows where it has a ring and brightly while that ring sounds."),

    ("make-control", "MAKE: Control", "control", "make-0", "ENV lit while the set plays as one.", [
        ("SELECT", None, "The target, from ring to ring."),
        ("ALGORITHM", None, "The target, in cents."),
        ("K1", "tol", "Tolerance, in cents (0 to 300): how far from the target a ring may be and stay."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("ENV", "asone", "Play the set as one, all rings at once; again: stop."),
        ("FX", None, "Held: the way back to where it started."),
    ]),
    ("make-correction", "MAKE: Correction", "correction", "make-1", "ENV lit while the set plays as one.", [
        ("SELECT", None, "The target, from ring to ring."),
        ("ALGORITHM", None, "The target, in cents."),
        ("K1", "tol", "Tolerance, in cents (5 to 200)."),
        ("K2", "range", "Range, in cents (40 to 400): how far a ring may be cut to reach the target."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("SEL", "cut", "Tap: cut every ring that needs it. Held 0.7 s: take every cut back (HOLD SEL: UNDO is on the screen while there are cuts)."),
        ("ENV", "asone", "Play the set as one, all rings at once; again: stop."),
        ("FX", None, "Held: take every cut back."),
    ]),
    ("make-gathering", "MAKE: Gathering", "gathering", "make-2", "ENV lit while the set plays as one.", [
        ("SELECT", None, "The cursor, over the sixteen chips."),
        ("ALGORITHM", None, "The cursor, as SELECT."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("SEL", "check", "Switch the chip under the cursor on or off."),
        ("ENV", "asone", "Play the set as one, all rings at once; again: stop."),
        ("FX", None, "Held: every chip back to where it started."),
    ]),
    ("make-ordering", "MAKE: Ordering", "ordering", "make-3", "ENV lit while the set plays as one.", [
        ("SELECT", None, "The cursor, over the nine rows."),
        ("ALGORITHM", None, "The value of the row under the cursor."),
        ("K1", "tol", "Duplicate width, in cents (0 to 100): rings this close count as duplicates."),
        ("K2", "gap", "Gap, in cents (50 to 400): a jump wider than this is a gap."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("SEL", "up", "Flip the direction of the order."),
        ("ENV", "asone", "Play the set as one, all rings at once; again: stop."),
        ("FX", None, "Held: the order back to where it started."),
    ]),

    ("map", "PITCH MAP", "map", "map-pinned", "SEL lit while the ring under the cursor sounds.", [
        ("SELECT", None, "The cursor: the next ring, or the one before."),
        ("ALGORITHM", None, "The cursor, ten rings at a time."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("SEL", "strike", "Tap: strike the ring under the cursor. Held with a key: the cursor goes to that key's ring. Held 0.7 s: pin the ring (again: let it go); the map then says, for the ring under the cursor, its interval to the pinned one and the beat between the two (in Hz: how often a second their nearest loud partials wobble against each other; the symbol goes grey when none are within 20 Hz)."),
        ("ENV", "asone", "Play the set as one, all rings at once; again: stop."),
    ]),
    ("keys", "KEYBOARD", "keys", "keys-pinned", "SEL lit while the key's ring sounds.", [
        ("SELECT", None, "The cursor: the next key, or the one before."),
        ("ALGORITHM", None, "The cursor, nine keys at a time."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("SEL", "strike", "Tap: strike what the key under the cursor reaches. Held 0.7 s: pin that ring (again: let it go); the key under the cursor then shows its interval to it and the beat between the two, in Hz."),
        ("ENV", "asone", "Play the set as one, all rings at once; again: stop."),
    ]),
    ("label", "LABEL", "label", "label-03", None, [
        ("SELECT", None, "The field of the label (eleven of them)."),
        ("ALGORITHM", None, "Scroll a long field."),
        ("K3", "cutoff", "Brightness (no chip: the label has none)."),
        ("ENV", None, "Play the set as one, all rings at once; again: stop (no chip)."),
    ]),

    ("tone", "TONE", "tone", "tone", "SEL lit while the ring under the cursor sounds; ENV lit while the set plays as one.", [
        ("SELECT", None, "The ring: next, or before. On the bowl picture the title and the numbers under the pool are the ring under the cursor's; every ring that sounds, whichever it is, has its bowl in the pool."),
        ("ALGORITHM", None, "The ring, ten at a time."),
        ("K1", "parts", "Partials heard (1 to 8)."),
        ("K2", "fade", "Decay: how long the ring is left to fade (x0.25 to x4)."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("K4", "damp", "Damping, on or off."),
        ("SEL", "strike", "Tap: strike the ring. Held with a key: the cursor goes to that ring. Held 0.7 s: pin it (again: let it go)."),
        ("ENV", "asone", "On the bowl picture: clear every bell (every bowl leaves the pool, every ring is silenced, the water stays and stills; the chip says STOP). On the other pictures: play the set as one; again: stop."),
        ("EDIT", "tone", "Again: the next picture. Held 0.7 s: the scope."),
        ("FX", None, "Held: partials, decay and damping back to where they started."),
    ]),
    ("scope", "TONE: scope and tuner", "scope", "scope-pinned-target", "SEL lit while the ring sounds; ENV lit while the trace is frozen.", [
        ("SELECT", None, "The ring: next, or before."),
        ("K1", "parts", "Partials heard (1 to 8)."),
        ("K2", "fade", "Decay (x0.25 to x4)."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("K4", "damp", "Damping, on or off."),
        ("SEL", "strike", "Strike the ring (held 0.7 s: pin it). A pinned ring is what the tuner measures against, within 10 cents; without a pin it is the way's target."),
        ("ENV", "freeze", "Freeze the trace to read it; again: let it run. Leaving the page lets it run."),
        ("EDIT", "scope", "Held 0.7 s: back to the bars."),
    ]),
    ("waterfall", "TONE: waterfall", "spectrum", "waterfall-gathering-chord", "SEL lit while the ring sounds; ENV lit while the picture is frozen.", [
        ("SELECT", None, "The ring: next, or before."),
        ("K1", "parts", "Partials heard (1 to 8)."),
        ("K2", "fade", "Decay (x0.25 to x4)."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("K4", "damp", "Damping, on or off."),
        ("SEL", "strike", "Strike the ring (held 0.7 s: pin it). The picture is the spectrum of everything that sounds, one row every 50 ms, the newest at the top and four seconds in all: a struck ring is a line that thins as its partials die."),
        ("ENV", "freeze", "Freeze the picture to read it; again: let it run. Leaving the page lets it run."),
        ("EDIT", "tone", "Again: the next picture. Held 0.7 s: the scope."),
    ]),
    ("orbit", "TONE: orbit", "tone", "orbit-gathering-chord", "SEL lit while the ring sounds.", [
        ("SELECT", None, "The ring: next, or before."),
        ("K1", "parts", "Partials heard (1 to 8)."),
        ("K2", "fade", "Decay (x0.25 to x4)."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("K4", "damp", "Damping, on or off."),
        ("SEL", "strike", "Strike the ring (held 0.7 s: pin it). The wheel is the pitch of everything that sounds: one orbit for each octave, the highest outside, and round it the note, C at the top. Each partial is a dot, larger and darker the louder it is, and it fades for about a second after it is gone."),
        ("ENV", "asone", "Play the set as one; again: stop."),
        ("EDIT", "tone", "Again: back to the bars. Held 0.7 s: the scope."),
    ]),

    ("exhibition", "EXHIBITION", "exhib", "exhib-four-sel3", "SEL and ENV lit when the selected way's set is made.", [
        ("SELECT", None, "The way (four rows)."),
        ("ALGORITHM", None, "The listening mode: concert, all as one, layered, in sequence, in dialogue."),
        ("K1", "exhib", "The listening mode, as ALGORITHM."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("SEL", "play", "Play the selected way's set; again: stop. Not made yet: a notice says so."),
        ("ENV", "make", "Edit that set in the workshop: it opens on MAKE."),
        ("PLAY", "play", "All four sets together, in the chosen mode. Until all four are made, a notice counts them (n of 4)."),
        ("FX", None, "Held: clear the selected set."),
    ]),
    ("tracks", "TRACKS", "tracks", "mix-five", "SEL lit while the track is muted; ENV lit while it is soloed.", [
        ("SELECT", None, "The track (five: the four sets and, last, the rings none of them kept, played as they were measured; it sounds once a set is collected, and is empty when the sets between them keep all 200)."),
        ("ALGORITHM", None, "The selected track's level."),
        ("K1", "level", "The selected track's level."),
        ("K2", "tempo", "The loops' speed (three steps)."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("K4", "keys", "What the keys play: the working set, or every track that sounds (one key strikes that ring on each track)."),
        ("SEL", "mute", "Mute the track, or let it play."),
        ("ENV", "solo", "Solo the track, or let the others play."),
        ("PLAY", "play", "Start the loops, or stop them."),
        ("FX", None, "Held: levels, mutes and solos back to where they started."),
    ]),
    ("lanes", "LANES", "lanes", "lanes-five", "SEL lit while the track is muted; ENV lit while it is soloed.", [
        ("SELECT", None, "The track (five, the last one the rings none of the four sets kept)."),
        ("ALGORITHM", None, "The selected track's level."),
        ("K1", "level", "The selected track's level."),
        ("K2", "tempo", "The loops' speed (three steps)."),
        ("K3", "cutoff", "Brightness: the filter's cutoff (see VOICE)."),
        ("K4", "keys", "What the keys play: the working set, or every track that sounds (one key strikes that ring on each track)."),
        ("SEL", "mute", "Mute the track, or let it play."),
        ("ENV", "solo", "Solo the track, or let the others play."),
        ("PLAY", "play", "Start the loops, or stop them."),
        ("FX", None, "Held: levels, mutes and solos back to where they started."),
    ]),

    ("voice", "VOICE", "voice", "voice-free", "SEL lit in the free mode; ENV lit while a held key holds (sustain at its top).", [
        ("SELECT", None, "The row (eight): the mode, the ring, attack, sustain, release, the filter's type, cutoff, resonance."),
        ("ALGORITHM", None, "The value of the row under the cursor."),
        ("K1", "attack", "Attack: how long a key takes to come up, from none to 2.5 seconds."),
        ("K2", "release", "Release: how long a let-go key takes to fade, from the quick damp to 10 seconds. Set, it beats the damping."),
        ("K3", "cutoff", "The filter's cutoff, from 100 Hz to 16 kHz. The other pages' K3 turns this same cutoff, as a brightness."),
        ("K4", "reso", "The filter's resonance (0 to 7)."),
        ("SEL", "free", "SET (a key plays the set's ring as measured, nothing bends it) or FREE (the keys are semitones of one ring, the wheel bends it). The mode row's value picks how far the wheel reaches: 2, 7 or 12 semitones."),
        ("ENV", "sustain", "Hold (sustain at its top: a held key does not die away) or let it ring as the ring does. Sustain between: the decay slows by that much while the key is held."),
        ("OCT- OCT+", "octave", "In the free mode: the octave of the keys (seven of them); both together: the middle one, where C4 (the eighth key) plays the ring as measured."),
        ("PLAY", "play", "Play the set, to hear it."),
        ("FX", None, "Held: the whole voice back to where it started (the set mode, no envelope, no filter)."),
    ]),
    ("lfo", "LFO", "lfo", "lfo-vibrato", "SEL lit while the LFO under the cursor goes somewhere.", [
        ("SELECT", None, "The row (eight): for each of the two LFOs, its rate, depth, shape and where it goes."),
        ("ALGORITHM", None, "The value of the row under the cursor. A rate is 0.05 to 20 Hz, or on the beat (a bar, 2 beats, 1, a half, a quarter) at the tempo of the clock."),
        ("K1", "rate", "The first LFO's rate."),
        ("K2", "depth", "The first LFO's depth (0 to 8)."),
        ("K3", "rate", "The second LFO's rate."),
        ("K4", "depth", "The second LFO's depth."),
        ("SEL", "dest", "Where the LFO under the cursor goes: nowhere, the level (a tremolo), the cutoff, the pitch (free mode only: a vibrato of up to a semitone) or the sweep (the light of SCULPT moves along the partials, up to eight either way)."),
        ("ENV", "shape", "The shape of that LFO: sine, triangle, square, falling saw, steps (a new level each cycle)."),
        ("PLAY", "play", "Play the set, to hear it."),
        ("FX", None, "Held: both LFOs back to where they started (no depth)."),
    ]),

    ("touch", "TOUCH", "touch", "touch-struck", "SEL lit while a hard strike is on (dynamics and hardness both above 0); ENV lit while the bloom is above 0.", [
        ("SELECT", None, "The row (four): dynamics, hardness, bloom, life."),
        ("ALGORITHM", None, "The value of the row under the cursor (0 to 7). The strip below shows the last key's strike and the eight partials as they sound now."),
        ("K1", "dyn", "Dynamics: how much the speed of your playing matters. The FM-1's keys are switches, with no pressure, so a roll of keys is struck hard and slow single keys softly. At 0 it is not none while NATURAL is on: the speed of your hand still counts a little (full as 3: a key after a pause about 88, a roll about 111; light as 2: 92 to 107; against 70 to 127 at 7). With NATURAL off, 0 is none (every key 100). A keyboard with velocity or MIDI brings its own."),
        ("K2", "hard", "Hardness: how much a soft strike darkens the ring, by holding back the partials above the ring's own pitch, the more the higher they sit; the pitch and anything below it are never held back. A hard strike (127) is the ring as measured. 0 is not none while NATURAL is on: every strike already gets the natural amount (4 at full, 2 at light), and a row at 0 shows AUTO on the screen. With NATURAL off it is none, and shows OFF."),
        ("K3", "bloom", "Bloom: how slowly a held key opens. The partials come in one after another from the ring's own pitch upward, a step taking 17 ms to 1.4 s."),
        ("K4", "life", "Life: how much each strike differs from the last, in loudness and decay of each partial and in the tuning of every partial but the ring's own pitch, which is never moved. 0 is not none while NATURAL is on: every strike already varies a little (about the size of 3 at full, 2 at light), 7 is a lot."),
        ("SEL", "strike", "STRUCK: a mallet that feels the speed of the hand (dynamics 4, hardness 4, bloom off, life 3)."),
        ("ENV", "sustain", "BOWED: a held key that opens slowly and stays (dynamics 0, hardness 0, bloom 5, life 2, and on VOICE an attack of 3 and the sustain at its top)."),
        ("PLAY", "play", "Play the set, to hear it."),
        ("FX", None, "Held: dynamics, hardness, bloom and life back to 0 (the natural floor of each while NATURAL is on)."),
    ]),
    ("sculpt", "SCULPT", "sculpt", "sculpt-sculpted", "SEL lit while the drawbar under the cursor is muted; ENV lit while it sounds alone.", [
        ("SELECT", None, "The drawbar (eight): one for each of a ring's eight partials, the first being the ring's own pitch, the rest in the order the ring's data lists them, roughly the strongest first."),
        ("ALGORITHM", None, "That drawbar's level, 0 to 10: 0 mutes it, 8 is the ring as measured, 10 is 6 dB up. It acts at once, on a ring that is ringing, and glides. Only loudness moves: the pitch is the ring's."),
        ("K1", "slope", "Slope (minus 8 to 8): tilts the whole ring. The higher a partial, the more it is lowered or lifted, up to 14 dB at the eighth."),
        ("K2", "sweep", "The light: a spotlight that stands on one place along the partials, in quarter steps. The LFO's sweep destination moves it for you."),
        ("K3", "depth", "The light's depth (0 to 7): the partials inside it stand up and the others sit down, by up to 10 dB."),
        ("K4", "range", "The light's width, in four steps, from one partial either side to four."),
        ("SEL", "mute", "Mute the drawbar under the cursor, or bring it back."),
        ("ENV", "solo", "That drawbar alone, every other muted; again: all back."),
        ("PLAY", "play", "Play the set, to hear it."),
        ("FX", None, "Held: the drawbars, the slope and the light back to where they started (TOUCH's four stay)."),
    ]),

    ("hands", "HANDS", "hands", "hands-set-chord", "SEL lit while HOLD is on; ENV lit while a note is kept.", [
        ("SELECT", None, "The row (four): hold, chord, glide, keys."),
        ("ALGORITHM", None, "The value of the row under the cursor."),
        ("K1", "hold", "Hold: off, or latch. With latch on, a key let go keeps ringing, and the next press of the same key lets it go. With VOICE's sustain at its top a kept ring never dies: a drone. Turning hold off lets everything go."),
        ("K2", "chord", "Chord (0 to 7): one key sounds more rings. In the set mode they are the rings next to it in the set's own list (the key's own, then one, two or three further up), each exactly as measured, so a chord never moves a ring's pitch; the picture shows where they sit. In the free mode, where pitch moves, they are semitones above the key: off, a fifth, an octave, major, minor, suspended, major seventh, minor seventh."),
        ("K3", "glide", "Glide (0 to 7): in the free mode only, a key slides to its pitch from the note before it, if that was struck in the last two and a half seconds; the higher, the slower, from about a thirtieth of a second to about two seconds. The set mode never glides: a ring's pitch is given."),
        ("K4", "keys", "Keys: SET, the keys play the set under its own first keys and the rest stay silent; WHOLE (the default), every key past the set's end plays the set again from its start, each ring exactly as measured, so the whole piano is playable."),
        ("SEL", "hold", "Hold on, or off."),
        ("ENV", "release", "LET GO: every kept note."),
        ("PLAY", "play", "Play the set, to hear it."),
        ("FX", None, "Held: hold, chord and glide back to off, and keys back to WHOLE."),
    ]),

    ("arp", "ARPEGGIO", "arp", "arp-set-updown", "SEL lit while swing is on; ENV lit while hold is on; ARP lit while the arpeggio runs.", [
        ("SELECT", None, "The row (six): mode (off, arpeggio, steps), pattern, rate, range, gate, swing."),
        ("ALGORITHM", None, "The value of the row under the cursor."),
        ("K1", "arp", "Pattern: up, down, up and down, as played, random. The keys you hold are the notes it walks; let go of them and it stops, unless hold is on."),
        ("K2", "tempo", "Rate, from the clock: a quarter, an eighth, an eighth triplet, a sixteenth, a sixteenth triplet, a thirty-second. The first key held starts the clock if it is stopped, and it stops again when the arpeggio does."),
        ("K3", "range", "Range (1 to 4). In the set mode each step up the range is two rings further up the set's own list, each exactly as measured, so no ring's pitch moves. In the free mode it is an octave each."),
        ("K4", "gate", "Gate: how long a note rings, from open (it rings out) to 8/8 of its step."),
        ("SEL", "swing", "Swing: straight, then four steps of late off-beats."),
        ("ENV", "hold", "Hold on or off. On: the arpeggio keeps playing after you let go of the keys; the next keys replace it."),
        ("PLAY", "play", "Play the set, to hear it."),
        ("ARP", "arp", "Tap: arpeggio on or off. Held 0.7 s: the STEPS page."),
        ("FX", None, "Held: pattern, rate, range, gate and swing back to where they started."),
    ]),

    ("steps", "STEPS", "steps", "steps-running", "SEL lit while the step under the cursor is accented; ENV lit while it is a rest; ARP lit while the pattern runs.", [
        ("SELECT", None, "The step under the cursor (16)."),
        ("ALGORITHM", None, "The place the step plays: up the set's own list (in the free mode, in semitones). The key you hold, or the first key if none, is where the pattern starts."),
        ("K1", "steps", "Length of the pattern, 1 to 16 steps."),
        ("K2", "tempo", "Rate, from the clock, as on the arpeggio page."),
        ("K3", "gate", "Gate, as on the arpeggio page."),
        ("K4", "swing", "Swing, as on the arpeggio page."),
        ("SEL", "accent", "The step under the cursor: accented, or not (louder)."),
        ("ENV", "rest", "The step under the cursor: a rest, or a note again."),
        ("REC", "write", "Write on or off. On: each key you strike writes the step under the cursor (its place in the bank) and the cursor moves on."),
        ("PLAY", "play", "Run or stop the pattern. Running it starts the clock if it is stopped."),
        ("ARP", "dice", "Tap: the dice, a new pattern. Held 0.7 s: the SHAPE page."),
        ("FX", None, "Held: the pattern back to the default."),
    ]),

    ("shape", "SHAPE", "euclid", "shape-running", "SEL lit while the step under the cursor rolls; ENV lit while it does not sound now (a rest on STEPS, or no hit in the Euclid pattern); ARP lit while the pattern runs.", [
        ("SELECT", None, "The step under the cursor (16), as on STEPS."),
        ("ALGORITHM", None, "The chance of the step under the cursor: always, 3 in 4, half, 1 in 4. Turned up it sounds more often."),
        ("K1", "euclid", "Euclid: this many hits spread as evenly as they can go over the pattern's length (0: off, the steps as drawn on STEPS). The places and the rests you drew stay: the hits play, the rest stay silent."),
        ("K2", "loop", "Spin: turns the Euclid ring round, 0 to 15 places."),
        ("K3", "roll", "The roll: how many strikes a rolling step makes (2, 3 or 4). Each one is softer."),
        ("K4", "accent", "An accent every 2 to 9 steps (off). It counts on its own, so it drifts against the notes."),
        ("SEL", "roll", "The step under the cursor: rolls, or not (it strikes again inside its own length)."),
        ("PLAY", "play", "Run or stop the pattern. Running it starts the clock if it is stopped."),
        ("ARP", "dice", "Tap: the dice, a new pattern. Held 0.7 s: the KEEP page."),
        ("FX", None, "Held: hits, spin, rolls, the accent and every chance back to nothing."),
    ]),

    ("keep", "KEEP", "keep", "keep-playing", "REC lit while a take or an overdub is recorded (blinking while it waits for the first key); PLAY lit while the loop plays; SEL lit while the chosen slot holds a take; ENV lit while the take has not been kept in a slot yet; ARP lit.", [
        ("SELECT", None, "The slot (eight): a filled box holds a take, a framed one is chosen."),
        ("K1", "level", "How loud the loop plays, from a tenth to the whole of the velocity you played. The take itself does not change."),
        ("REC", "rec", "Press: it waits for the first key and takes the keys from there; press again: the take ends, and it plays as a loop at once. Pressed while it loops: more notes go into the loop where you play them; again: back to the loop. What is kept is when, how long and how hard you played; the sound is whatever the FM-1 plays now."),
        ("PLAY", "play", "Stop the loop, or start it again from the top."),
        ("ARP", "undo", "Tap: the last pass of notes you added goes (once). Held 0.7 s: back to where you were."),
        ("FX", None, "Held: the take is forgotten."),
        ("SEL", "up", "Load the chosen slot as the take, stopped. A take not kept yet asks you to press again."),
        ("ENV", "collect", "Keep the take in the chosen slot. It waits until nothing sounds, because the flash erases; a slot that holds a take asks you to press again."),
    ]),

    ("fx", "EFFECTS", "fx", "fx-on", "SEL lit while the effects are bypassed.", [
        ("SELECT", None, "The row (eight): the boundary (off, leaves out above, leaves out below), its pitch, drive, echo mix, echo time, repeats, room mix, size."),
        ("ALGORITHM", None, "The value of the row under the cursor."),
        ("K1", "pitch", "The boundary's pitch, from 100 Hz to 16 kHz."),
        ("K2", "drive", "Drive (0 to 7)."),
        ("K3", "echo", "Echo mix (0 to 8)."),
        ("K4", "room", "Room mix (0 to 8)."),
        ("SEL", "bypass", "Bypass all four effects, or bring them back."),
        ("PLAY", "play", "Play the set, to hear them."),
        ("FX", None, "Tap: back to the page you came from. Held: every effect off."),
    ]),
    ("global", "GLOBAL", "global", "global-everything", "OCT- and OCT+ lit while the sleep can go shorter or longer; ARP lit on the second and third cards.", [
        ("ALGORITHM", None, "The software level, 0 to 11 (8 is the sound as it is, 11 is 1.9 times); the bar beside the click. It is the only place the level is. The panel's MASTER knob is the volume."),
        ("SELECT", None, "START: the page the FM-1 opens on at power-on (any of the twenty of the page picker; MAKE as it comes). It is on the last row, beside SLEEP."),
        ("OCT- OCT+", None, "SLEEP: how long it is left alone before the screen goes to the standby by itself (off, 1, 2, 5, 10 or 30 minutes). Any touch wakes it, and only wakes it. It does not begin while anything plays, sounds or the exhibition runs. They are the keys' banks on every other page."),
        ("K1", "midi", "The MIDI channel: Omni (all sixteen), then 1 to 16."),
        ("K2", "sync", "Tempo from here (INT), or from the clock that comes in (AUTO)."),
        ("K3", "tempo", "The tempo, 40 to 240 BPM."),
        ("K4", "click", "The click, on or off."),
        ("ARP", "left", "Tap: the next card: the second is the personal settings, the third is NATURAL (the next pages of this guide); again: back to the first. Held on the second or the third card: all five settings back as they came."),
        ("SEL", "link", "The VIBE FM link: off; on (the FM-1 sounds and its panel also goes out as controls); control (only a controller for the VIBE FM, no sound of its own; OCT- and OCT+ held for a second come back)."),
        ("ENV", "demo", "Exhibition mode, on or off. On: left alone for a minute (no key, button, knob or MIDI), the FM-1 plays the collected sets, piece after piece, each in the next way of listening. The first piece (and every odd one) is on the bowl picture of TONE: the pool, with the bowl of each ring the piece strikes in it while it sounds, and the title on the ring struck last; the others are on the sand. Any touch stops it, and that touch only wakes it; the page you were on comes back."),
        ("REC", "tempo", "Tap the tempo."),
        ("PLAY", "play", "Start or stop the clock."),
        ("PRESETS", None, "The way, and back to MAKE."),
        ("FX", None, "Held 0.7 s: everything back to basic, at once, to begin a new selection: the four ways' own settings (and the way: Control), what is heard, the voice, TOUCH and SCULPT, HANDS, the arpeggio, the steps and the shape, the effects and the tracks. It keeps what you made and the instrument's own: the sets collected in the exhibition, the keep slots, and the MIDI channel, tempo, sync, click, link, level, exhibition mode, start page, sleep, the personal settings and NATURAL. The title says FX HELD: BASIC; a notice says BACK TO BASIC. Nothing is asked and there is no undo, but nothing collected is touched. Tap: the FX page, as everywhere."),
    ]),
    ("help", "HELP", "help", "help-hidden", None, [
        ("SELECT", None, "The next card, or the one before: first this page's controls (what each knob and button does here, in a line or two: one card, or two or three on a page with many), then the panel, what is hidden, the symbols, about."),
        ("ALGORITHM", None, "The same."),
        ("LFO", "help", "Held 0.7 s on any page: HELP, opening on the controls of the page you came from. Held again on HELP: back to MAKE."),
    ]),
    ("global-settings", "GLOBAL: personal settings", "global", "global-pool-default", "ARP lit while this card shows.", [
        ("ARP", "left", "Tap on GLOBAL: the next card (three in all: the first, this one, NATURAL), and after the last back to the first. Held for 0.7 s on this card or the next: STAY, WAVES, LOOK, NOTICE and NATURAL all back as they came (the reset). On the first card a held ARP still opens the ARP page."),
        ("K1", "hold", "STAY: how long a struck ring stays shown, on the bowl pool and on the bars: short (the ring 30 dB down), auto (40 dB), long (60 dB) or hold (until it is cleared with ENV on the bowl picture). The decay picture keeps the ring's real time."),
        ("K2", "sweep", "WAVES: how lively the water and the sand are: calm, normal, strong or wild."),
        ("K3", "bloom", "LOOK: the colours of every screen of every page: teal, ink or sand (the pictures of the next page)."),
        ("K4", "time", "NOTICE: how long a note stays on the hint line, on every page: normal (1.8 s) or long (3.6 s)."),
    ]),
    ("global-natural", "GLOBAL: natural strike", "global", "global-natural-full", "ARP lit while this card shows.", [
        ("ARP", "left", "Tap: back to the first card. Held for 0.7 s on this card: the reset of all five personal settings, NATURAL back to full."),
        ("FX", None, "Held 0.7 s on this card (the card's title says FX HELD: ORIGINAL BELLS): the bells back to their original sound, at once: NATURAL goes off (the ring exactly as measured) and everything that shapes a ring after it is struck goes back to nothing: what is heard, the decay and the damping, the envelope, the filter and the LFOs, TOUCH and SCULPT, and the effects. It keeps how you play and what you made: the free mode's ring and octave, the sets and the way, HANDS, the arpeggio, the steps and the shape, the tracks and the instrument's own settings. A notice says ORIGINAL BELLS. Nothing asks and nothing undoes it."),
        ("K1", "life", "NATURAL: how alive each strike sounds, for the whole instrument: off, light or full (the default). Off is the ring exactly as measured, sample for sample: the same every time, nothing added, a key's hardness, life and dynamics at 0 mean none. Light is about half of full: less chance in loudness, decay and tuning, a shimmer and a tick half as strong, a soft strike a little darker (hardness 2, against 4), the speed of your hand worth dynamics 2 (against 3). Full adds chance, a slow shimmer of every partial, a soft tick as the strike lands, a soft strike darker and, by the speed of your hand, a key softer or harder. At no step is a ring's pitch moved. It is saved with the other settings; a set saved before 4.0 is full, as it was."),
    ]),
    ("looks", "GLOBAL: the three looks", "global", "looks-sheet", None, [
        ("K3", "bloom", "On the personal settings card, K3 turns LOOK. Teal is the website's own: white paper, ink, one teal. Ink is white paper and greys, with nothing coloured. Sand is a warm paper with a brown. The whole screen changes at once (the tabs, the page, the status line), the contrast of every look is tested, and the choice is saved."),
        ("ARP", "left", "Held on the personal settings card: LOOK goes back to teal, with the other four settings back as they came."),
    ]),
]

# the pages in the order a person meets them (the guide and the user guide both use it)
GROUPS = [
    ("Everywhere", ["everywhere-pages", "everywhere-sound"]),
    ("Make a set", ["make-control", "make-correction", "make-gathering", "make-ordering", "label"]),
    ("Look at the rings", ["map", "keys", "tone", "scope", "waterfall", "orbit"]),
    ("Collect and play", ["exhibition", "tracks", "lanes"]),
    ("Shape the sound", ["voice", "lfo", "touch", "sculpt", "hands", "arp", "steps", "shape", "keep"]),
    ("Effects and settings", ["fx", "global", "global-settings", "global-natural", "looks", "help"]),
]

# the chips each card draws: K1 to K4, SEL, ENV in that order (N: none); where a page draws a different last chip for a view, a source pattern follows
TONE_ENV = "(ui_tone_view == 5u || ui_tone_view == 6u) ? GL_FREEZE : ui_tone_view == 1u ? GL_STOP : GL_ASONE"
HINT_SRC_ENV = {"tone": TONE_ENV, "scope": TONE_ENV, "waterfall": TONE_ENV, "orbit": TONE_ENV}
CHIP_CARDS = {"make-control", "make-correction", "make-gathering", "make-ordering", "map", "keys", "tone", "scope", "waterfall", "orbit", "exhibition",
              "tracks", "lanes", "voice", "lfo", "touch", "sculpt", "hands", "arp", "steps", "shape", "keep", "fx", "global", "global-settings", "global-natural"}
CHIP_ORDER = ("K1", "K2", "K3", "K4", "SEL", "ENV")


def chips_of(card):
    slug, rows = card[0], card[5]
    got = {c: g for c, g, _ in rows if c in CHIP_ORDER}
    return [got.get(c) for c in CHIP_ORDER]


def glyph_word(g):
    return WORD.get(g, g)


def markdown():
    L = []
    L.append("# The FM-1 panel, page by page\n")
    L.append("Every button, knob and key, on every page, as the SET-MAKER firmware 4.1.0 does it. Each card is the page's screen as the device")
    L.append("draws it, and beside it each control with the symbol its chip carries on that screen. The chips are checked against the screens'")
    L.append("code (`python3 tools/gen_buttons.py --check`); the sentences come from reading `firmware/src/dinghy.c`, and none of it has been")
    L.append("run on an FM-1 yet. Made by `tools/gen_buttons.py`; do not edit this file by hand.\n")
    L.append("A tap of HOME, EDIT, SEQ, GLO and (on TONE, PITCH MAP and KEYBOARD) SEL acts when the button is let go, because held, each means")
    L.append("something else. At power-on the screen shows a start-up page (the bell, the name and the version, with a bar of eight segments) for 1.8 seconds, or until any touch. Held means 0.7 seconds. The pitch rule holds on every page but one: a key never transposes or bends a ring. (The exception is the free mode, which you switch on yourself on VOICE; the set, MAKE and the exhibition stay as they are.) TOUCH and SCULPT change how loud a ring is and how bright it sounds, never its pitch. The one")
    L.append("control inside a set that retunes a ring is the Correction cut (SEL on MAKE: Correction), which is that way's whole point, and the page shows it in cents.\n")
    L.append("The symbols are the ones in the help's third card, and in `tools/gen_glyphs.py --sheet`.\n")
    for c in CARDS:
        slug, title, tg, screen, lit, rows = c[0], c[1], c[2], c[3], c[4], c[5]
        extra = c[6] if len(c) > 6 else None
        L.append("## %s\n" % title)
        L.append("![%s: the screen, and what each control does](fm1-buttons/%s.png)\n" % (title, slug))
        L.append("| Control | Symbol | What it does |")
        L.append("| --- | --- | --- |")
        for ctrl, g, text in rows:
            L.append("| %s | %s | %s |" % (ctrl, glyph_word(g) if g else "", text))
        L.append("")
        if lit:
            L.append("Lights: %s\n" % lit)
        if extra:
            L.append("Lights: %s\n" % extra)
    return "\n".join(L) + "\n"


def sources():
    t = ""
    for f in ("setui.h", "settools.h"):
        t += (ROOT / "firmware" / "src" / f).read_text()
    return t


def check():
    ok = True
    src = sources()
    for c in CARDS:
        slug = c[0]
        if slug not in CHIP_CARDS:
            continue
        ch = chips_of(c)
        names = ["GL_" + (x.upper() if x else "N") for x in ch]
        if slug in HINT_SRC_ENV:
            names[5] = HINT_SRC_ENV[slug]
        call = "ui_hint(" + ", ".join(names) + ")"
        if call not in src:
            print("gen_buttons: card %s: the chips %s are not drawn by any ui_hint() in firmware/src" % (slug, call))
            ok = False
    for c in CARDS:
        for _, g, _ in c[5]:
            if g and g not in gen_glyphs.NAMES:
                print("gen_buttons: card %s names a symbol that does not exist: %s" % (c[0], g))
                ok = False
    if not MD.exists() or MD.read_text() != markdown():
        print("gen_buttons: docs/FM1-BUTTONS.md is not what tools/gen_buttons.py makes: run it")
        ok = False
    if ok:
        print("gen_buttons: %d cards, every chip is drawn by the screens' code, the guide matches" % len(CARDS))
    return ok


# ---- the pictures
INK, TEAL, MID, OFF, BAR, PLATE = (21, 21, 21), (58, 112, 113), (82, 81, 78), (118, 116, 110), (230, 230, 228), (244, 244, 242)


def cards():
    from PIL import Image, ImageDraw, ImageFont
    out, _ = gen_glyphs.build()
    G = {n: r for n, r in zip(gen_glyphs.NAMES, out)}

    def font(name, size):
        for p in ("/usr/share/fonts/opentype/inter/%s.otf" % name, "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"):
            if Path(p).exists():
                return ImageFont.truetype(p, size)
        return ImageFont.load_default()

    fb, fr, fs = font("Inter-Bold", 30), font("Inter-Regular", 19), font("Inter-Regular", 16)
    fm = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", 17)

    def glyph(d, name, x, y, s, col):
        r = G[name]
        for j in range(16):
            for i in range(16):
                if r[j] >> (15 - i) & 1:
                    d.rectangle([x + i * s, y + j * s, x + i * s + s - 1, y + j * s + s - 1], fill=col)

    def wrap(text, fnt, width):                 # by measuring, so no line runs past the card
        out, cur = [], ""
        for w in text.split():
            t = (cur + " " + w).strip()
            if cur and fnt.getlength(t) > width:
                out.append(cur)
                cur = w
            else:
                cur = t
        return out + ([cur] if cur else [])

    CARDS_DIR.mkdir(parents=True, exist_ok=True)
    for c in CARDS:
        slug, title, tg, screen, lit, rows = c[0], c[1], c[2], c[3], c[4], c[5]
        extra = c[6] if len(c) > 6 else None
        pics = sorted(UI.glob("ui-*-%s.png" % screen))
        if not pics:
            sys.exit("gen_buttons: no screen named %s in build/ui: run python3 tests/setui_check.py first" % screen)
        scr = Image.open(pics[0]).convert("RGB")
        W, X0 = 1120, 540
        # the height of the rows
        lines = [wrap(t, fr, W - 24 - (X0 + 176)) for _, _, t in rows]
        rh = [max(46, 14 + 25 * len(l)) for l in lines]
        note = wrap("Lights: " + ((lit or "") + (" " + extra if extra else "")).strip(), fs, W - 24 - X0) if (lit or extra) else []
        H = max(70 + 480 + 24, 70 + sum(rh) + (22 * len(note) + 20 if note else 0) + 24)
        im = Image.new("RGB", (W, H), (255, 255, 255))
        d = ImageDraw.Draw(im)
        glyph(d, tg, 24, 12, 3, TEAL)
        d.text((84, 18), title, font=fb, fill=INK)
        im.paste(scr, (24, 70))
        d.rectangle([23, 69, 24 + 480, 70 + 480], outline=BAR)
        y = 70
        for (ctrl, g, _), l, h in zip(rows, lines, rh):
            w = d.textlength(ctrl, font=fm) + 22
            d.rounded_rectangle([X0, y + 6, X0 + max(78, w), y + 34], radius=6, outline=TEAL, width=2, fill=PLATE)
            d.text((X0 + 11, y + 10), ctrl, font=fm, fill=INK)
            if g:
                glyph(d, g, X0 + 128, y + 4, 2, TEAL)
            for i, ln in enumerate(l):
                d.text((X0 + 176, y + 8 + 25 * i), ln, font=fr, fill=INK)
            y += h
            d.line([X0, y - 3, W - 24, y - 3], fill=BAR)
        for i, ln in enumerate(note):
            d.text((X0, y + 10 + 22 * i), ln, font=fs, fill=MID)
        im.save(CARDS_DIR / (slug + ".png"))
    print("gen_buttons: %d cards -> %s" % (len(CARDS), CARDS_DIR))


if __name__ == "__main__":
    if "--check" in sys.argv:
        sys.exit(0 if check() else 1)
    MD.write_text(markdown())
    print("wrote %s" % MD)
    cards()
