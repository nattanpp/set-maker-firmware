# SET-MAKER for the FM-1

The whole of [Set-maker](https://www.set-maker.eu/) on an M-VAVE FM-1: you make a set of bell rings by one of four
ways, read what it leaves out, hear it on the keys, collect four sets in an exhibition, play the four together (and what
they left out) as the tracks of a multitrack, send a set to the site and back as a code, leave it playing on its own in a
room, shape the sound with four effects, an envelope, a filter and two LFOs, play it free of the set (VOICE), play it with touch: a strike that feels
the hand and drawbars that change a ringing bell (TOUCH and SCULPT), with the hands: keys that stay down, chords and a glide (HANDS), and with a pulse: an
arpeggio and a sixteen-step sequencer that play the set on the clock (ARP, STEPS and SHAPE). The site is the demo. This firmware is the instrument.

It is a fork of [Dinghy](https://github.com/zvenson/dinghy) (GPL-3.0): the update path, the USB rescue, MIDI, USB audio,
the panel and the screen driver are Dinghy's. The app on top (`firmware/src/dinghy.c` and the headers it includes) is new.

## The idea, as the instrument carries it

**A set is what it leaves out.** Of the 200 rings in the pool (60 measured on the Lurie Carillon, 140 synthetic), a set
keeps some and leaves the rest. Pitch is the given: in a set a ring is never transposed and a key never bends it (the free mode, which you switch on yourself on
VOICE, is the one place that does). What you work is
the tone, and what you choose is where the boundary falls. The four ways draw it differently:

| Way | The boundary is drawn by | Keeps (as it starts) |
| --- | --- | --- |
| Control | a target pitch and a tolerance in cents | 12 rings |
| Correction | the same, and the rings outside it are cut (retuned toward the target) rather than dropped | 40 rings, 34 of them cut |
| Gathering | sixteen chips: origin, register, length, overtones, section | 60 rings |
| Ordering | a ladder: order, scale, origin, register, ring length, duplicates, gap | 200 rings in order |

Everything on the screen is derived from the set you made, never typed in: the counts, the spread in cents, the seven
lines of the label (Quotes, Fixed, Risked, Given, Chosen, Pays, Remainder), and what the set leaves out at three scales
(the rings, the sources the pool was drawn from, the bowls a maker made).

## The panel

| Control | What it does |
| --- | --- |
| Keys | Play the members of the current list, lowest to highest, 27 to a bank. Key 1 from the left is the bank's first member. In the set mode a key never transposes. In the free mode (VOICE) the 27 keys are semitones of one ring. |
| OCT- / OCT+ | The previous or next bank of keys (a set of 200 rings is 8 banks). Both together: back to the first bank. In the free mode they are the octave instead (seven of them), and both together are the middle one. On GLOBAL they are the screen's sleep instead (shorter, longer). |
| PRESETS | The way: Control, Correction, Gathering, Ordering. Going back to a way keeps what you made there. |
| HOME | MAKE: the page of the way. Press it again for the PITCH MAP, and again for the KEYBOARD (see The tools). It acts when it is let go. Held, with SELECT turned: the page picker (see Symbols, and what is hidden). |
| SAVE | LABEL: the set's label, field by field. |
| EDIT | TONE: one ring's tone. Press it again to turn through the ring's pictures: BOWL, FADE, SPECTRUM, SAND, SCOPE (the wave and the tuner), WATERFALL (the spectrum over four seconds), ORBIT (a pitch wheel), then the bars again. Held for 0.7 s: the scope at once (held again, back to the bars). |
| SEQ | EXHIBITION: the four collected sets. Press it again for TRACKS: the four and the rings they left out as a multitrack, and again for LANES: the loops side by side. Held for 0.7 s: the lanes at once (held again, back to the exhibition). |
| GLO | GLOBAL: MIDI channel, sync, tempo, click, VIBE LINK, exhibition mode (ENV), the page it opens on (START, SELECT) and when the screen sleeps (SLEEP, OCT- and OCT+). Again: back to MAKE. It acts when it is let go. Held for 0.7 s: the standby (see Start-up and standby). |
| LFO | VOICE (see The voice): the envelope, the filter, the free mode. Again: the LFO page. Again: TOUCH. Again: SCULPT (see Touch and sculpt). Again: HANDS (see Hands). Again: back to where you were (ARP, STEPS and SHAPE are on the held ARP button). It acts when it is let go. Held for 0.7 s: HELP, four cards, SELECT or ALGORITHM turns them: the panel, the hidden chords, the symbols, about (held again: back to MAKE). |
| ARP | Tap: hear what the set left out (the keys play the left-out rings instead); tap again to go back. On the ARP page it turns the arpeggio on or off; on the STEPS page it throws the dice. It acts when it is let go. Held for 0.7 s: the ARP page; held again: STEPS; held again: SHAPE; held again: back to where you were (see Rhythm). |
| REC | Collect the current set into the exhibition's slot for its way. On GLOBAL it is tap tempo. |
| PLAY | Play the set (again to stop). On GLOBAL it starts and stops the transport. On EXHIBITION it plays all four together. On TRACKS it starts and stops the loops (and the transport with them). |
| ENV | Play the set as one (all rings at once). On EXHIBITION it edits the selected way's collected set in the workshop. On TRACKS and LANES it solos the track. On the SCOPE and the WATERFALL it freezes the picture (again, to let it run; its light is on while frozen). On GLOBAL it switches exhibition mode on or off. |
| FX | A short press opens the FX page (again to go back to where you were). **Held for 0.7 s it resets the page you are on**, as FX did before: Control to its default target, Correction clears its cuts, Gathering and Ordering to their defaults; on TONE the tone; on EXHIBITION it clears the slot; on TRACKS the levels, mutes and solos; on FX every effect off. |
| SEL | Per page: Correction cuts all (a tap; held 0.7 s it takes every cut back), Gathering toggles the chip under the cursor, Ordering flips the direction, TONE, PITCH MAP and SCOPE strike the ring under the cursor, KEYBOARD strikes what the key under the cursor reaches, EXHIBITION plays that slot's set, TRACKS and LANES mute the track, FX bypasses every effect, GLOBAL cycles VIBE LINK. On TONE, PITCH MAP, KEYBOARD and Correction it acts when it is let go, because held it means something else (see Symbols, and what is hidden). |

On the MAKE pages SELECT moves (the target to the next ring's pitch in Control and Correction, the cursor in Gathering
and Ordering), ALGORITHM changes the value under it (the target in cents, an Ordering row), KNOB 1 is the tolerance
(Control 0 to 300 cents, Correction 5 to 200, Ordering the duplicate width), KNOB 2 the range (Correction, 40 to 400
cents) or the gap (Ordering), KNOB 3 the brightness (see K3 and the level). On TONE: SELECT the ring, KNOB 1 partials heard (1 to 8), KNOB 2 the decay
(x0.25 to x4), KNOB 3 the brightness, KNOB 4 the damp. These work in every view. On LABEL: SELECT picks the item (11), ALGORITHM scrolls it. On
EXHIBITION: SELECT the way, ALGORITHM or KNOB 1 the listening mode: play concert, all as one, layered, in sequence, in
dialogue. The gate on that page counts the sets made ("n of 4"); the modes that need all four say so until they are.

Settings (the four ways' state, the collected sets, the tone, the tracks, the effects, the MIDI settings) are saved to
flash two seconds after a change, when nothing is sounding and the loops and the transport are stopped.

## Tracks

The four collected sets are four tracks, one each (Control, Correction, Gathering, Ordering), played together the way the
lines of a multitrack are, and from 2.6 there is a fifth: **the rings none of them kept**. Collect the ways you want (REC on
each), press SEQ for the exhibition and SEQ again for TRACKS. A track sounds when its way is collected, it has rings, its
level is above 0, it is not muted, and, if any track is soloed, one that has rings is among them (a solo on an empty track
silences nothing).

**The left-out track.** Every ring that none of the collected sets kept, lowest to highest, played as it was measured: no
Correction cut is applied to them, because nothing kept them to cut. It exists once at least one way is collected, it has its
own level, mute and solo and its own lane, and the keys and the loops play it like the others (on tracks, one key strikes
one ring of it as well). It is empty when the collected sets between them keep all 200 rings, as Ordering does as it starts
(200 of 200 kept); thin Ordering (steps 8, 12, 20 or 40) or collect it with a filter and the track fills. It is counted
in the "together again in n steps" of the lanes, which can read 99999 or more with five lengths; mute it to leave it out.

| Control on TRACKS | What it does |
| --- | --- |
| SELECT | The track under the cursor (five). |
| ALGORITHM or KNOB 1 | Its level, 0 to 8, about 3 dB a step (6 as it starts, so that four together are no louder than one). |
| SEL / ENV | Mute / solo the track. |
| KNOB 2 | The loops' step: a sixteenth, an eighth, a quarter of the clock. |
| KNOB 4 | What the keys play: the working set (as before), or every track that sounds. |
| PLAY | Start and stop the loops. |
| held FX | Levels back to 6, nothing muted or soloed. |

**Played from the keys** (KNOB 4 on tracks, MIDI in the same): one key strikes the matching ring of every track that
sounds, each at its own level. Key 1 of a bank is member 1 of each track's set, lowest to highest, so a short track falls
silent past its last ring while the longer ones carry on, and the banks run to the longest track that sounds (200 rings:
8 banks). A key held keeps its own rings, so changing the bank, a mute or the mode under a held key still lets it go.

**Played as loops**: each track steps through its own set, lowest to highest, one ring a step, and round again. The steps
follow the clock (our tempo or a MIDI master's; GLOBAL has the tempo and the sync), so the loops start the transport if it is
stopped and wait for it if it is stopped from GLOBAL. The sets are of 12, 40, 60 and 200 rings (and the fifth, whatever they left out), so the tracks drift against one
another and are together again only after their common multiple: 600 steps, 75 seconds at an eighth note and 120 BPM for the
default sets. A ring is struck and left to ring out. A loop sounds each ring's first four partials, so that four tracks fit the voices
(24) and the partial budget (64), five of them too (the tracks' tests run 96 steps of five tracks inside 17 voices); the keys sound as many as TONE says. PLAY on any other page stops the loops, and a plan
(PLAY on MAKE, the listening modes) stops them too: the two do not play together.

## The tools

Four more pages show the set, and the panel's lights follow the sound. They add no buttons: every one of the FM-1's fourteen
buttons already had a job, so each tool sits behind "press again" on a button that already steps through views (HOME, SEQ
and EDIT, the way EDIT already turns through a ring's pictures). Every number on them is worked out from the set, the
voices or the sound itself; none is typed in.

| Page | How to reach it | What it shows | Controls |
| --- | --- | --- | --- |
| PITCH MAP | HOME on MAKE | Every ring of the way on one pitch scale, C4 to C7, as columns of dots: teal for a ring in the set, ink for one sounding now, grey for one left out. In Control and Correction the tolerance band is tinted behind them. The ring under the cursor is boxed; below the scale are the octaves and the bank's keys as ticks. Lines: its name and pitch, its nearest note and how many cents off (and "in tolerance" or "outside"), the bank's range. | SELECT a ring, ALGORITHM ten rings, SEL strikes it. |
| KEYBOARD | HOME again | The 27 keys drawn as a keyboard: white with a teal dot, the key has a ring; grey, it has none; teal, its ring sounds now. A fan of lines runs from each key down to the pitch of its ring, with the whole pool, the set and the bank on a strip below. With the keys on tracks (KNOB 4) a key shows its four rings, one a track. | SELECT a key, ALGORITHM nine keys, SEL strikes what the key reaches. |
| LANES | SEQ on TRACKS | The five tracks as five lanes: name, M and S flags, "head of n", the contour of the track's set (one column a ring, height by pitch, the part already played in teal) and, while looping, a playhead. Lines: "together again in n steps" (or "all together now"), the length of the cycle in minutes and seconds at the tempo. | SEL mute, ENV solo, SEQ back to the exhibition; levels, step and keys as on TRACKS. |
| SCOPE and TUNER | EDIT, the sixth view | 20 ms of the output as a wave, taken from the audio itself (a rising zero crossing holds it still; with none it runs free on the newest samples), with its peak in dB under full scale. Under it a gauge: the loudest sounding ring (or the cursor's, when nothing sounds) against its nearest note, plus or minus 50 cents; in Control and Correction against the way's target, plus or minus 100 cents, with the tolerance tinted and "in tolerance" or "outside". Gathering and Ordering have no target, so the nearest note is the mark. | SEL strikes the ring; the keys play. |

**The lights.** A key's light is dim when the key has a ring (on tracks, in any of the four tracks) and full while a ring
it reaches sounds: held, ringing out, or struck by a loop or the exhibition. Before 2.4 it was full when the key had a ring
and off while held. SEL and ENV, which had no light, now show a state of the page: on TONE, PITCH MAP and KEYBOARD, SEL is
lit while the ring under the cursor (or the key's ring) sounds; on TRACKS and LANES SEL is lit when the selected track is
muted and ENV when it is soloed; on the exhibition both are lit when the selected way is made; on FX SEL is lit while the effects are
bypassed; otherwise ENV is lit while "all as one" plays. HOME is lit on MAKE, PITCH MAP and KEYBOARD, SEQ on the
exhibition, TRACKS and LANES. The SMK-37's keys have no dim layer (they are lit only while their ring sounds); its pads show
all three levels.

**The beat.** With a ring pinned, the pitch map and the keyboard say, besides the interval, the beat between the ring under the
cursor and the pinned one: how many times a second the two rings' nearest loud partials wobble against each other, in Hz to a
tenth (a symbol of a swelling wave and "16.2"). It is worked out from the two rings' own partials, as they sound (a Correction
cut included): of each ring the partials at least an eighth as loud as its loudest, the pair of them that is loudest together
and within 20 Hz of each other. When there is no such pair the symbol is drawn grey with no number, because there is nothing to
hear. It uses integers only (a 64-bit multiply and a shift, no division); `tests/beat_test.c` compares it with a floating-point
calculation for 120,000 ordered pairs of rings at three cut ratios (the worst difference is 0.0010 Hz, 148,270 checks).

The tuner's pitch is the voice's own (a Correction cut moves it, so the tuner reads the pitch that sounds, not the ring's
catalogue pitch). The scope averages four samples into one (11,025 Hz stored, 46 ms deep), so a partial above about 5.5 kHz
is weakened or folded down in the trace; the peak and the tuner do not depend on it. The tools cost 1.3 KB of RAM (the
scope's store, 1 KB, is the largest) and, on a computer's compiler at its small setting, about 16 KB of code.

## The voice

**From 2.7 the keys can be played.** Two new pages, VOICE and LFO (the LFO button, tapped), change how a key sounds, and
a free mode lets the keys leave the set. None of it touches how a set is made, what the label says, or what the exhibition
plays: a set, MAKE, the tracks, the loops, the plans and the exhibition keep the pitch rule and the bell's own envelope
unless the setting is one you chose (the envelope and the filter are on the keys and everything that sounds; the free mode
and the pitch LFO are on the keys only).

**VOICE** has eight rows (SELECT moves, ALGORITHM changes the row under the cursor):

| Row | What it does |
| --- | --- |
| Mode | SET (as before: a key plays the set's ring as measured; nothing bends it) or FREE: the keys are the 27 semitones of **one** ring, chosen on the next row; the pitch wheel (and the SMK-37's) bends it by 2, 7 or 12 semitones, the number on the row; OCT- and OCT+ are octaves. The key C4 (the eighth from the left) plays the ring as measured. The mode is also on SEL. |
| Ring | The ring the free mode plays, the 200 in pitch order, shown as its pitch and number. (It starts on the ring nearest middle C.) |
| Attack | 0, 6, 25, 60, 150, 400 ms, 1 s, 2.5 s: how long a key takes to come up. At 0 it is struck as the bell always was. |
| Sustain | 0 to 8. At 0 the ring decays as it was measured. At 8 a held key does not decay at all (an organ). In between, the decay of a held key is slowed by that fraction (4 rings twice as long). Letting go always releases. ENV toggles 0 and 8. |
| Release | Off, 80 ms, 0.2, 0.5, 1.2, 2.5, 5, 10 s: how long a let-go key takes to fall by 60 dB. Off is what the firmware did before: with damping off the ring rings on; with damping on it is damped in 0.2 s. A release set beats the damping. |
| Filter | Off, low-pass, band-pass, high-pass: a resonant two-pole filter (12 dB an octave) on everything that sounds. |
| Cutoff | 32 steps from 100 Hz to 16 kHz (the same grid as the effects' boundary). |
| Resonance | 0 to 7. At 7 the filter rings at the cutoff; it stays stable at every setting. |

The knobs are K1 attack, K2 release, K3 cutoff, K4 resonance (the cutoff here is the same one the brightness knob turns on most other pages; see K3 and the level). FX held puts the whole voice back to the set mode, no envelope, no filter.

**LFO** has two low-frequency oscillators, four rows each: rate, depth, shape and destination. The rate is 0.05 to 20 Hz in
eleven steps, or on the beat (a bar, 2 beats, 1, a half, a quarter) at the tempo of the transport, so a rate on the beat follows
the clock; depth is 0 to 8; the shape is a sine, a triangle, a square, a falling saw, or steps (a new random level each cycle); the
destination is nowhere, the level (a tremolo, up to silence at full depth), the cutoff (at full depth, 16 of its 32 steps each way, about three and a half octaves; the filter has to be on to hear it) or, in the free mode only, the pitch (a vibrato of up to a semitone) or, from 2.8, the sweep (see Touch and sculpt). The knobs are K1 and K2 the first
LFO's rate and depth, K3 and K4 the second's; SEL steps the destination of the LFO under the cursor, ENV its shape. FX held puts both
back to no depth. The LFO button's light stays on while an LFO is going somewhere.

**What the mode changes in the pitch rule.** The set mode is the rule as before. The free mode exists because a player asked for an
instrument and not a set: it plays one ring as semitones of an equal temperament (a ring is not tuned, only transposed), and the
pitch LFO and the wheel bend it. It is a mode you switch on, it is shown on every page's status row (the free-mode symbol and the
octave stand where the bank was), the keys glow while they are held in it, and the sets, the label and the exhibition never use it.

**How it is done.** The envelope is in the ring voice (`ringsynth.h`): an attack ramp, a release loss per block and a sustain scale
on the decay, all tables of integers, and a bend that multiplies every partial's step (partials pushed above the Nyquist limit fall
silent). The filter and the LFOs are `setvoice.h`: integers only (a state-variable filter in the trapezoidal form, 64-bit multiplies,
no division), the gain and the cutoff ramped across each 256-sample block, and the filter's state kept in range so that no setting
can blow it up. The state is 20 bytes of the saved settings; **the saved settings are reset once** (version 7).

## Touch and sculpt

**From 2.8 the screen is an instrument, and a held key is a gesture.** Two more pages, TOUCH and SCULPT (the LFO button, tapped:
VOICE, LFO, TOUCH, SCULPT, then back to where you were), and a fifth destination for each LFO, the sweep. All of it is on top of
the set. With the settings as they start the sound is bit for bit what 2.7 made (the engine was run beside 2.7's source over 1,500
blocks of struck, held and let-go rings, with a hash of every sample: identical; that comparison was a one-off, it is not in the
test folder), and the pitch rule is untouched: a ring's own pitch partial is never retuned, whatever is set.

**What the keys can and cannot feel.** The FM-1's own keys are switches. They carry no velocity and no pressure, and the firmware
strikes them at 100; a real velocity comes only from MIDI and the SMK-37's keys. So the touch is built from what a hand can do on a
switch: how fast it plays, how long it holds, and which knob it turns while a ring sounds.

**TOUCH** has four rows, 0 to 7 (SELECT moves, ALGORITHM changes the row under the cursor; the knobs are the four rows):

| Row | What it does |
| --- | --- |
| Dynamics | The speed of playing becomes the strike's velocity, on the FM-1's own keys only. The gap since the last key went down (30, 60, 100, 160, 250, 400, 650, 1000 ms) gives a velocity of 127, 122, 115, 108, 100, 90, 80, 70: a roll is struck hard, a pause softly. The row narrows that toward 100 (at 4 the range is 83 to 115). At 0 every key is struck at 100, as before. |
| Hardness | How much a soft strike darkens the ring. At each strike every partial is held back by (127 minus the velocity) times the hardness times the partial's place by pitch (the lowest none, the highest the most). At velocity 127 nothing is taken off, whatever the hardness; at hardness 7 and velocity 70 the highest partial loses about two fifths of its level. Pitch is not touched. |
| Bloom | How slowly a held key opens. The ring's own pitch comes at once and the other partials follow one after another, each a step later than the one before: 17 ms a step at 1, 1.4 s at 7, each rising over about twice a step. A partial does not begin to decay until it has begun, and the voice does not end until every partial has rung out. |
| Life | How much each strike differs from the last: every partial's level moves by up to 4.2 dB (a factor of 0.67 to 1.48), its decay by up to 24 percent, and every partial but the ring's own pitch is tuned by up to 4 cents (at 7). The same ring struck twice is not the same strike. |

The keys, and only the keys, get these four; the loops, the tracks and the exhibition play the rings as they always did. SEL is the
STRUCK preset (dynamics 4, hardness 4, bloom off, life 3), ENV the BOWED one (dynamics 0, hardness 0, bloom 5, life 2, and on VOICE
an attack of 3 and the sustain at its top). FX held puts the four back to 0. K3 is the bloom here, not the brightness. Under the rows a
strip shows the last strike's velocity and eight bars, one for each partial slot, as they sound now across every voice.

**SCULPT** has eight drawbars, one for each partial slot of a ring: the first is the ring's own pitch, the others follow in the
order the ring's data lists them, roughly the strongest first. A drawbar is 0 to 10: 0 mutes, 1 to 10 are minus 30, 21, 15, 11, 8, 5
and 3 dB, 0 dB (8, the ring as measured), plus 3 and plus 6 dB. It acts on **everything that sounds**, and at once: a bell that is
ringing changes as the bar moves, gliding a quarter of the way to the new level each 5.8 ms block, so a turned knob does not click.
Only loudness moves. Three macros work on the eight together:

| Macro | What it does |
| --- | --- |
| Slope (K1, minus 8 to 8) | Tilts the ring: a partial is moved by slope times its slot over 4 dB, so up to 14 dB at the eighth. Negative darkens, positive brightens (a lift is held at plus 6 dB). |
| The light (K2, K3, K4) | A spotlight that stands somewhere along the partials (K2, in quarter slots, from the first to the eighth), lifts the partials inside it and lowers the others by the same amount (K3, depth 0 to 7, up to 10 dB), and is one to four partials wide either side (K4). The window is a triangle: full lift at its centre, full cut at its edge. |
| The sweep | An LFO sent to SWEEP (the destination after the pitch) moves the light along the partials, up to eight slots either way, in the set mode as well as the free one. A slow triangle at some depth makes the sound walk up and down its own overtones. |

SEL mutes the drawbar under the cursor, or brings it back; ENV leaves that one alone, or brings them all back. FX held puts the
drawbars, the slope and the light back, and keeps TOUCH's four. The eight bars on the screen are the same live levels as the strip on
TOUCH, so the bars dance with what you play.

**How it is done.** `settouch.h` holds the settings (16 bytes of the saved ones: **the saved settings are reset once**, version 8),
a table of decibels to gains, and, once a block, the eight target gains for the sweep as it stands. The ring voice (`ringsynth.h`)
takes a strike's hardness, bloom and life as three small numbers with the event, applies the hardness and the life when the voice
starts, and counts its own hold in blocks for the bloom. Each partial's gain in a block is its envelope times its bloom times the
drawbar; when all three are neutral the multiplies are skipped, which is why the old sound is exact, and a muted partial skips its
sine loop altogether, so muting costs nothing. The screen's levels are taken from the same gains. Integers only: no float, no
64-bit division (the chip rules still pass), and the state is 428 bytes of RAM more than at 2.7.

## K3 and the level

**From 2.9 KNOB 3 is never the volume.** Until 2.8 it was a software level on most pages (and the FM-1's own MASTER knob is the
volume), which made KNOB 3 do the same thing as MASTER almost everywhere. Now:

- On every page where K3 has no job of its own (MAKE in each way, TONE, EXHIBITION, TRACKS, LANES, the pitch map, the keyboard, LABEL)
  it is the **brightness**: the filter's cutoff, the same one VOICE's K3 turns. With the filter off, turning K3 down switches the
  low-pass on from fully open and closes it; turning it up does nothing until then. The VOICE page remains the place to choose the
  filter's type and resonance. K3 keeps its own job on FX (the echo), VOICE (the cutoff), LFO (the second LFO's rate), TOUCH (the
  bloom), SCULPT (the light's depth), HANDS (the glide), ARP (the range), STEPS (the gate) and GLOBAL (the tempo).
- **From 3.0 every turn answers on the screen:** a notice says BRIGHTNESS and the percent (100 when the filter is fully open, where turning
  up changes nothing). The panel's MASTER is a separate encoder and is still the volume.
- The software **level** (0 to 11, 8 the sound as it is, 11 about 1.9 times) is on GLOBAL: ALGORITHM turns it, and a bar beside the click
  shows it. It is the only place. TONE's held FX no longer touches it.
- The saved settings are reset once (version 9), as at each version that changed them.

## Hands

**From 2.9 a key can do more than strike.** One more page, HANDS (the LFO button, tapped: VOICE, LFO, TOUCH, SCULPT, HANDS, then back to
where you were), with four rows. SELECT chooses the row and ALGORITHM changes it; the knobs are K1 hold, K2 chord, K3 glide, K4 keys; SEL
turns hold on and off, ENV lets every kept note go, PLAY plays the set, held FX puts hold, chord and glide back to off and the keys back to WHOLE.

| Row | What it does |
| --- | --- |
| Hold | Off, or latch. With latch on, a key let go keeps ringing, and the next press of the same key lets it go (and strikes nothing). The kept notes stay lit on the keys and are counted on the page. It works for the FM-1's keys and for MIDI notes alike. With VOICE's sustain at its top a kept ring never dies: a drone. Turning hold off, or ENV, lets everything go. |
| Chord | 0 to 7: one key sounds more rings, a little softer than its own (13/16 of the velocity). **In the set mode** they are the rings next to it in the set's own list: the key's ring, then the one above it (+1), two above (+2), and so on (+1 +2, +2 +4, +1 +2 +3, +2 +4 +6, +3 +6): each one **exactly as measured**, with its Correction cut if it has one, so a chord never moves a ring's pitch. A member past the top of the list is left out. **In the free mode**, where pitch moves, they are semitones above the key: off, a fifth (+7), an octave (+12), major (+4 +7), minor (+3 +7), suspended (+5 +7), major seventh (+4 +7 +11), minor seventh (+3 +7 +10). A key's chord stops with it, however the setting changed meanwhile. The picture on the page shows where the rings sit above the key. Not with the keys on the tracks. |
| Glide | 0 to 7, in the free mode only: a key slides to its pitch from the note before it, if that was struck in the last two and a half seconds, closing a half (1) down to a 128th (7) of the gap each 5.8 ms block, so about a thirtieth of a second to about two seconds, evenly in pitch (the gap is a ratio). A chord's voices all slide from the same place. In the set mode a ring's pitch is given: there is no glide, whatever the row says, and the row is shown dimmed. |
| Keys | SET or WHOLE (the default). SET: the keys play the set under its own first keys and the rest stay silent, as before 3.0. WHOLE: every key past the set's end plays the set again from its start (with a set of 12, the 13th key plays the first ring again, and so on round), each ring exactly as measured, so the whole piano plays and no ring is ever moved. A track's keys, the key lights and chords follow the same rule. |

How it is done: a glide is two numbers on the strike (a speed and the semitones it starts away), read when the voice starts; the voice keeps
the gap as a ratio and closes it a little each block, and ends exactly on the ring's pitch. A voice with no glide runs exactly as it did:
the engine of 2.8 and of 2.9 were run beside each other over 1,500 blocks of random strikes with every 2.8 option in use, and gave the same
samples. The hold is a bit per note; a chord's added rings keep their tags per note (384 bytes) so that letting the key go stops all of them.

## Rhythm

**From 3.0 the set can play itself on the clock.** Two more pages, ARP and STEPS (and from 3.3 a third, SHAPE, and from 3.4 KEEP), sit under the voice's tab. Hold the ARP button for 0.7 s to
open ARP, hold it again for STEPS, again for SHAPE (3.3), again for KEEP (3.4), again to go back to where you were; the page picker has them all too. A rhythm uses the one
clock (the tempo and the sync are on GLOBAL), and it never moves a ring's pitch in the set mode: a note it plays is a ring of the set's own list,
exactly as measured. In the free mode (VOICE) a note is a semitone of the one ring you chose. Off is the default, and the mode is always off
when the FM-1 starts, so a saved set never wakes up playing.

**ARP, the arpeggio.** The keys you hold are the notes it walks. SELECT chooses a row (mode, pattern, rate, range, gate, swing) and ALGORITHM
changes it; K1 is the pattern, K2 the rate, K3 the range, K4 the gate; SEL steps the swing; ENV turns hold on (the arpeggio keeps playing when
you let go; the next keys replace it); the ARP button, tapped on this page, turns it on or off; held FX puts the five back. The first key held starts the clock
if it is stopped, and the clock stops again when the arpeggio does (a clock you started yourself, or loops that are playing, are left alone).

| Row | What it does |
| --- | --- |
| Mode | Off, ARP or STEPS. |
| Pattern | Up, down, up and down, as played (the order you struck them), random. |
| Rate | A quarter, an eighth, an eighth triplet, a sixteenth, a sixteenth triplet, a thirty-second, of the clock. |
| Range | 1 to 4. In the set mode each step up the range is two places further up the set's own list; in the free mode it is an octave. Past the list's end it plays the set again from its start when the whole keyboard is on (HANDS, Keys). |
| Gate | How long a note rings: 1/8 to 8/8 of its step, or open (0), where the ring rings out by its own envelope. |
| Swing | Straight (0) to 4: the off-beat steps come later, by up to a third of a step. |

**STEPS, the step sequencer.** Sixteen steps. Each is a rest or a note, with a place (0 to 24: how many rings up the set's list, or semitones in the
free mode, from the base) and an accent (louder: velocity 127 against 90). SELECT moves the cursor along the steps; ALGORITHM sets the
step's place; K1 is the pattern's length (1 to 16), K2 the rate, K3 the gate, K4 the swing; SEL accents the step, ENV makes it a rest or a note; the ARP button
throws the dice (a new pattern of the same length: about three steps in four sound, the first always, an accent now and then, the places drawn from a pentatonic spread); PLAY runs or stops it (running it starts the clock if it is stopped); held FX puts the pattern
back to its default. The base is the lowest key you hold (the first key of the bank if none): a held key moves the whole pattern. REC turns
WRITE on or off: while it is on, each key you strike writes the step under the cursor (its place in the bank) and the cursor moves on, so
a pattern is played in. The screen shows the sixteen steps as bars, the pale column following the step that sounds, and says in words how it is played.

How it is done (`setrhythm.h`, `setrhythm_run.h`, `dinghy.c`): the clock's tick, which runs in the audio interrupt, only decides *which* notes
begin on this tick, from the pattern and the clock (integers, no division by a variable) and puts them in a queue of sixteen; the main loop sounds them
through the same call a key uses (`rs_post`), so a rhythm note is a voice like any other, with its own tag (the ring's, or the semitone's, so a re-struck ring stops
its own earlier note first). A note's gate is a count of ticks, after which the loop lets it go. Stopping the clock, the panic keys (F3 and G5 together) and
a new set load all release every rhythm note and turn the mode off. With VOICE's sustain at its top and the gate open, a rhythm note rings until the
mode turns off, as a key held does; that is the envelope, not a fault. While the keys are on tracks (TRACKS' key setting) the rhythm stands aside.

**SHAPE, the third rhythm page (3.3).** Hold the ARP button once more and STEPS gives way to SHAPE (held again: back to where you were; the page picker has it
after STEPS). It does not add notes: it changes which of STEPS' steps sound and how. It works on the steps as STEPS has them, so the pattern, its length, the rate,
the gate and the swing are still drawn on STEPS, and SHAPE is the pattern's mood. ARP has none of this; it is for STEPS only.

| Control | What it does |
| --- | --- |
| K1, hits | A Euclidean rhythm: this many hits spread as evenly as they can go over the pattern's length (3 in 8 is x..x..x.; 5 in 8 is x.x.xx.x), 0 is off. While it is on, the Euclidean hits decide which steps sound, in place of the rests drawn on STEPS (the places and accents stay as drawn; hits 0 gives the drawn pattern back). |
| K2, spin | Turns the Euclidean ring round, 0 to 15 places. |
| K3, roll | How many strikes a rolling step makes: 2, 3 or 4. The strikes are even parts of the step (a half, a third or a quarter of it, swing included); the first is the step's own, the later ones are struck at three quarters of its velocity, and each is the same ring struck again, so the ring makes way for its earlier strike as it would for a key struck twice. The gate is the same fraction of each strike's own, shorter length. A step with fewer clock ticks than strikes (a thirty-second has three) makes as many strikes as it has ticks. |
| K4, accent every | An accent on every 2nd to 9th step (off). It counts on its own, steps since the clock started, so against a pattern of another length it drifts: the accent walks round the notes. |
| SELECT | The step under the cursor (16), as on STEPS. |
| ALGORITHM | That step's chance: always, 3 in 4, half, 1 in 4. Turned up it sounds more often. The dice is thrown once for a step, and a rolling step's strikes all follow it (all or none). |
| SEL | That step rolls, or not. Its light is on while it does. |
| ENV (light only) | Lit while the step under the cursor does not sound now: a drawn rest, or a step with no Euclidean hit. It has no job on this page. |
| PLAY, ARP tap, held FX | Run or stop the pattern; the dice (a new pattern, as on STEPS); hits, spin, rolls, accent and every chance back to nothing. |

The screen draws the pattern as it plays: a bar for each step that sounds (as tall as its place), a dot for each that does not, three ticks under a step that rolls, four
small pips under every step for its chance, the cursor underlined and the running step in the pale column, then the step's chance and roll in words, then
hits over length, spin, roll strikes and the accent's step. **How it is done:** the logic is `rx_t` in `setrhythm.h` (24 bytes: a chance and a roll flag for each step, hits, spin,
roll, every), integers only; the clock's tick asks `rh_roll_events` for the strikes and let-gos of a step (the same events as before for one strike), and the loop
sounds them through the one call. The chance dice is the loop's own and is thrown on the step's first strike. The 24 bytes are appended to the settings (the settings were 1,284 bytes and are 1,308); settings saved by 3.0 to 3.2.2
are read as they are (their length is accepted) and the SHAPE bytes start as nothing, and a saved start page keeps its page (FX, GLOBAL and HELP moved one place on in the picker).

**KEEP, the fourth rhythm page (3.4).** Hold the ARP button once more after SHAPE (held again: back to where you were; the page picker has it last, the twentieth
place, so a start page saved by an older release keeps its page). KEEP does not make notes of its own: it keeps the keys as you play them, loops them and plays them
again. A **take** is each key (or MIDI note) down and up as it was played: which note, how hard, and when, in milliseconds from the first key. It is one loop of up to
65.5 seconds and 4,090 events (an event is four bytes). What the loop plays is whatever the FM-1 is now: the set, the free mode, the tracks, a chord, HOLD, the arpeggio,
and the notes go out over MIDI as the keys do. The loop keeps its own time in milliseconds and is **not locked to the clock**: a pattern on STEPS and a loop of another length
drift against each other. It plays whatever page you are on; only the controls below are on KEEP.

| Control | What it does |
| --- | --- |
| REC | With nothing kept: it waits for the first key (REC blinks), the take begins with that key, and the second press ends it: the loop is as long as the take took (a quarter of a second at the least) and plays at once. Pressed while it loops: more notes go into it where you play them (REC lit); pressed again: back to the loop. A stopped take: REC plays it and takes more. A key still down when a pass ends ends there. |
| PLAY | Stops the loop (what it holds is let go), or starts it again from the top. Lit while it plays. |
| ARP tap | Undo: the last pass of notes you added goes. One level; the take before it stays. |
| FX held | The take is forgotten. |
| SELECT | The slot, one of eight. A filled box holds a take, the framed one is chosen. |
| SEL | Loads the chosen slot as the take, stopped (SEL lit while the slot holds one). A take not kept yet asks you to press again. |
| ENV | Keeps the take in the chosen slot (ENV lit while the take has not been kept). A slot that holds a take asks you to press again. The save waits until nothing sounds and the clock is stopped, because the flash erases for about a third of a second and the sound would drop. |
| K1 | The level the loop plays at: a tenth to the whole of the velocity you played. The take does not change. |

A key you hold when the loop would strike the same note is yours: the loop leaves it alone. The panic (the lowest and the highest key together) and the standby stop the loop and keep the take.
The screen draws the take as a row of dots (each where a note was struck, as high as its pitch, the last pass of notes in teal) and a thin line for where the loop is. **How it is done:**
`firmware/src/setkeep.h` is the logic and has no platform in it (the main loop gives it the time and the notes, `tests/keep_test.c` does the same with a clock of its own): events
kept in time order (an overdub is put where it falls, the pass marked so Undo can take it out), a loop that fires what is due from the clock in milliseconds, and the
slots. The notes are taken at the one place every note passes (`MIDI_NOTE` in `dinghy.c`, so the sustain pedal is kept as played) and the loop calls `play` and `stop`
itself, so what it plays is never taken again. A slot is a whole flash slot of the platform (16,372 bytes, the take padded with zeros: one write, the header last, so a
cut save stays invalid and a damaged slot is refused on loading); the two buffers (a take and a slot being read) are in the pool, not in RAM, and the settings did not
grow. Each slot is read once, one a pass, when the page opens, to show what it holds. **On the site** the slots live in the page's memory and are lost when the page is reloaded.

## The waterfall, the orbit and the FM-1 in a browser

**From 3.1.0 EDIT has two more pictures,** both of what sounds now (`firmware/src/setlive.h`; the bars, the bowl, the fade, the spectrum, the sand
and the scope are as before). **WATERFALL** is the spectrum's own bars (8 octaves from 100 Hz, level over 66 dB) laid down one row every 50 ms and
scrolling away: 80 rows, four seconds, the newest at the top. A struck ring is a line that thins as its partials die and a chord is several lines
side by side. ENV freezes it (and lights ENV); leaving the picture for more than 0.4 s starts it again, so the rows never show a time that was not
watched. **ORBIT** is a pitch wheel: one orbit for every octave from C2 (the highest outside), and round the orbit the pitch class in 96 steps, eight to the
semitone, C at the top with C, D, E, F, G, A and B written at the edge. Each sounding partial is a dot where its pitch falls, two to four
pixels, larger and darker the louder it is (the spectrum's -78 to -12 dB), and a dot fades for about a second after the partial is gone. A ring
whose partials are not on the notes of the scale scatters between the labels, which is how an inharmonic bell looks. Under the wheel: the rings
sounding and the partials sounding. The two pictures read the voices' own partial data, as the spectrum and the sand do, with integers only; their
buffers (about 10 KB) are in the pool, so RAM grows by about 20 bytes. The site does not draw these two.

**The bowl page, a pool and its bowls (3.2.1; water in 3.5; one pool in 3.6),** in `firmware/src/setbowl.h`: the second picture of EDIT is a pool of water, seen from
above, 224 by 116 pixels across the page, and **it moves only when a ring sounds**. Every ring that sounds puts its bowl in the pool and pushes the one body of water,
so the ripples of the rings cross and meet. A frame is one call from the main loop (every 50 ms): time moves on, the bowls come and go, the water takes its steps, and
the pool is drawn into one canvas with its bowls over it and blitted once; the SIZE, time and partials of the ring under the cursor are drawn under it with the page.
**At rest nothing moves:** the pool is one flat colour and has no bowl (a test counts the pixels over 2.5 s: none change).

*The bowls.* `mo_strike` records the time in `bw_struck[ring]` for every ring (in the pool of memory). Each frame `bw_track` looks at the rings struck since the last frame:
each gets a bowl (eight at most; when more are struck the one that came first gives its place), drawn by `bw_bowl` from the same `vz_bowl_make` as the site's bowl,
scaled to 14 to 32 pixels of half width, standing on a ledge along the lower edge of the pool. A bowl grows over 300 ms, stands beside the others **in the order the
rings were struck** (the row is centred; its places move by 3/8 of the way to their new ones a frame, so the others make room and close up), and while its ring sounds
its rim wobbles, its water rocks and a drop or two are thrown up. The strength is 1 at the strike and falls as a square over the ring's decay time (`bw_decay_ms`:
DECAY's setting, 0.6 s to 12 s), so **when the ring has died away the bowl shrinks out of the pool: only the rings that sound are shown**. If the bowls would be wider
than 212 pixels they are all scaled down together. A page drawn after a while away (more than 0.4 s without a frame) makes the bowls again from what sounds, whole,
with the water still.

*The water.* Two 112 by 58 `int16` height fields (26 KB in the pool of memory) step the wave equation with integers every 25 ms (up to three steps a frame, so a slow
frame does not slow the water): each place becomes 3/8 of the sum of its four neighbours plus half of itself, less what it was the step before (a wave speed squared of
3/8, under the 1/2 at which the finest ripples would never die), minus a little damping. The walls give the waves back. A strike drops a splash above its bowl, as strong as the strike, with a smaller one
to each side; while the ring sounds two places above the bowl are pushed up and down, each at the rate of one of its partials (1.2 to 3.2 Hz by pitch and by the partial's
ratio), as strong as the ring still rings and 2/(n+1) of that when n rings sound, so many rings do not fill the pool. The damping follows the longest decay among the
rings that sound (`204800 / T`, 24 to 400 in 4096ths). While a ring sounds, what is lost to rounding is given back at random (the small ripples live); once all are
silent it is rounded away from zero, so the water always comes to rest, and when nothing sounds and the biggest height is under 14 the simulation stops and the fields
are cleared (a test: after the ring dies away, the water is flat again and the pixels equal the page at rest). Each place is shaded from its height and its slope
(`128 + h/64 - 3/8 of the slope`, from deep teal through the paper tone to light); the pool is pre-filled with the flat colour and only the places that are not flat
are drawn. A place that was written to on a wall would stay there (walls are not stepped): the driven places are kept off them. The canvas of the screen strips
(`CV_MAX`) is 240 by 112 since 3.6 (it was 240 by 80): the pool is 224 by 116, 26 KB of the pool of memory more, which has 200 KB to spare.
Checks: `tests/setui_test.c` (rest, one strike: its bowl comes, every quarter of the pool moves, the bowl leaves and the water stops and is flat again; a second strike moves
it again; a chord of three is three bowls side by side inside the pool; three rings one after another stand in the order struck; a short ring's bowl leaves while a long
one stays and moves to the middle; twelve rings at once are eight bowls inside the pool and all gone later; the page drawn again keeps its bowls) and `tests/web_test.mjs`.
**Not checked:** the time a frame takes on the chip (about 6,700 places stepped up to three times and the pool drawn every 50 ms while a ring sounds, nothing at rest),
and how it looks and feels on the FM-1's own screen.

**The decay picture, alive (3.5),** in `firmware/src/setui.h` (`ui_fade_live`, `ui_fade_cols`): the third picture of EDIT is still the site's picture (`vz_fade_make`,
`vz_fade_px`, drawn once with the page). When the ring shown is struck, a cursor runs along its time axis at real time (the axis is the decay time shown under it): what the cursor has passed is
dimmed to a third, and on each partial's row a head three pixels wide sits at the cursor, as bright as that partial still rings there (at least a third of full, so
every row shows it). Only the columns that changed are drawn each 50 ms, in a canvas as wide as the change, so it costs little; struck again, the cursor starts over;
when the time is up (or the ring was never struck) the plain picture is drawn once. Checks: `tests/setui_test.c` (the picture at rest, struck, 1.5 s later, and plain
again after the time: 0 pixels differ). The site's bowl studio does not move: `tests/viz_parity.py` still compares the still pictures only, and `setviz.h` is
unchanged.

**The bowl page in 3.7 (the tide),** in `firmware/src/setbowl.h`, `setui.h` and `dinghy.c`:
- *Presence is loudness.* A bowl's strength `bw_level` is the real level of its ring (`rs_ring_level`, the voice's own loudness, summed over the voices that sound it), 256 at
  the strike and 0 when the ring is `BW_FADE_DB` (40 dB) down; it leaves when it reaches 0 and not before (a timer never decides). Several voices of one ring are one bowl.
  `bw_rebuild` makes the bowls again from what really sounds, in the order the rings were struck, after a page has been away.
- *Bigger bowls:* half width 26 to 52 pixels, depth 20 to 46, scaled down together when they would be wider than the pool (`BW_FIT`).
- *The water follows the pitch.* `bw_retune` gives each slot a pitch number `pq` (the ring's pitch on a 0 to 255 scale, 55 Hz to 7 kHz, moved by a free-mode ratio) and the rates of its pushes `fq[]`
  from it (0.7 Hz at 55 Hz to 5.7 Hz at 7 kHz): about 2.3 Hz for the lowest ring to 4.9 Hz for the highest (the test counts 4 crests along the pool for the lowest ring and 12 for the highest), so a low note gives few broad crests and a high one many small; the splash's width follows the pitch too.
- *The other pictures answer every ring:* the decay picture draws a band for each ring that sounds (`ui_fade_bands`), the bars draw a thin bar for each partial of every ring over
  the ring under the cursor's (`ui_bars_strip`), and the status bar shows a chip x2 to x9 when a key strikes more than one bell (`kb_bells()`: a HANDS chord or the TRACKS
  "keys on all tracks" switch, which is no longer saved: `set_load` clears it).
- *A frame-time guard* (`bw_guard`, `bw_due`): the cost of the last frames (smoothed, in ms) decides how many wave steps a frame may take (3, then 1) and whether every other
  frame is drawn; over 22 ms it takes a step away, over 35 ms two, over 60 ms it also draws every other frame, and under 14 ms it gives them back; a late frame never catches up.
- *CLEAR:* ENV on the bowl picture (chip STOP) calls `all_off()` and `bw_clear()`: every ring is silenced, the bowls and their strike times are gone, the water stills; the
  next key brings its bowl again. On the scope and the waterfall ENV is still the freeze, on the other pictures it is "play the set as one".
- *The personal settings,* a second card of GLOBAL (ARP turns to the next of three cards; `ui_gl2`, `ui_gpool`, `pl_turn`), for the whole instrument: STAY (K1: short 30 dB, auto 40, long 60, hold until cleared; the bowls follow the ring's real level through it, and `bw_stay_ms` scales the time of the bars picture by 3/4, 1, 3/2, 3/2; the decay picture keeps the ring's real time),
  WAVES (K2: calm, normal, strong, wild, `PL_WV` 2, 4, 6, 8 quarters: the water's splash and pushes, and the gain of the sand's shaking in `sd_step`), LOOK (K3: teal, ink, sand: `UI_LOOK[4][16]` in setui.h holds twelve colours per look and the eleven `C_*` names read the current row, so every page, the header, the status line, the tabs and the bowls are in the look; the standby screen stays black; the contrast of each is tested), NOTICE (K4: how long `ui_msg` stays, `msg_ms()`, 1.8 s or 3.6 s).
  They are one byte, `set.pool` (the old pad: 0 is the defaults, so a 3.6 blob reads fine; bit 7 and LOOK 3 are cleared by
  `set_check`), saved as the others are. A new look redraws the header and the status line as well as the page (`ui_head()` and `status_drawn`); the web test checks the status line.
  ARP held for 0.7 s on this card (`ar_long` with `ui_gl2` on GLOBAL) puts the byte back to 0, redraws the whole screen and says SETTINGS RESET; on the first card the same hold still opens the ARP page. The card's title row says "ARP HELD: RESET".
- *NATURAL (4.0),* GLOBAL's third card, K1: off, light or full. `rs_nat` is a level, 0 the ring exactly as measured (sample for sample), 1 light, 2 full (the default, and what 3.8 and 3.9 always did).
  The tables `RS_NAT_LIFE_BY`, `RS_NAT_HARD_BY` and `RS_NAT_JIT_BY` (life 0, 2, 3; hardness 0, 2, 4; the whole strike's loudness chance 0, 10, 20 of `rs_rand`), `TS_NAT_DYN_BY` in settouch.h (the speed of the hand: dynamics 0, 2, 3, so light plays 92 to 107 and full 88 to 111) and two
  halvings at light (the shimmer's depth, the tick's amplitude) make light about half of full; nothing moves a ring's pitch at any level. It is two bits of `set.made` (bits 4 and 5, which were free): stored 0 is full, 1 light, 2 off, so a blob
  from before 4.0 reads full as it always did and nothing in the saved layout moved (`NAT_LEVEL()`, `nat_apply()`, `nat_turn()`; `set_check` clears a stored 3). ARP held on the second or the third card puts all five personal settings back (NATURAL full). On TOUCH a row at 0 reads AUTO at light and full and OFF when NATURAL is off.
- *Back to basic (4.0),* FX held on GLOBAL's first card (`app_basic()`; the title says "FX HELD: BASIC"): the four ways' own settings and the way (Control), what is heard, the voice, TOUCH and SCULPT, HANDS, the arpeggio, the steps and the shape, the effects and the tracks go back to a new instrument's, at once, with the sound and the clock stopped, and a notice says BACK TO BASIC.
  It keeps the sets collected in the exhibition (`made` and the slots), the keep slots and the instrument's own: MIDI channel, tempo, sync, click, link, level, exhibition mode, start page, sleep, the personal settings and NATURAL. Nothing asks and nothing undoes it.
- *Original bells (4.1),* FX held on GLOBAL's third card (`app_original_bells()`; the title says "FX HELD: ORIGINAL BELLS"): NATURAL off (`nat_turn(-2)`), what is heard, the decay and the damping, the envelope, the filter and the LFOs of VOICE, TOUCH and SCULPT, and the effects go back to a new instrument's, and a notice says ORIGINAL BELLS: the ring exactly as measured.
  It keeps what is played and made: the free mode's ring and octave (and the mode), the sets, the way, HANDS, the arpeggio, the steps, the shape, the tracks and the instrument's own settings. Nothing asks and nothing undoes it.
- *HELP (4.0)* opens on what each control of the page you came from does (LFO held, or the page picker): `tools/helptext.py` has, for 24 pages (a way, a GLOBAL card and the tracks each count), every control on a plate and in one or two lines what it does, in the few characters the
  tiny type has; `tools/gen_helptext.py` makes `firmware/gen/helptext_data.h` (one block of characters and tables of offsets, no pointers, so it stays in flash) and with `--check` fails when a line cannot be drawn or does not fit, when a screen is taller than its room, or when the controls of a page are
  not the ones its button card lists. A page with many controls takes two or three screens; SELECT or ALGORITHM turns through them and then the four picture cards (`ui_help_for`, `ui_help_id()`, `ui_help_this()`). Turning a card now wipes the page first, so the cards no longer leave each other's pixels behind.
- *The panel in the browser (4.0)* (`web/fm1emu.js`, and what the web build tells it; nothing changes on the chip): the computer's keys go by their place on the keyboard (`KeyboardEvent.code`; the home row plays the ten white keys from F3, the row above the black keys between them, Shift an octave up), so a French (AZERTY) and an English keyboard play the same keys; a click on the screen
  (under `-DDINGHY_WEB` `ui_rowbg` notes where each row of a page is and `ui_gchoice` where each option chip of GLOBAL is and which knob or button chooses it: `fm1_rows_n`, `fm1_row_y`, `fm1_row_h`, `fm1_row_cur`, `fm1_tap_kind`, `fm1_chips_n`, `fm1_chip_*`; the module turns a click on a row into SELECT turns and, on the row under the cursor, ALGORITHM turns, a click on a chip into that chip's own turns or presses, and a click on HELP's two halves into SELECT);
  option `fit: "screen"` (the panel as large as the window allows) and `lang: "fr"` (the panel's own words in French). The real FM-1 has no touch screen. Details: `web/README.md`.
Checks: `tests/setui_test.c` (370 screens, among them every help screen, with the controls of each page opening on its own words, and again in the ink and sand looks: the lifetimes of STAY, the splash height by WAVES, the contrast of every look, the notice time, CLEAR, the second card, the guard, the water by pitch, every
ring answers), `tests/setapp_test.c` (the byte's ranges and `pl_turn`), `tests/sand_test.c` (WAVES shakes the sand more), `tests/web_test.mjs` (ENV clears, the card, a new look on the whole screen, saved and read again, HOLD keeps a bowl for 30 s, the notice; 4.0: the rows and chips a click can reach), `tests/emu_keys_test.mjs` (a real Chrome: the keys by place, clicks on rows, chips and HELP, the fit, French).
RAM: no change in `.bss` (89,664 bytes in the chip-rules build); the code grew by about 2 KB; the web build is about 340 KB (limit 448 KiB). **Not checked:** the time a frame takes on the chip.

**The exhibition's bowls (3.2.2; the pool in 3.6),** in `firmware/src/setbowl.h`: in the exhibition (`ui_exh`, set while the piece's page is shown) the bowl picture is
the same pool, and each ring the piece strikes puts its bowl in it while it sounds; the title and the numbers under the pool follow the ring struck last (`bw_lring`, set
in `mo_strike`; `bw_exh_set` is each ring of the plan once, in pitch order, in the pool of memory), moving at most every 1.2 s; the page is drawn again when it
moves, so the title says the ring. (3.2.2 to 3.5 had a row of small bowls here, the set around the cursor; 3.6 removes it.) The counter of the other pictures is unchanged. **The start page and the sleep (3.2.2)** are `set.start` (a place in the
page picker's list) and `set.sleep` (a place in `SET_SLEEP_S`: never, 1, 2, 5, 10, 30 minutes), in two spare bytes of the settings; the sleep is the standby
that GLO held gives, entered by `sleep_due` after that long without a touch (`sl_last`: any key, button, knob or MIDI message, or anything playing or
sounding or the exhibition), and a touch wakes it as GLO's standby is woken.

**Motion (3.2.0),** in `firmware/src/setmotion.h`, the main loop and the two pictures above. All of it is small and slow, and every step is one call
that returns at once. **The ripple:** the strikes are read from the voices' event queue (`rs_q`), so a key, a track, the arp and MIDI show the same; a
struck ring starts a spot of teal on the rule under the tab bar (rows 21 to 23 of the screen) at the ring's place on the pitch strip
(`chart_x`), which runs out both ways and fades in 0.9 s; four at once at most. **The wipe:** when the page (or the TONE view) to be drawn is not the
one drawn last, the page area (rows 24 to 221, never the tab bar or the status line) is rubbed out from the left in six steps of 22 ms, 40 columns a
step, with a teal edge in front; the first page after the start-up and a page drawn again do not wipe. **The bell:** every 50 ms during the
start-up a 240 by 72 strip is drawn again with three rings (one every 450 ms, each living 1.35 s) round the bell. **The shutter:** the standby
steps every 40 ms: eight steps of 14 rows from the top and the bottom with a teal edge, a thin line, then the standby page and the backlight
off; a touch at any step wakes it. **The waterfall** scales each row's level by its age (256 for the newest to about 148) and marks a struck row
with a tick of five pixels at each edge; **the orbit** draws an arm (one step of 96 every 125 ms, with a three-step trail) and a ripple of up to
sixteen pixels round a struck ring's first partial. RAM grows by about 116 bytes (the ripples' and the wipe's state), the pool by 80 (the marks).

**The FM-1 in a browser.** `tools/build_web.py` compiles the app's own main loop (`firmware/src/dinghy.c`, a few `DINGHY_WEB` lines make `app_main` a
function that does one pass per call; the chip build is textually unchanged) with `clang --target=wasm32` to a freestanding WebAssembly module of about 280 KB
(95 KB gzipped, no imports, no libc). `firmware/web/host_web.c` plays the part of the board: the 240 x 240 screen, 27 keys, 14 buttons and 7
knobs, their lights, a store for the settings, a MIDI queue and the sound, rendered in blocks of 256 frames at 44,100 Hz as the fake clock advances one millisecond a
step. `web/fm1emu.js` is the page's side, one ES module with no dependency: `mountFM1(element, options)` draws a panel (three looks: paper,
graphite, night; the keys and buttons light as the real ones do; the body glows with the level), plays the sound through an AudioWorklet, takes the
mouse, touch, the arrow keys, the computer's keys as a piano and a MIDI keyboard, and keeps the settings in the browser. The release workflow's
`emulator` job builds and tests it (`tests/web_test.mjs`, 84 checks on the real main loop) and, on a tag, publishes `fm1-<version>.wasm` and
`fm1emu-<version>.js` to the branch `emulator`, where a page can load them from a CDN that mirrors GitHub. The panel is a drawing of what the
FM-1 has, with schematic places for its controls: it is not a photograph of the unit.

## Start-up and standby

**From 3.0.1 the FM-1 has an on screen and an off screen.** At power-on it shows the start-up page for 1.8 seconds: the bell, SET-MAKER, the
firmware's version, and a bar of eight segments that fills. Any touch (a key, a button, a knob, a MIDI message) ends it at once and acts as
usual. Then the page you left is drawn.

The FM-1 cannot tell when it is switched off, so the off screen is one you call: **hold GLO for 0.7 s** and it goes to **standby**. Every
sound, loop, rhythm and the clock stop (what rings fades out as it does on the panic keys), every button and key light goes out, the screen
turns dark, and on the FM-1 the backlight is switched off too (the SMK-37's backlight has no switch, so its screen shows a faint STANDBY).
A change you made is saved first, once the sound has faded, so switching the FM-1 off from the standby loses nothing. **Any new touch wakes
it, and only wakes it**: a key, a button, a knob turned, or a MIDI note or controller (the clock does not). A button that was still held
when it went to standby does not wake it when it is let go. GLO's tap, which opens GLOBAL, now acts when it is let go (as FX, LFO and ARP do).
The standby is not saved: a new power-on always starts as usual.

## Symbols, and what is hidden

**The screen speaks in symbols.** From 2.5 every page of the FM-1 is drawn as pictures and numbers; a value is a symbol
and a figure, and a word appears only where a symbol would be ambiguous (the way's name, the ring's name, "Omni"). Units
stay (Hz, ms, dB, cents, %, BPM). The set has 112 symbols of 16 by 16 pixels, drawn with the same plain shapes as the site's
marks (`tools/gen_glyphs.py` is their one source and writes `firmware/gen/glyph_data.h`; `python3 tools/gen_glyphs.py --sheet
out.png` draws them all) and a tiny 3 by 5 type for ratios and button names. Every page has the same frame: a row of eight
tabs (MAKE and the pitch map and keyboard, LABEL, TONE, the exhibition and tracks and lanes, VOICE with LFO, TOUCH, SCULPT, HANDS, ARP, STEPS and SHAPE, FX, GLOBAL, HELP), the page's
own symbol and name, what it counts at the right, and a status row (the bank n of m, the MIDI channel, whether a loop is
playing, and the audio's load). Above the status row six small chips show what K1 to K4, SEL and ENV do on this page, each
a symbol; a chip is left out when the page has nothing there. A notice is two words at most and a tick.

The LABEL page is the exception: it is the text of the set's label, word for word as the site writes it, so it stays text
(the exhibition keeps its title and summary as text for the same reason).

**What is hidden.** Nothing here needs a new button; each is a chord, a long press, or two keys, and none moves a pitch.

| Do | What happens |
| --- | --- |
| Hold HOME, turn SELECT | The page picker: all twenty pages as icons, SELECT walks them, letting go of HOME goes to the one lit. |
| Hold SEL, press a key | The cursor goes to that key's ring (on TONE, PITCH MAP and KEYBOARD). The key sounds as well. |
| Hold SEL for 0.7 s | Pins the ring under the cursor (again, lets it go). The pitch map and the keyboard bracket the cursor's ring to the pinned one and say the interval as a ratio when there is a simple one (3:2, 5:4, an octave and a fifth), else in cents, and the beat between the two in Hz; the scope's tuner measures against the pinned ring, plus or minus 10 cents. The pin is not saved. |
| OCT- and OCT+ together | Back to the first bank (in the free mode, to the middle octave). |
| The lowest and the highest key together (F3 and G5) | Silence: every ring, loop and the transport stop. |
| Hold EDIT or SEQ for 0.7 s | The scope, or the lanes, at once; held again, back to the bars or the exhibition. |
| Hold LFO for 0.7 s | The help cards; held again, back to MAKE. |
| ENV on the scope or the waterfall | Freezes the picture to read it, and lights ENV; leaving the page lets it run again. |
| FX held | Resets the page, as before. |

Because HOME, EDIT, SEQ and (on the pages that strike a ring) SEL can now be held for something else, a plain press of them
acts when the button is let go instead of when it goes down. That is a few tens of milliseconds later; the keys, the knobs
and every other button act at once. The chords are in `firmware/src/setchord.h`, pure logic with no hardware in it, and
`tests/chord_test.c` drives it with made-up passes (1,250 checks, including that a plain tap still does what it did, that a
long press fires once and its release does nothing, that a key held before SEL does not pick, and that the intervals name
3:2 at 702 cents and no ratio at 250).

## Set codes

A set code is one way's settings as a few bytes, the same on the FM-1 and on the site, so a set made on one can be made on
the other: the rings are the same on both, and what Set-maker makes is decided by the settings alone. It carries a target,
a tolerance, a range and the cuts (Correction), the chips (Gathering), the order rows (Ordering). It carries no pitch of
its own and never moves a ring. What a code does not name stays as it was on the other side: the FM-1's other three ways,
and the site's sources, sets, places, kinds and excluded rings.

The bytes: a version (1), the way, the way's settings (10 to 88 bytes in all: Control 10, Gathering 9, Ordering 16,
Correction 13 and three bits a ring up to the last one that is cut), and a CRC-16 of the rest. As text it is "SM1-" and the
bytes in base32, five letters to a group (for Control at 1866.4 Hz and 25 cents: `SM1-AEAAA-HD2UA-ABT3O-G`); case, spaces
and dashes do not matter. A letter changed, a length that is wrong, a number out of range, a version that is not 1: refused,
and nothing changes (200,000 runs of noise through the reader: none accepted).

Over USB MIDI the FM-1 speaks a few system messages (`F0 7D 'S' 'M' cmd ... F7`, seven bits to the byte): HELLO (is there a
set-code FM-1, and the longest code it takes), GET (the working way's code) and PUT (a code in). A PUT makes that way the
working way, with the bank back at the first, saves the settings as it does for any change, and says "Code in" for two
seconds; a GET says "Code out". Any other system message goes where it did (the updater). The C is `firmware/src/setcode.h`
(the format) and `kit_setcode.h` (the messages, in the main loop). Its twin for the site is `docs/setcode/setcode.ts`, with
the text form, the messages, and the two conversions between the site's settings objects and the FM-1's (what does not fit,
such as a tolerance of 400 cents in Control, becomes the nearest the FM-1 takes and is said in a note).
On the site it is a "Set code" section on each Make page: Copy, Paste a code, and, in Chrome or Edge, Send to and Get from the FM-1.

## Exhibition mode

Left alone, the FM-1 plays the collected sets by itself. GLOBAL has the switch (ENV; off as it starts; it is saved with the
other settings). When it is on, and nothing has touched the FM-1 for a minute (no key, button or knob, no MIDI message other
than the clock, no set code, and the VIBE link's panel not in use), it plays what is collected in the exhibition's own
listening modes, one piece after another, on the bowl picture of TONE (the pool, with a bowl in it for each ring the piece strikes) in the first piece and every odd one, and on the sand in the even ones, with the notice "Exhibition". The first piece is in the mode
chosen on the EXHIBITION page; the next ones turn through all five (concert, all as one, layered, in sequence, in dialogue),
with six seconds of silence between them. It works with one, two, three or all four ways collected (the concert and the others
make a piece from whatever is there; with nothing collected it never begins).

**The first touch stops it.** Any key, button, knob, MIDI message or set code ends the piece (what rings fades out on its own),
gives the page back that you were on (and the TONE view), and says "Stopped". That touch only wakes the FM-1: a button or a knob
turned then does nothing else, so a press meant for something does not start a different piece; a key still sounds, and the
next touch acts as it always does. It never begins over something you started: a set you play, the loops, the transport
running, or a note still ringing holds the minute back, the same as a touch does. It never writes to flash. The clock of it is
`firmware/src/setdemo.h` (no hardware in it); `tests/demo_test.c` has 46 checks: the minute to the millisecond, the touch,
the silence between pieces, the five modes in turn, what holds it back, the switch, the clock's turn at 2^32 ms (49 days),
a simulated day of random touches, set plays, loops and switch changes against the rules (170 pieces began; none early,
none over something else), and that the exhibition's plans can be made from each of the 15 ways a few sets can be
collected in each of the five modes (75 plans, the longest 29.9 s).

## Every button, page by page

`docs/FM1-BUTTONS.md` says what every button, knob and key does on every page, with the page's screen and, beside each control,
the symbol its chip carries there (30 cards, as pictures in `docs/fm1-buttons/`). `docs/USER-GUIDE.md` is the same pages inside a user guide for the whole firmware (install, the first minute, the tasks people do most, the settings, standby and saving, trouble, words); `tools/gen_userguide.py` makes it from the same tables. It is made by `tools/gen_buttons.py` and not
edited by hand. Its chips are checked against the screens' code: `--check` finds the six chips of each card (K1 to K4, SEL, ENV)
in a `ui_hint(...)` call in `setui.h` or `settools.h`, and finds every symbol it names in `tools/gen_glyphs.py`. The sentences
are not checked by a machine: they come from reading `dinghy.c`, and none of it has been run on an FM-1. A tap of HOME, EDIT,
SEQ and, on TONE, PITCH MAP and KEYBOARD, SEL acts when it is let go, because held, each means something else. The pitch rule
holds on every page: a key never transposes or bends a ring, and the one control that retunes a ring is the Correction cut,
which is that way's whole point.

## FX

Four effects, on the FX page (a short press of FX). Pitch is given, so none of them moves a pitch: there is no chorus, no
vibrato, no pitch shift. They work on what a ring leaves out or leaves behind.

| Effect | What it does | Settings |
| --- | --- | --- |
| BOUNDARY | A filter that leaves out everything above, or below, a pitch. Two poles, 12 dB an octave, 6 dB down at the pitch itself. The way's boundary, heard. | Off, leaves out above, leaves out below; the pitch in 32 steps from 100 Hz to 16 kHz (KNOB 1). |
| DRIVE | Pushes the sound into the soft ceiling the device always had, then brings the level back. It adds harmonics of the same pitches. | 0 to 7 (KNOB 2); 0 is the sound as it was. |
| ECHO | What a ring leaves behind: it comes back after a number of sixteenth notes at the tempo, each repeat softer and a little darker. | Mix 0 to 8 (KNOB 3), time 1 to 4 sixteenths, repeats 0 to 8. The line holds 371 ms, so at 120 BPM the times are 125, 250 and then 371 ms twice; the page shows the milliseconds it really is. |
| ROOM | A small room around the rings: four combs and two allpass filters. | Mix 0 to 8 (KNOB 4), size 0 to 8. |

SELECT picks a setting and ALGORITHM changes it; the four knobs are the four effects' main amounts. SEL bypasses all four (the
sound is then exactly what it was), and held FX switches them all off. The chain is boundary, drive, the soft ceiling, then
echo and room added. Echo and room run at 22.05 kHz, so they are a little dark above 11 kHz, which suits bells. With every
effect off the sound is sample for sample what it was before FX existed (`tests/setfx_test.c` checks that). KNOB 3 is the echo here, not the
brightness; on every other page where it has no job of its own it is the brightness.

## The screens for the website

`docs/fm1-screens/` holds six PNGs of the FM-1's own screen (480 by 480: Make, Label, Bowl, Exhibition, Tracks, FX; redrawn for 2.5 in symbols), drawn by
`tests/setui_check.py` from the same code that runs on the device, with all four sets made as they start. The screens
follow the website's look: white paper, ink text (#151515), teal (#4c8b8c) for what is kept and what sounds, grey for what
is left out, the pitch field as stacked dots with dotted octave lines, and a "Set-maker" wordmark at the top. Teal text and
chips use a deeper teal (#3a7071) because the site's teal is 3.9 to 1 on white, too weak for small text. The FM-1 has one
bitmap font in one weight and one width, so the headings are drawn twice, one pixel apart, to read as semibold, and the
text is folded to sentence case when it is drawn (the panel's words, such as SEL and FX, stay in capitals). It is not Inter
Tight or IBM Plex Mono. The system screens that the template draws (update, recovery, crash) stay black. They carry no
version and no CPU figure, because neither has been measured on an FM-1. `docs/FM1-BUTTONS.md` (with its pictures in
`docs/fm1-buttons/`) says what every control does on every screen.

## Pictures

Press EDIT on the TONE page, and again, to see the ring you are on in four ways, once more for the sand, once more for the scope and tuner, and twice more for the waterfall and the orbit. The first four pictures are drawn on the
site, and the two draw them with the same method: a picture is a make function (a ring to a few integers) and a px function (the colour
of one pixel), in integer maths only. `firmware/src/setviz.h` is the FM-1's, `tools/ringviz.js` the site's.

| View | What it draws | Where the numbers come from |
| --- | --- | --- |
| TONE | The partials as bars on a frequency axis (as before). | The ring's partials. |
| BOWL | A pool of water that is still until a ring is struck, with a bowl in it for each ring that sounds (3.6): the bowls stand in the order struck and leave when their ring has died away; the ripples of all the rings cross. | Each bowl's width by the plate rule (one over the square root of the pitch) against the 200 rings, its depth from the decay time against the 200; the water is simulated (see The bowl page). |
| FADE | The partials fading over the ring's own decay time, one row each, lowest at the bottom; a cursor runs along it when the ring is struck (3.5). | Each partial's level every few blocks, 0 to -60 dB under the strongest. KNOB 2 (the decay scale) changes how fast each row dims. |
| SPECTRUM | What sounds now, live, 20 times a second, with a peak that falls. | The voices' own partials (`rs_v`), 8 octaves from 100 Hz over 66 dB. SEL strikes the ring. |
| SAND | A round plate with 480 grains of sand on it, shaken by what sounds now. | The same plate as the site's VIBRATE picture, built from the live partials of every voice (so a chord, or the four tracks looping, is one plate shaken by all of them), 20 frames a second. SEL strikes the ring. |
| SCOPE | The wave of the output, 20 ms across, and a tuner gauge. | The samples the audio interrupt just wrote (every fourth one is kept), and the pitch of the loudest voice (see The tools). Drawn on the FM-1 only. SEL strikes the ring. |

The plate in SAND (and in the site's VIBRATE picture) is a drawing in the style of a Chladni figure: each partial heard, lowest first, drives one mode of a
free round plate, weighted by its level, and sand lies where the surface rests. It is not a simulation of the bell, and
the page on the site says so.

**The sand** (`firmware/src/setsand.h`) is that plate in motion. Each frame, a grain hops with a chance, and over a distance,
that grow with how far the plate moves under it and how loud the loudest partial is, and it lands only where the plate moves
less (or not much more) than where it was. Grains leave the parts that move and pile up on the rest lines, so the figure of a
ring forms in a second or two, changes as its high partials fade, and stays when the sound has gone. It is deterministic
(the same sound in the same order gives the same sand), integers only, and drawn on the FM-1 only: the site has no twin of it,
so unlike the four pictures it is not covered by the pixel parity test.

The pictures cost 2.7 KB of RAM (`vz_fade` is the largest) and the sand 0.9 KB more (480 grains). On a computer the plate, the biggest, takes 0.35 ms; on the FM-1
it has not been measured. The spectrum redraws only its own 224 by 80 pixels, from the main loop, never from the audio
interrupt.

## What this firmware leaves out

The FM-1 is a small machine, so the instrument has a boundary of its own. It keeps the pitch and the tone of each ring.
It leaves out:

- **Transposition, pitch bend and vibrato.** Pitch is given, and bend messages are ignored. MIDI notes in play the same
  members as the keys: note 53 is the first member of the bank.
- **Pan.** The site spreads a concert in space; the FM-1 has one stereo mix. FX has a small room, but nothing is placed in it.
- **Partials beyond the 8 each ring keeps** (the share of the ring's energy those 8 carry is on the TONE page).
- **Rings beyond what the voices allow.** 24 rings sound at once, within a budget of 64 partials. When more are asked
  for (a chord of a whole set, the concert's densest moments), the oldest fade first and the plans thin the rest evenly
  over the pitches. The main loop lowers the budget when the audio block takes more than 80% of its time and raises it
  again under 45%, so the instrument slows its density down before it crackles.
- **The recorded Norwegian bells.** They are CC BY-NC-SA and not in the pool.

## Build it (no toolchain on your computer needed)

The chip's compiler is built by GitHub from your repository.

1. On GitHub, open `zvenson/dinghy` and press **Use this template**. Name it, for example, `set-maker-fm1`.
2. Clone your new repository and copy the files of this folder over it (overwrite everything, including the hidden
   `.github` folder):
   ```
   git clone https://github.com/YOUR-NAME/set-maker-fm1.git
   cd set-maker-fm1
   # copy this folder's contents in, then:
   git add -A
   git commit -m "Set-maker on the FM-1"
   git push
   git tag v2.0
   git push origin v2.0
   ```
3. On GitHub, open **Actions**. The `release` run builds the firmware, runs the checks listed below and, on the tag,
   publishes a release with `dinghy-2.0.fwsc` attached. If the build step fails, the message says what rule it
   broke (docs/RULES.md explains each one).
4. Download `dinghy-2.0.fwsc` (the file keeps Dinghy's name for now).

The repository can be private. GitHub signs a build attestation (the proof the Firmware Hub reads for "Built from source") for
public repositories on every plan, and for private ones only on Enterprise Cloud, so in a private repository that one step is
skipped. The build, the checks and the release are the same; the package is simply not attested. To download from a private
release, use the GitHub CLI while signed in: `gh release download v2.5 --pattern "dinghy-*.fwsc"`.

## Put it on the FM-1

1. First save what you want to keep on the FM-1. The way back to the official firmware is always there: the
   Firmware Hub's **Back to official V15**, or hold **OCT-** while switching on (USB rescue: no sound, only the updater).
2. Install it. **In a browser (3.7),** open `fm1-install-X.Y.Z.html` from the release in Chrome or Edge on a computer: Find my FM-1, Install. Nothing to set up (no Python, no
   driver, no terminal); the page has the package inside, and it checks it before it sends anything. **From a Mac or Linux terminal, one command** that makes its own
   Python environment the first time and asks before it writes:
   ```
   sh tools/fm1_install.sh dinghy-4.1.0.fwsc
   ```
   `sh tools/fm1_install.sh --info` says what runs on the connected FM-1. (The older way, `pip3 install mido python-rtmidi` and `python3 tools/fm1_install.py dinghy-4.1.0.fwsc`,
   is what the script does for you.) **From the source, in one command:** `sh tools/release.sh 4.1.0` checks, pushes, waits for GitHub's build, checks the package's hash and installs it.
3. Look at the first screen: Control, 12 rings kept, with the spread of the set in cents. Play the first key, then press
   `ARP` and play it again: it should be a left-out ring, one of 188. Press PLAY, then HOME and PRESETS through the four ways, then SAVE for the label.
4. At the right of the bottom row is a bar of eight segments: how much of each 5.8 ms audio block the sound takes, about 12%
   a segment (it turns dark at seven). Four segments or fewer, under 50%, is comfortable. Press PLAY on Ordering (all 200 rings, 65 seconds) and EXHIBITION's concert and note how many segments
   light and whether anything crackles. That is the one thing not measured here.

## The ring data

All 200 rings are carried, from the live site's rings.json (built 2026-12-08, CRC-32 of the packed file `83dad570`).
`tools/data/rings_packed.bin` is that file packed to 72 bytes a ring; `python3 tools/rings2c.py` makes
`firmware/gen/rings_data.h` from it (`--rings rings.json` packs a newer export first, `--check` prints the summary). The
sets are made on the device, so there is no longer a set to choose at build time. A newer rings.json that changes a
ring's id, pitch or partials changes the sets, so `tests/data/setlogic_expected.txt` has to be made again with
`tests/site_oracle.js` (see its header) before `tests/setlogic_check.py` can pass.

## What has and has not been checked

On a computer (each is a script in `tests/`; the release workflow runs them):

- **The set logic equals the site's.** `tests/setlogic_check.py`: 368 sets (the four ways, random settings, the same
  draws in the site's own code and in the C port), each compared on the rings kept and left out, the counts, and all
  seven label lines word for word: 0 differ. The pitch maths (cents and cuts) stays within 0.00044 cent of floating point
  over 20000 values.
- **The ring voice.** `tests/ringsynth_check.py`, 26 checks: partial frequencies within 0.1 Hz, decays within about
  0.1 dB of the data, cuts exact to the cent, the partials heard, the decay scale, damping, twelve rings at once within
  the budget, no aliasing, and all 200 rings sound alone without clipping.
- **The app's logic.** `tests/setapp_test.c`, 165 checks: banks and the note under each key, every control on every
  page, the exhibition's slots, the tracks (which sound, mute, solo, level, the keys' reach, the loops' steps and the 600
  steps before 12, 40, 60 and 200 come together; the fifth track: made from what none of the four kept, empty when they keep all 200,
  and a solo on an empty track silences nothing), settings read back from flash that cannot be right (all 0xFF, noise),
  and the order and length of every listening plan.
- **The tracks with the real voice.** `tests/tracks_test.c`, 36 checks: one key strikes one ring in every track that
  sounds, each with a voice tag of its own, each at its track's level (the amplitude measured against the ring struck alone);
  releasing the key releases all four, even after the bank or the mode changed; the same ring in two tracks sounds twice; a loop never
  touches a ring a key holds; 64 steps of four tracks and 96 steps of five stay inside 24 voices and 64 partials; the event queue holds six steps.
- **The effects.** `tests/setfx_test.c`, 43 checks: with everything off, and with the bypass on, each sample is exactly what it was;
  the boundary is 6 dB down at its own pitch and 30 dB down three octaves away, both ways; drive never passes the ceiling and adds
  harmonics of the same pitch; the echo comes back at 250 ms at 120 BPM and softer each time; the room dies away and never grows;
  every effect at its most, on full-scale noise for 4 seconds, stays inside 16 bits; and a sine in through all four is a sine at
  the same pitch out (95 % or more of its level in its own bin).
- **The sand.** `tests/sand_test.c`, with real voices: the figure it builds from one struck ring is the one VIBRATE draws (99.6 % of pixels agree); for six rings the plate moves less under the grains than on average after a second; no grain ever leaves the plate; the same sound gives the same sand; the sand lies still in silence; a chord of three rings (one with a tag that names no ring) works; and the worst case, all the voices the budget allows with 8 partials each, takes 0.02 ms a frame on a computer (on the FM-1 it has not been measured).
- **The tools.** `tests/tools_test.c`: the tuner agrees with a floating-point calculation of the nearest note and the cents for all 200 rings (198 are tested; two sit on a half-cent boundary), and reads note names and octaves right; the scope, fed sines, holds a 440 Hz wave still at 8 waves in 20 ms with the right peak and dB (and a faint 220 Hz wave at the right level), locks on a tone with a tenth partial, shows no trace in silence, and does not notice the store's counter wrapping; the tuner takes the loudest ring of real struck voices, ignores a quieter one and follows a Correction cut; the key lights are checked against real voices (a key's ring, a loop's ring, a ring ringing out after its key is let go and going out after the damp, bank 2, the keys on tracks); SEL and ENV on every page; the lanes' cycle against a brute-force least common multiple, with mutes and solos; HOME and SEQ through every page; the four help cards; and that the longest label item still fits the store of wrapped lines (47 of 127).
- **The beat, the set code and exhibition mode.** `tests/beat_test.c` (148,270 checks against floating point, a ring against itself,
  symmetry, made-up rings with a known beat); `python3 tests/setcode_check.py` (the C, 52 checks, under the address and undefined-behaviour
  sanitizers: the checksum, 4,000 random settings a way, every boundary of the ranges, every flipped bit refused, 200,000 runs of noise,
  the system messages; then 31 checks of the TypeScript twin in Node against what the C made: the same bytes both ways, the site's
  settings to the FM-1's and back, what does not fit said, and the four codes documented there); `tests/demo_test.c` (46 checks,
  see Exhibition mode).
- **The voice.** `tests/voice_test.c`, 381 checks on the sound as the chip makes it: the attack and release tables against their times (to the block), a sustain of 8 holding the amplitude exactly and 4 doubling the ring, a release beating the damping, the bend's frequency ratio and silence above the Nyquist limit, the free mode's ratios against 2^(n/12) to 2 parts in 100,000 across 9 octaves, each LFO rate by counting cycles (and the beat rates at two tempos), every shape's range, the steps changing only once a cycle, the tremolo's depth and that its gain ramps inside the block, the filter's response against the formula at four frequencies around the cutoff for each type, cutoff and three resonances, and its stability on noise at all 768 settings, and that everything off leaves the sound bit for bit as it was. `tests/ringsynth_check.py` still passes, so the bell with all of it off is unchanged.
- **Touch and sculpt.** `tests/touch_test.c`, 914 checks: the settings' ranges and what flash may hold; every gain in the decibel table
  against 10 to the power of dB over 20, to a unit of 65,536; the drawbars, the slope and the light's window, partial by partial; the
  dynamics' table, never rising as the gap grows; the hardness against its formula for the highest partial, never raising any partial,
  a hard strike (127) leaving the ring as measured, and a higher partial darkened at least as much as a lower one; the life over forty
  strikes (forty different strikes, each level within 0.67 to 1.48, the tuning within 4 cents, the pitch partial never moved, and the
  same chance giving the same strike); the bloom block by block (a partial not sounding before its step, none decaying before it
  begins, all at full level afterwards, the voice ending only when everything has rung out); the mask (a muted biggest partial leaving
  a quieter ring, all muted giving silence with the ring still alive, the quarter-way glide exactly, no click across a glide, the
  defaults giving the same samples as no touch at all); the screen's levels; and the sweep LFO's range at two depths, in both modes.
  It found two faults in the first version, both fixed: the screen's bars stuck at their peak, and a quieter life gain was not the
  mirror of a louder one.
- **Hands.** `tests/hands_test.c`, 154 checks: the settings' ranges and what flash may hold; every chord's places rising with no gaps, a set chord
  never adding a member outside the list or at or below the key's own (for every key of a list of 40), the list's top cutting a chord short,
  the free chords' semitones; the 512 voice tags of 128 notes and three chord voices all different; hold's moments (a press, a release that
  keeps, the next press that lets go, the release after that doing nothing, notes in every word of the table); the engine's semitone table
  against the voice's; and the glide in the engine: the fields read, the start gap for each speed from above and from below, only ever
  closing the gap and never crossing it, arriving exactly, slower at each higher speed, the phase advancing by the pitch times the gap in
  every block, two glided voices ending on the same pitch beside a plain one, and a glide that starts above the Nyquist limit being heard
  once it comes down.
- **Rhythm.** `tests/rhythm_test.c`, 3,709 checks: the settings' ranges and what flash may hold; the six rates dividing a quarter evenly; every rate, swing and gate setting (270 in all) run over 60 steps of the clock, each step striking exactly once on its own tick (swing included) and let go exactly its gate later, or never at gate 0, a let-go always listed before a strike on the same tick; the arpeggio's slots and patterns (up, down, up and down, as played, random) over a pool of held keys, every slot reached and none past the end, and the order the keys were struck; the step sequencer's tables (length, rest, accent, place, the written step) and its dice. `tests/rhythm_run_test.c`, 82 checks, runs the engine tick by tick against the real ring voice: a set-mode step plays the ring it should and no other, the base and the whole keyboard's wrap, gates and rests, accents, a ring struck again while its gate is open (with the heaviest swing), each arpeggio pattern and range on held keys, the free mode's semitones, WRITE, and a stop that leaves nothing ringing.
- **The whole keyboard.** `tests/setapp_test.c` (a default set of twelve across all the keys, the list's wrap, negative keys wrapping from the end, SET leaving the rest silent), `tests/tools_test.c` (the key lights wrap the same way) and `tests/tracks_test.c` (a track's keys wrap the same way).
- **The chords.** `tests/chord_test.c`, 1,257 checks: the picker (HOME held, SELECT turned, HOME let go), SEL as a tap, a pick and a pin, the two octave buttons, the lowest and highest key, EDIT, SEQ and LFO held, and the interval names; and `tools/gen_glyphs.py --check`, which finds the symbol table in the firmware the generator's own.
- **The screens.** `tests/setui_check.py` draws 264 screens with the real font and symbols into `build/ui/` (the page picker at all twenty places, VOICE in the set and the free mode, the LFO page, TOUCH (off, struck, bowed, quiet), SCULPT (as it starts, sculpted, a bar muted, a wide light) HANDS (nothing set, a chord of set neighbours with a note kept, the free mode's chord, a glide), ARP, STEPS and SHAPE (off, an arpeggio on three held keys, the free mode, a pattern running, written to, the Euclidean hits with chances and a roll), the start-up screen (empty, half, full bar) and the standby, with the tab row following the pick, a pinned ring on the map, the keyboard and the scope, a frozen scope, the four help cards, every notice with its real two-word text, eleven states of GLOBAL and one with the level lowered; the TONE views, with the
  spectrum, the sand and the scope from rings really struck; the pitch map, the keyboard and the lanes, sounding and silent, in each way and with the keys on tracks; TRACKS muted, soloed, looping and waiting; every state of FX; and the six that the site's FM-1 page shows, with no version and no CPU figure); none runs past the 240 pixel
  width, touches the screen's edge, or goes over the title and status lines.
- **The button reference.** `python3 tools/gen_buttons.py --check`: every card's K1 to K4, SEL and ENV chips are the
  ones a `ui_hint(...)` call in the source draws (a wrong chip is caught: tried by changing one), every symbol named exists, and
  `docs/FM1-BUTTONS.md` is what the generator makes. `python3 tools/gen_userguide.py --check`: `docs/USER-GUIDE.md` is what the generator makes, every card is in a group once, every picture it names exists, and no dash stands in it. The 30 pictures are 480 by 480 and every symbol has a word. What no machine checks: that the sentences say
  what `dinghy.c` does (they were written from reading it).
- **The pictures on the site are the pictures on the FM-1.** `tests/viz_parity.py` draws 23 cases (bowl, plate, fade, spectrum,
  many rings and settings) in C and in JavaScript and compares every pixel: 356,622 pixels, 0 pictures differ. It also
  strikes seven rings in the C voice, runs N blocks, and compares each partial's pitch and level with the JavaScript voice
  model that drives the site's live spectrum: 0 differ. (A deliberately changed threshold in the JavaScript made 7
  pictures differ, so the comparison does catch a difference.)
- **The hardware rule.** `tests/hal_rule_check.py` runs the build's own check that nothing in `src/` or `loader/` touches a register, casts to a volatile pointer or uses inline asm (all of that lives in `hal/`), without the JieLi compiler. 3.0.1 failed its first build on exactly this (the backlight switch was in `dinghy.c`), and it is now a helper in `hal/`.
- **The chip's rules.** `tests/chip_rules.py` compiles the new code for a 32-bit soft-float target and finds no float
  or 64-bit division helper. Compiled as the real app (without the hardware headers' chip-only instructions), RAM
  `.data` + `.bss` comes to about 94 KB of the 96 KB budget (95,336 bytes at 3.0, 196 more than at 2.9's 95,140: the rhythm's settings, 24 bytes, and the engine's queue and state, which `dinghy.c`'s own order and flags (about 50 bytes) are not in; 95,140 bytes at 2.9, 344 more than at 2.8's 94,796 (the voices' glide, a wider event, HANDS' settings; the app's own chord tags, 384 bytes, and its hold and glide state are in `dinghy.c`, which this measure leaves out); 94,796 bytes at 2.8, 428 more than at 2.7's 94,368: the touch's settings, each voice's hold and bloom, the eight drawbar gains and the screen's levels; 94,368 bytes at 2.7, 404 more than at 2.6's 93,964: the voices' envelope, the LFO and filter state, a wider tag for each held note; 93,964 bytes at 2.6, 1,736 more than at 2.5's 92,228: the fifth track's list, a table of notes by five, the set code's reply; 84 more at 2.5 than at 2.4; about 67 KB before FX and the tracks, which add 23 KB, 22 of
  them the effects' lines, and 1.3 KB for the tools; the symbols are constants in flash, about 2 KB); the screen strip is in the pool. 3.1.0 adds about 20 bytes (the waterfall's and the orbit's buffers, about 10 KB, are in the pool), 3.2.0 about 116 more (the ripples' and the wipe's state; 80 bytes of marks are in the pool), 3.2.1 about 90 more (the bowl's state; its plate maps, 92 KB, and the strike times, 752 bytes, are in the pool). It is tight. If the real build runs out, `FX_EN` in `setfx.h`
  is the echo's line: 6144 saves 4 KB and shortens the longest echo to 278 ms.

Not checked:

- **The set code and exhibition mode on an FM-1.** The messages are tested as bytes against the handler, not over a USB cable: that the
  browser's MIDI and the FM-1's USB agree on a system message (and that Chrome finds the FM-1's port) is unknown until one is
  plugged in. The site's side of it is separate. Exhibition mode's clock is tested; its wiring in the main
  loop (the touch, the page it takes and gives back, the notices) was compiled for both boards but has never run, and neither the
  minute nor how a visitor's first touch feels has been tried on the machine.
- **Touch and sculpt on an FM-1.** The engine is tested as signals, not heard on the chip: how the dynamics from play speed feel on
  the FM-1's own keys (the table of gaps is a guess from how people play), whether the bloom and the life are musical or just
  odd, how the drawbars and the sweep sound on a ringing bell, whether the screen's bars follow the sound closely enough to feel
  like part of the instrument, and what the new work costs the audio block with every voice on (the voices' budget backs off by
  itself when the load runs high; the bar will show it). The strip's and the drawbars' pictures were looked at on a computer, not
  on the panel. The release workflow's JieLi build of 2.8 was seen starting, not finishing.
- **Rhythm on an FM-1.** The arpeggio and the steps are tested as logic and, tick by tick, against the real voices; never played on the chip. The wiring in `dinghy.c` (the clock's hook, the keys that join the arpeggio or write a step, the ARP button's tap and hold, the two pages, K3's notice) was compiled for both boards and has not run (the host build that would run it waits for a yes). How tight the rhythm is against the clock on the chip, what a sixteenth arpeggio over four keys and a range of four costs the audio block, how the page reads on the panel, and whether the whole keyboard's wrap is musical in each set are unknown until it is played.
- **Hands on an FM-1.** Hold, chords and glide are tested as logic and as signals, never played on the chip: the app's wiring of them into the keys
  (`play` and `stop` in `dinghy.c`) was compiled for both boards and has not run (the host build that would run it waits for a yes). Whether
  the chords' neighbours are musical in each set, how the glide feels with the hand, what a four-voice chord costs the audio block, and
  whether the brightness knob's first click is a welcome surprise are all unknown until it is played. The RAM figure leaves out `dinghy.c`'s own
  384 bytes of chord tags and about 30 of state, so the real margin is thinner than the 96 KB budget suggests; the real link shows it.
- **The real build's figures.** The release workflow builds the package with JieLi's compiler and SDK on GitHub, and it passed
  its build rules. The RAM figure above is from a host compile of the same rules; the real RAM and flash figures are in that build's log.
- **The app's main loop has run on a computer, never on the chip.** Until 3.1.0 it was only compiled. The WebAssembly build runs the real
  `dinghy.c` loop with a fake clock: `tests/web_test.mjs` drives it in node (start-up, every EDIT view in every way with every knob, the ARP tap,
  standby and wake, the sound and the lights, the saved settings, the motion of 3.2.0, the cuts and the living bowl of 3.2.1, the start page, the sleep and the exhibition's bowls of 3.2.2 and SHAPE of 3.3.0, 84 checks) and the panel was looked at in a headless Chrome. That is the
  app's logic and drawing, not the chip's timing, its flash, its backlight or its keys' feel. The template's own host harness
  (`tests/run_host.sh`) is a second way to run it; `tests/scripts/setmaker.txt` and `tracks_fx.txt` are written for it, and its other
  scripts (`basics.txt`, `midi.txt`) expect the old sine synth with pitch bend and sustain, and will fail on the changes above.
- **The browser panel** has been tried in Chrome on a computer only (not Safari, Firefox or a phone's touch), and the workflow job that builds
  and publishes it has not run on GitHub yet. Its layout is schematic.
- **The symbols and the held buttons on the FM-1.** The symbols are drawn on a computer at the screen's size, 240 by 240, and
  the colours they use measure 3.9 to 1 or more on white (the empty steps of a meter are lighter and decorative: the figure beside
  them says the value), but how they read on the panel's own screen, and how a button that acts when let
  go feels under the hand, are not known until it is on an FM-1.
- **The pictures on hardware.** How long the plate takes to draw on the FM-1, and how the spectrum's 20 redraws a second
  sit beside USB and MIDI in the main loop. The sound on the site's page is the browser's rendering of the voice model, not
  a recording of the FM-1.
- **The left-out track by ear.** It is a list of rings played as they are measured; with Ordering collected whole it is empty, and with
  a thinned Ordering it can hold well over a hundred, which the voices' budget thins as it does for any chord. Not listened to.
- **Sound and CPU on hardware.** Whether 24 voices fit the audio block, how the saturator sounds on a full set, whether
  the keys, knobs and screen feel right. The effects add a few dozen integer operations to each sample (the room is the
  most) on top of the voices' partials: not measured, and the CPU figure on the screen is where it would show.
- **The tools and the lights on an FM-1.** The pages are drawn and tested on a computer; how long each takes to draw beside
  the audio and USB in the main loop is not measured, and neither is how the dim key light looks beside the full one (the glow
  layer is about a twenty-fourth of full brightness by the HAL's own note, and could be too faint or too bright in a lit room).
  The scope's trace is the audio as it left the synth, not a recording of the speaker.
- **The effects and the loops by ear.** They are checked as signals (levels, delays, pitch), not listened to. How four tracks of
  loops sound with the voices' budget at 64 partials (the oldest rings make way), and whether the room and the echo suit
  the bells, wants an FM-1 and an hour.
- **The FX button's held press and the loops against a real clock.** The 0.7 s hold, the transport the loops start, and a MIDI
  master leading them are in the main loop, which has never run. `tests/scripts/tracks_fx.txt` is written for the host harness.
- **The plans against the site's audio.** The ring picks and timings follow the site's code (a concert of the four default
  sets is 82 events over 29.9 seconds), but they have not been listened to side by side.

The first install should be treated as a test.

## Licences

GPL-3.0-only, as Dinghy: whoever gets this firmware gets its source. Keep `LICENSING.md`. The ring data credit
(Lurie Carillon, CC BY 4.0) is in it.
