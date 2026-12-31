# Changelog

Every release. Dinghy's own packages and their build attestations are on the
[releases page](https://github.com/zvenson/dinghy/releases); the Firmware Hub installs them
([thefirmwarehub.com](https://thefirmwarehub.com)). Identity: FM-1_99Y (SMK-37 Pro_99Y) for release 0.Y.

## 4.1.0 (SET-MAKER, ORIGINAL BELLS: the natural strike retuned so a bell sounds like a bell, a hold that puts the bells back to the sound they were measured at, new pictures for the README)

**The bells, retuned (full and light, after a listening test).** At full, which was the default, the bells no longer sounded like bells. Measured on the ring voice: the tick (12 ms of noise as the strike lands) was a click, not a clapper's touch (on a ring with almost
nothing above 6 kHz the first 12 ms carried 43 dB more up there than the bare ring), and the darkening of a soft strike (3.9) held the upper partials back so far that at the velocities the FM-1's own keys give (88 to 111) a bell was 7 % duller in brightness on
average over the 200 rings, and up to 27 % duller for some, with the energy given back to the pitch partial. Rendered the same nine-note phrase with the 3.7.0 bells, NATURAL off, light, full and a retune, and the retune was judged better than full. **What changed** (three numbers in `firmware/src/ringsynth.h`, no new
state, so no RAM): the tick is a quarter as loud as the ring's partials make it (an eighth at light; it was as loud, and half of that at light), its low pass is an eighth of the way each sample (it was a quarter), and the darkening's strength `RS_NAT_HK` is 10 (it was 20). **Measured**, on the same rings: the tick's energy above 6 kHz on a ring with
nothing else there falls from +43 to +24.5 dB over the bare strike at velocity 127 (+42 to +24 at 64) and at light from +37 to +18 dB; the partials above the pitch fall by 0.6 dB at velocity 100 (it was 1.4), 1.8 dB at 64 (4.2) and 3.0 dB at 30 (7.6); full darkens a soft strike by 1.6 dB (it was 3.6) and light by 0.8 dB (1.6); the pitch partial is made up by 0.2, 0.6 and 1.1 dB at 100, 64 and 30 (it was 0.5, 1.4, 2.2), at most 4.9 dB (8.8); the loudness
of all 200 rings is as the velocity says (at 100: mean +0.24 dB, -1.6 to +1.3; at 64 +1.30, -2.0 to +2.4; at 30 +0.58, -2.6 to +2.4); and no ring clips (loudest natural peak 11,856 of 32,767). NATURAL off is unchanged, sample for sample. `tests/ringsynth_check.py` has two new checks of the tick's dullness (a ring with nothing above 6 kHz, at velocity 127 and at 64; the old loudness check of the tick, which a quieter tick can no longer show, is replaced), one of light's tick against full's, and its bounds for the darkening are the new ones: 80 checks, 78 before. A soft strike is darker at full by 1.6 dB (4.0.0: 3.6) and at light by 0.8 dB (4.0.0: 1.6): `tests/ringsynth_check.py` measures both against the rule. The
guides say the new numbers (4.0.0's said the old ones). **Not checked:** by ear on an FM-1 (the judgment was made by ear on a rendered phrase, not on an FM-1), and whether the new levels are the last word: they are numbers to tune, and NATURAL off is always the bell as measured.

**Original bells.** FX held for 0.7 s on GLOBAL's third card (the card's title says FX HELD: ORIGINAL BELLS) puts the bells back to the sound they were measured at, at once: NATURAL goes off, and everything that shapes a ring after it is struck goes back to nothing: what is heard (all the partials), the decay and the damping, the envelope, the filter and the two LFOs of VOICE and LFO, TOUCH and SCULPT, and the effects. A notice says ORIGINAL BELLS. It keeps how you play and what you made: the mode, ring and octave of the free mode, the sets and the way, HANDS, the arpeggio, the steps and the shape, the tracks, and the instrument's own settings; nothing asks and nothing undoes it. It is smaller than the other hold, FX on the first card (back to basic, a new selection from scratch). `tests/setapp_test.c` checks it (11 new checks, 214 in all: what goes back equals a new instrument's, what stays is unchanged, and doing it twice changes nothing), and the web emulator's test drives it with a real FX hold (NATURAL reads off, the effects are off again; 4 new checks, 189 in all). The button reference, the help screens, the user guide and the site's guide data say it.

**The README's pictures** (`docs/fm1-screens/`: the six the README and the site's FM-1 page use, Make, Label, Bowl, Exhibition, Tracks and FX) are redrawn from the code as it is now, with the HELP tab and the status line as they are. The button cards are redrawn too: GLOBAL's NATURAL card (it has the new hint in its title) and the few that draw a struck ring (scope, waterfall, orbit, the looks sheet), which change a little with the retuned strike. The README has a line for 3.8 to 4.0 that it lacked.

**RAM:** none: the retune is three numbers and the new hold sets fields that exist (data 99,320 bytes and bss 89,672 in the host compile that checks the rules, as in 4.0.0, whose build report gave 1,448 bytes of RAM and 355,788 bytes of flash free); GitHub's build report for this version gives the chip's own figures. **Not checked:** the retuned bells by ear on an FM-1, the hold on a real FM-1, and the new strings' fit on the real panel (the screens are drawn by the same code in a computer).

## 4.0.0 (SET-MAKER, THREE STEPS and THE PANEL IN THE BROWSER: a Natural setting, a hold that begins a new selection, help on the device, and in the browser the computer's own keys, a click on the screen, the whole window, French)

Two sets of changes, one version. Versions 3.10.0 and 3.11.0 were written and tested but never released: the build takes one digit for each part of a version number, so the one after 3.9.0 is 4.0.0 and what they held is here, the instrument first and then the browser panel.

### The instrument

**NATURAL: off, light or full** (GLOBAL's third card, K1). 3.8 and 3.9 made every strike alive (chance in loudness, decay and tuning, a shimmer, a tick, a darker soft strike, the speed of the hand), all or nothing. `rs_nat` is now a level.
**Off** is the ring exactly as measured, sample for sample: hardness, life and dynamics at 0 are none, as they were with the switch off. **Full**, the default, is what 3.9 did. **Light** is about half of full: the floors of
hardness, life and dynamics are 2 (full: 4, 3, 3), the chance that moves the whole strike's loudness is half, and the shimmer's depth and the tick's amplitude are halved. Nothing moves a ring's pitch at any level. **Measured** (`tests/ringsynth_check.py`, 78 checks, 11 new):
off, 48 strikes of one ring are alike (the level's spread 0.008 dB); at light the spread is 0.38 dB against full's 0.62 dB; the shimmer's swing is 3.6 dB at light and 7.0 dB at full; the tick is none when off, a little at light and more at full; a soft strike is darker by
1.6 dB at light (the rule for hardness 2 says 1.59), by 3.6 dB at full (3.59) and by none when off; at light the pitch partial sits at the ring's pitch to 0.1 Hz (+0.000 Hz); all 200 rings sound at velocity 127 and at 64 at light and none clips (loudest peak 11,610 of 32,767). The speed of
the hand is worth dynamics 2 at light (a key plays 92 to 107, full 88 to 111; `tests/touch_test.c`, 1,224 checks). The choice is saved in two spare bits of `set.made` (bits 4 and 5), stored so that a blob from before this version reads full, as it always did: nothing in the saved layout moved.
ARP held on the second or the third card of GLOBAL puts all five personal settings back (NATURAL full). On TOUCH a row at 0 reads AUTO at light and full, and OFF when NATURAL is off.

**Back to basic.** FX held for 0.7 s on GLOBAL's first card (the card's title says FX HELD: BASIC) puts everything back to what a new FM-1 has, at once, to begin a new selection: the four ways' own settings and the way (Control), what is heard, the voice, TOUCH and SCULPT, HANDS, the
arpeggio, the steps and the shape, the effects and the tracks. It stops the sound and the clock, and says BACK TO BASIC. It keeps what you made and the instrument's own: the sets collected in the exhibition, the keep slots, and the MIDI channel, tempo, sync, click, link, level, exhibition mode,
start page, sleep, the personal settings and NATURAL. Nothing asks and nothing undoes it, and nothing collected is touched. A tap of FX there still opens the FX page. `tests/setapp_test.c` checks it (11 of its 203 checks are about this): what goes back equals a new instrument's, and what is kept is unchanged.

**Help on the device.** LFO held (or the page picker) opens HELP on what each control of the page you came from does: each knob and button on a plate and, in a line or two, what it does there (24 pages of words, 195 controls, 28 screens: a page with many controls takes two or three).
SELECT or ALGORITHM turn through them and then the four picture cards. `tools/helptext.py` holds the words; `tools/gen_helptext.py` makes `firmware/gen/helptext_data.h` (one block of characters and tables of offsets, no pointers, so the words stay in flash) and `--check` fails when a line cannot
be drawn or does not fit, when a screen is taller than its room, or when a page's controls are not the ones its button card lists. `tests/setui_test.c` draws every one of the 370 screens in the three looks (the help screens never draw below their room or over the header, and
every page, every way and every GLOBAL card opens on its own words). HELP now wipes the page when a card turns, so the cards no longer leave each other's pixels behind. GLOBAL has three cards (ARP turns to the next and, after the last, back); the button cards and the user guide say all three, and the web emulator's test (148 checks before the browser panel's 37 more, 185 in all) covers NATURAL, the hold and HELP.

**RAM:** one byte of state (`ui_help_for`), which is 4 bytes in the host compile that checks the rules (data 99,320 bytes as in 3.9.0, bss 89,672 against 89,668); the help words are about 10 KB of constant data. GitHub's build report gives the chip's own figures (at 3.8.0 it reported 1,416 bytes
of RAM free). The natural levels add a few table reads to a strike. **Not checked:** the sound of light and off by ear (the constants are chosen by measurement and are meant to be tuned), how the help's tiny type reads on the real screen, a real FM-1, the chip's build and time.

### The browser panel

This release changes the browser panel (`web/fm1emu.js`) and what the web build of the firmware tells it. The firmware's behaviour on the chip is not changed by it (the new code is compiled only with `-DDINGHY_WEB`; the chip's build has none of it).

**The computer's keys go by their place on the keyboard** (`KeyboardEvent.code`), not by the letter they print, so a French keyboard (AZERTY) and an English one play the same keys. The home row (`Q S D F G H J K L M` on a French keyboard, `A S D F G H J K L ;` on an English one) plays the ten white keys from F3; the row above it
(`A Z E R T Y U I O P`, or `Q W E R T Y U I O P`) plays the black keys between them, none where a piano has none. Shift holds an octave higher; what would pass the top key plays nothing. The old two rows (`z s x d ...` and the digits for the black keys) are gone: on a French keyboard they were in the wrong places, and the digits need Shift. The strip's **Key letters** shows the letters the
visitor's keyboard prints (`layout`: the browser's own answer where it gives one, else the page's language).

**A click on the screen.** The web build now records, while a page is drawn, where its rows are (`ui_rowbg` notes each one) and, on GLOBAL, where each option chip is and which knob or button would choose it (`ui_gchoice`; 8 exports: `fm1_tap_kind`, `fm1_rows_n`, `fm1_row_y`, `fm1_row_h`, `fm1_row_cur`, `fm1_chips_n` and the chip's `x y w on kind id n`).
The module turns a click into what the knobs would do: on a list page (EXHIBITION, TRACKS, LANES, VOICE, LFO, TOUCH, HANDS, ARPEGGIO, EFFECTS, and MAKE on Ordering) a click on a row puts the cursor there (SELECT turned by the distance), a click on the row the cursor is on steps its value (ALGORITHM, one up; Shift or a right click, one down); on GLOBAL a click on an option chip chooses it;
on HELP the right of the screen turns to the next card and the left to the one before. Nothing is drawn for it. The pages that are not lists (MAKE on Control, Correction and Gathering, MAP, KEYS, LABEL, TONE, SCULPT, STEPS, SHAPE, KEEP, and the tab bar) take no clicks. The real FM-1 has no touch screen: this is for the page. `api.tap(x, y, back)`, `api.rows()` and `api.chips()` give a page's own code the same reach.

**The whole window.** Option `fit: "screen"` makes the panel as large as the window allows, whole (the window's height less `chrome` pixels for the page's own header and the strip, as wide as that and no wider than its place); the default stays as wide as its place up to 1100 px.

**French.** Option `lang: "fr"` (and `api.setLang`) puts the panel's own words in French: the strip, the labels, the keys' names (Fa3, Do4). The FM-1's screen is the firmware's and stays English.

**Checked** (`tests/web_test.mjs`, 185 checks, 37 new: every list page's rows in order with one under the cursor, SELECT from any row to any other, the pages with no rows, HELP, and every option chip of GLOBAL's three cards put on by the knob or button it names; `tests/emu_keys_test.mjs`, 39 checks in a real Chrome, 30 new: the French and English rows,
Shift, the places that play nothing, the letters on the keys, clicks and Shift and right clicks on rows, the tab bar, `tap()`, GLOBAL's chips, HELP's two halves, the fit at three window sizes, the French words and back). **RAM:** none on the chip. **Not checked:** a Mac or Windows keyboard other than the two named (the keys go by `code`, which is the same on both), a touch screen, Safari and Firefox (Chrome on a computer only, as before).

## 3.9.0 (SET-MAKER, MALLET: a harder strike is a brighter bell)

**A soft strike is darker, by default.** The firmware already had the pieces, off: TOUCH's hardness (a soft strike holds back the higher partials) and dynamics (the speed of the hand gives the FM-1's keys a
velocity, which they do not feel). Both read 0 unless you set them, and hardness measured "higher" by the partial's place in pitch among those sounding, which is the wrong ruler: the pitch partial is the lowest
sounding partial in only 81 of the 200 rings (305 partials sit below it), so in the other 119 the old rule held back the key's own pitch. With natural strikes on (the default on the FM-1), every strike now gets a hardness
of at least 4, and the darkening is measured from the ring's own pitch partial: bands of about half an octave above it (frequency ratios 1.13, 1.63, 2.38, 3.38, 4.8, 6.8, 9.6), a partial held back by
(127 - velocity) x bands x hardness x 20 / 32768, at most 0.75 (12 dB). The pitch partial and every partial below it are never held back, so a key still sounds as its note, at any strength; a hard strike (127)
is the ring as measured. **A darker strike is not a quieter one.** Held back plainly, a soft strike would also lose loudness by a different amount in every ring (in a ring whose energy sits above its pitch, up
to 20 dB), and the rings are matched in loudness. So what is held back is made up: one gain on every partial keeps the strike's energy (at most x4, so the relative colour is the tilt and only the tilt), and a ring
is as loud as its velocity says. **Measured on the bells** (40 rings, 58 partials above the pitch, 8 strikes of each strength): against the pitch partial, the partials above it fall by 1.4 dB at velocity 100, 4.2 dB at 64 and
7.6 dB at 30 (the rule says 1.5, 4.2 and 7.5); the partials below the pitch move by 0.2 dB or less; a strike of 127 with the hardest setting (7) changes by 0.05 dB; a key's own hardness above the floor darkens more (7 gives
8.8 dB at velocity 64, the floor 4.2 dB); the clapper's tick stays (x1.06 on a strike of 64). **Loudness, all 200 rings** against the velocity's own law (20 log of the velocity over 127): at velocity 100 the mean is +0.3 dB and every
ring within -1.6 to +1.3; at 64 the mean is +1.5 dB (-2.0 to +3.6); at 30 +0.8 dB (-2.6 to +3.0); without the make-up the worst ring was 10 dB under at 64. No soft strike clips (loudest peak 6,515 of 32,767 at 64), and every ring still sounds at 90.
**Dynamics** has a floor of 3 as well: the FM-1's keys, which feel no velocity, are no longer all 100 but run from 88 (a key after a pause) to 111 (a roll), by how soon each follows the one before; a key's own dynamics
above the floor still reaches 70 to 127 at 7. A keyboard with velocity, MIDI, a kept loop and a rhythm's accent (127 against 90) bring their own velocity and so their own brightness; a track's level is a velocity
too, so a quieter track is a little darker as well as quieter. On the TOUCH page a row at 0 (dynamics, hardness, life) now reads AUTO, not OFF, since 0 is the floor and not none. `rs_nat` 0 is the old behavior exactly (the old ruler,
hardness 0 is none, dynamics 0 is 100, no make-up): the tests that measure the bare table set it. **RAM:** none (data 99,320 and bss 89,668 bytes, as in 3.8.0); the code grows by about 1.4 KB in the i386 build that checks the rules (GitHub's build report gives the chip's own figures; at 3.8.0 it reported 1,416 bytes of RAM and 368,984 bytes of flash free). A strike does, once as it
starts, a few hundred integer operations more (up to 49 comparisons, a square root bit by bit, one 32-bit division, 16 multiplications); not timed on the chip. **Tests:** `tests/ringsynth_check.py` has 19 new checks (67 in all) that
measure the formula and the loudness on the real data; `tests/touch_test.c` checks the natural dynamics (88 to 111, the full range above the floor); `tests/ringsynth_test.c` takes a hardness
(`on:RING:MS:VEL:RATIO:CUT:HARDNESS`). The user guide has a new paragraph and glossary row, and TOUCH's cards say what 0 now is. **Not checked:** the sound itself by ear (the constants, hardness 4, 20 and dynamics 3, are chosen
by measurement and are meant to be tuned), a real FM-1, the chip's time, a touch screen.

## 3.8.0 (SET-MAKER, CLAPPER: one key one bell by ear, strikes that are never alike, keys that do not strike their neighbour)

**One key, one bell, by ear.** A key was already one voice (the tests count one voice and one bowl for each of the 27 keys, in every way), but in the measured bells a partial that is not an
octave of the pitch can outweigh the pitch partial by up to 25 dB (41 of the 200 rings by 3 dB or more, 28 by 6 dB, 9 by 12 dB), and then the key rings as another note with its own pitch as a murmur under it: two bells for
one key. `tools/rings2c.py` now plays the rings pitch first: a partial's salience is its mean level over the first 1.5 s, and a partial that is not an octave of the pitch may not be more salient
than the pitch partial; the excess over it, in dB, is cut to an eighth (the worst ring is now 3.2 dB over, 2 rings are over 3 dB, none over 6). Octaves are left alone, every frequency and decay is
untouched, and every ring keeps its loudness (RMS 0.10). **No two strikes alike.** A bell struck twice by a machine is the same bell twice with its partials perfectly still: that is the robotic sound. With
`rs_nat` on (the default) a strike gets a life of at least 3 (the VOICE page's life, which was 0 as it came: level, decay and the tuning of every partial but the pitch partial vary within bounds), the whole strike 8 % louder or softer at most, a **shimmer** (every partial swells and fades slowly, as the
two close tones of a real bell's partial beat: its own rate from 0.35 to 3.6 Hz drawn from the ring's id so a bell keeps its character, a depth of a tenth to two fifths, the pitch partial a quarter of that, and a new starting phase every
strike; it is a gain per block worked out from the blocks since the strike, so it needs no state) and a **tick** (12 ms of dull noise as the strike lands, about a third of the ring's own level). Nothing moves a ring's
pitch: the test measures the pitch partial of four rings to 0.1 Hz with the natural strike on, and that it only breathes (within 2.2 dB of the bare decay). Over 48 strikes of one ring the level has a mean of +0.1 dB and a spread of 0.6 dB, and no ring clips (the
loudest peak is 14,076 of 32,767). `rs_nat` 0 is the ring exactly as measured, sample for sample; the tests that measure the table set it. **Keys that do not strike their neighbour:** on the emulator's on-screen keys a mouse or a finger that wobbled on the edge
between two keys struck both, and a bell rings on after the key is let go, so it sounded like two bells. A slide onto the next key now counts once the pointer is a quarter of that key's width inside it (a black key also a fifth of its height from its foot, and leaving a black key it must be clear of it). `tests/emu_keys_test.mjs` drives a real mouse in
a headless Chrome (9 checks; on the old code 4 of them fail). **RAM:** 12 bytes (the natural switch, the tick's noise and its filter); the voice's chance sits in what its struct padded, so a voice is the same size. **The page that installs in a browser, `fm1-install-3.8.0.html`, is new again.** Four steps run along the top
(Connect, Check, Install, Done): the ones behind you are ticked, the current one is bold, and when an install stops the step where it stopped turns red. Before it looks for the FM-1 the page
lists what to do (switch it on, a USB data cable, close other tabs and apps that use it, save what you want to keep). The found screen says what is on the FM-1 and what will be installed, and what the
install does. While it writes, a list of the four stages (check the package, update mode, write, restart) is ticked beside the percent. The done screen says what to try first and links the
user guide. The way back is always at the bottom, the package's details (version, size, SHA-256, the other package file) are folded under About this file, and the page has a layout for a narrow screen
(a phone still cannot install). Focus moves to the new heading at each step, an error is announced, every button is 44 px high, and the text pairs are 4.5:1 or better in the light and the dark theme. **Tests:** `ringsynth_check.py` 48 checks (the
pitch focus of the table, the natural strike), `web_install_test.mjs` also checks the four steps in every state, and the guides carry the new text (the idea, the trouble table, the words shimmer and tick, the life knob). **Not checked:** the sound by ear on an FM-1 or any speaker (the numbers above are measured on a computer), the time the shimmer and the tick add to the audio interrupt on the chip (it is a sine and a few multiplies for each partial in a block, and the partial budget and the frame guard bound the rest, but it was not timed there), the touch screen of a phone for the edge rule (a real mouse
was tested), and the installer page in a real Chrome or Edge with an FM-1 (its screens were drawn in a headless Chrome in the light theme).

## 3.7.0 (SET-MAKER, TIDE: one key one bell, bowls that leave when they are silent, water that follows the pitch, an installer in the browser)

**One key, one bell.** A key strikes one ring unless you chose more: the HANDS chord or the TRACKS switch "keys on all tracks" can make a key strike several. When it does, the
status bar says so with a chip (x2 to x9), and the TRACKS switch is no longer saved, so a FM-1 started again begins with one bell per key. **The bowls leave when their sound has
faded.** A bowl's presence is now the real level of its ring (`rs_ring_level`, the voice's own loudness), 256 at the strike and 0 when the ring is 40 dB down (STAY on GLOBAL
changes that), not a timer. The bowls are bigger (half width 26 to 52 pixels, depth 20 to 46). **The water follows the pitch:** a low ring pushes it slowly with broad splashes,
a high one quickly with small, a free-mode octave moves it up; across the 200 rings the push runs from 2.3 Hz (the lowest ring) to 4.9 Hz (the highest), and the test counts 4 crests along the pool for the lowest ring and 12 for the highest.
**The other pictures answer every ring:** the decay picture lights a band for each ring that sounds, and the bars draw a thin bar for each partial of every ring, not only the
one under the cursor. **A frame-time guard** (`bw_guard`) times each pool frame: when frames take more than 22, 35 or 60 ms it takes steps away from the water, then draws every
other frame, and gives them back when frames are quick again (the water's steps never catch up on a late frame). **A button to clear every bell:** ENV on the bowl picture (its chip
says STOP) silences every ring and empties the pool; the water stays and stills. **Personal settings for the whole instrument,** a second card on GLOBAL (ARP flips between the two): STAY
(how long a struck ring stays shown: short 30 dB, auto 40, long 60, or hold until cleared; it rules the bowls in the pool, and the bars on the bars picture take it as 3/4 or 3/2 of their time), WAVES (calm, normal, strong, wild: how high the water rises, and how lively the sand grains are shaken), LOOK (teal, ink, sand: the colours of every screen of every page, by one table of twelve colours per look, the header and the status line included) and NOTICE (how long a note stays on the hint line, on every page: 1.8 s, or 3.6 s). Holding ARP for 0.7 s on that card puts all four back as they came (the notice says SETTINGS RESET); on the first card a held ARP still opens the ARP page. They are one saved
byte (the old pad of the settings: a 3.6 blob reads as the defaults, and noise comes out legal) and need no RAM. The decay picture keeps the ring's real time on purpose. **An installer that needs nothing set up:** `web/fm1install.js` installs from
a web page over Web MIDI (Chrome or Edge on a computer, no Python, no driver, no terminal); the page shows four steps (Connect, Check, Install, Done) with the one you are in marked and the failed one marked in red, a checklist before it looks for the FM-1, a list of the stages while it writes, and what to try first when it is done; the release attaches `fm1-install-3.7.0.html`, one page with the package inside; the
same module is on the branch `emulator` for a site (`fm1install-3.7.0.js`, which fetches `dinghy-3.7.0.fwsc` from there and checks its size and SHA-256); `tools/fm1_install.sh` is
the one command for a Mac or Linux terminal (it makes its own Python environment on the first run). **A one-command release:** `sh tools/release.sh 3.7.0` checks (main, a clean
tree, the changelog entry, SM_VERSION, the tag), asks once, pushes, waits for the package, checks its hash, prints the RAM that is free, looks for the emulator and installer files
on the CDN and installs. The release workflow's two jobs both write the branch `emulator`; `tools/publish_branch.sh` tries again when the other was first. **Tests:** `setui_test.c`
draws 337 screens, and the same pages again in the ink and sand looks (STAY lifetimes, the splash height by WAVES, the contrast of each look, the notice time, CLEAR, the second GLOBAL card, the guard), `sand_test.c` the sand under WAVES, `setapp_test.c` 180 checks, `web_test.mjs`
130 (ENV clears the bells, the settings card, the reset, LOOK recolours the header, the page and the status line, saved and loaded again, HOLD keeps a bowl 30 s, the notice lasts twice as long), `web_install_test.mjs` (the protocol on a simulated FM-1, the page itself, parity
with `tools/fm1_install.py` and with the real 3.5.0 package), and shell tests for the installer, the release and the publish script. **The guides:** `docs/USER-GUIDE.md` is one user guide for the whole firmware (install, the first minute, every page, what people do most, the settings, standby and saving, trouble, words), made by `tools/gen_userguide.py` from the same tables as `docs/FM1-BUTTONS.md`, which now has the personal settings card and a page that shows the three looks side by side (30 pages). **Not checked:** an FM-1 (the install of 3.5.0, 3.6.0
or 3.7.0 on a real unit; Web MIDI in a real Chrome or Edge, which has the SysEx permission prompt; how long a frame takes on the chip with the guard); the CDN's own caching of a new branch file.

## 3.6.0 (SET-MAKER, POOL: one pool of water, a bowl in it for every ring that sounds)

**The bowl page is now one pool, and it reacts to every sound.** The second picture of EDIT no longer shows one bowl in section beside a round bowl and a row of small ones.
It is a pool of water, 224 by 116 pixels across the page, still at rest and empty. **Every ring that sounds puts its bowl in the pool:** the bowl grows there when the ring is
struck, stands beside the others in the order they were struck, rocks and wobbles and throws up drops while it rings, and shrinks out when the ring has died away, the others
closing up, so only the rings that sound are shown (eight at most; if they are too many they are all drawn smaller to fit). **The water is one body for all of them:** a
strike drops a splash above its bowl and, while it rings, two places there are pushed at the rates of the ring's partials, so the ripples of the rings cross and meet over the
whole pool, as strong as each ring still rings; the damping follows the longest decay among the rings that sound, and when all are silent the water settles and the simulation
stops. The bowl is drawn from the same numbers as the site's bowl (width from the pitch, depth from the decay), the SIZE, time and partials of the ring under the cursor are
under the pool, and in the exhibition the pool shows the bowls of the rings a piece strikes with the title on the one struck last. **Smaller:** the wave step is now stable for
the finest ripples (3/8 where it was 1/2 of the neighbours, so they die), and the driven places are kept off the walls, where what is written is never stepped and would have
stayed. The screen's strip canvas is 240 by 112 (it was 240 by 80) for the pool, 26 KB of the pool of memory more; the water is 26 KB (it was 46 KB with its map), RAM is
a little lower (the build report of the release has the exact figure). `tests/setui_test.c` draws 300 screens (rest: no pixel changes in 2.5 s and one flat colour; one
strike puts one bowl in and every quarter of the pool moves; the bowl leaves and the water stops and is flat again, 0 pixels differ from rest; a second strike moves it again; a chord
of three is three bowls inside the pool; rings struck one by one stand in the order struck; a short ring's bowl leaves while a long one stays and moves to the middle; twelve
rings at once are eight bowls and all gone later; the page redrawn keeps its bowls), `tests/web_test.mjs` runs 106 checks (the pool at rest and empty, a ring struck puts its bowl in and
moves the water, then the bowl is gone and the pool is the plain picture again). **Not checked:** an FM-1; how long a frame takes on the chip (about 6,700 places stepped two or
three times and the pool drawn every 50 ms while a ring sounds); how the pale water reads on the real screen. The row of small bowls (3.2.2) and the big bowl in section are gone.

## 3.5.0 (SET-MAKER, WATER: a bowl that ripples, a decay picture with a cursor)

**The two pictures that moved by themselves now move with the sound.** (1) *The bowl* (EDIT's second picture): the round "plate" beside the bowl in section is
now a surface of water, a simulated ripple tank (two 96 by 96 `int16` height fields stepped with integers every 25 ms, the rim reflecting). At rest it is perfectly still,
the section bowl too, and nothing breathes or rocks by itself. A strike drops up to five smooth bumps on the water and, while the ring sounds, three sources go on
whose frequencies come from its pitch and partials, so ripples cross the whole bowl, bounce off the rim and cross each other, as strong as the ring still rings and for as
long as its decay time (the damping follows it). Then the water settles and the simulation stops (3.5 s after the ring has died away, in the test). The water's
middle row is the surface of the bowl in section, and the small bowls of the strip rock only while their ring sounds. The sand figure is not on this picture any
more (SAND still shows it). (2) *The decay picture* (the third): when the ring is struck a cursor runs along its time axis at real time, what it has passed dimmed to a
third and a bright head, three pixels wide, on each partial's row; only the columns that changed are drawn each 50 ms. Struck again it starts over, and when the time is up
it is the plain picture again. Both pictures are drawn by the same code on the FM-1 and in the browser. **Smaller:** the 92 KB map of the plate's modes is gone, so the
pool in use falls by 46 KB, RAM falls by 12 bytes (the build report of the release has the exact figure) and the web build is 85 KB smaller (321,806 bytes). `tests/setui_test.c` draws 296 screens
(rest: no pixel changes in 2.5 s; every quarter of the round bowl moves after a strike; it settles and stops; a second strike moves it again; the decay picture at rest, struck,
1.5 s later and plain again), `tests/web_test.mjs` runs 107 checks (the bowl still at rest, drops, waves, plain again). **Not checked:** an FM-1; how long a frame takes on the
chip (about 9,000 cells stepped two or three times and 9,216 pixels shaded every 50 ms, only while a ring sounds) and whether the main loop keeps its other work in time.
If it does not, the steps a frame are capped at three and can be cut to one. The site's bowl studio is unchanged (the still pictures).

## 3.4.0 (SET-MAKER, KEEP: record, overdub, eight slots)

**A fourth page under the voice's tab, KEEP: it keeps what you play.** Hold the ARP button once more: ARP, STEPS, SHAPE, KEEP, back (the page picker has it last, the
twentieth place, so a start page saved by an older release keeps its page). (1) *Record:* REC waits for the first key (it blinks), the take begins with that key, and
the second press of REC ends it: the loop is as long as the take took (a quarter of a second at the least, 65.5 seconds at the most) and plays at once. A take is each
key or MIDI note down and up with its velocity and its time in milliseconds, up to 4,090 events. (2) *Overdub:* REC again while it loops puts the notes you play into the loop
where you play them; ARP tap undoes the last pass (one level); held FX forgets the take; PLAY stops and starts the loop; K1 sets the level the loop plays at, a tenth to the whole of the velocity played.
A key you hold is yours: the loop does not strike over it. (3) *Eight slots:* SELECT chooses one (a filled box holds a take), SEL loads it, ENV keeps the take in it
(a slot in use, or a take not kept yet, asks you to press again). A save waits until nothing sounds and the clock is stopped, because the flash erases with the
interrupts off; the screen says SAVES WHEN QUIET. A slot is a whole flash slot of the platform (16,372 bytes, one write, the header last; a cut or damaged slot is refused on loading), read once when the page opens to show what it holds.
What a loop plays is what the FM-1 is now (the set, the free mode, a chord, HOLD, the arpeggio) and it goes out over MIDI as the keys do. It keeps its own time in milliseconds
and is **not locked to the clock**. The panic and the standby stop the loop and keep the take; a loop that plays counts as activity for the sleep and the exhibition. The settings did not grow; the take
and the slot being read are in the pool. Three new symbols (a tape, a record ring, an undo arc); the new code is `firmware/src/setkeep.h` (the logic, no platform in it), `setui.h`, `setlights.h` and
`dinghy.c` (notes are taken at the one place every note passes, `MIDI_NOTE`). `tests/keep_test.c` has 81 checks (recording, loop, wrap, a late poll, a held key, level, overdub, undo, a
65.5 s take, a full take, the panic, the slots saved, loaded, damaged and failed, and a fuzz of 160,000 operations against the invariants), `tests/setui_test.c` draws 286 screens (8 KEEP screens, 13 notices, the picker at twenty places)
and `tests/web_test.mjs` runs the real main loop through 105 checks (21 new: the page by ARP held, REC and PLAY and their lights, the loop heard through MIDI out, level, overdub, undo, panic, save, clear and load).
The web build limit went from 400 to 448 KiB (the emulator grew by 16 KB). **On the site** the slots live in the page's memory and are lost when the page is reloaded. **Not checked:** an FM-1; the real flash and RAM figures
(the build report of the release has them; RAM was 568 bytes from full in 3.3.0, and KEEP costs about 130); how the save sounds when a note is struck at the moment it starts; how a loop keeps time over minutes on the device's clock.

## 3.3.0 (SET-MAKER, SHAPE: Euclid, chance, rolls, an accent that drifts)

**The step sequencer gets a third page, SHAPE.** Hold the ARP button once more: ARP, STEPS, SHAPE, back (the page picker has it after STEPS). SHAPE does not add
notes; it changes which of STEPS' steps sound and how. (1) *Euclid:* K1 sets a number of hits spread as evenly as they can go over the pattern's length (3 in 8 is
x..x..x., 5 in 8 is x.x.xx.x), K2 spins the ring round; while hits are on they decide which steps sound in place of the drawn rests (the places and accents stay as
drawn, and hits 0 gives the drawn pattern back). (2) *Chance:* ALGORITHM sets the step under the cursor to always, 3 in 4, half or 1 in 4; the dice is thrown once for a
step. (3) *Rolls:* SEL makes a step roll, K3 sets 2, 3 or 4 strikes inside it, the later ones softer; each is the same ring struck again. (4) *Accent every:* K4 puts an
accent on every 2nd to 9th step, counted on its own, so against a pattern of another length it drifts. ARP is unchanged. ENV's light on this page says that the step
under the cursor does not sound now. The settings grow by 24 bytes at their end (1,284 to 1,308); settings saved by 3.0 to 3.2.2 are read as they are and SHAPE starts
as nothing, and a saved start page keeps its page (FX, GLOBAL and HELP are one place on in the picker). Two new symbols (a ring with three beats, a roll). The new
code is in `firmware/src/setrhythm.h` (the logic), `setrhythm_run.h` (the runner), `setapp.h` (the bytes and `set_read`), `setui.h`, `setlights.h` and `dinghy.c`.
`tests/rhythm_test.c` now has 3,709 checks (the Euclidean masks against known rhythms and the even spread of every hits and length, every roll over six rates, five
swings and nine gates), `tests/rhythm_run_test.c` 82 (the engine tick by tick against the real voice: Euclid with drawn rests, chance over 400 steps, rolls of 2, 3 and
4, softer strikes, the dice thrown once for a rolling step, the let-gos), `tests/setapp_test.c` 165 (old and new settings blobs, the start page), `tests/setui_test.c`
draws 264 screens (3 SHAPE screens, two notices, the picker at nineteen places) and `tests/web_test.mjs` runs the real main loop through 84 checks (11 new: the page by
ARP held three times, each knob, SEL, the lights, the pattern sounding, held FX, the settings kept at the next power-on). **Not checked:** an FM-1; the real flash and
RAM figures (the build report of the release has them; RAM was 616 bytes from full in 3.2.2); how a roll of four sounds at the fastest rate on the device.

## 3.2.2 (SET-MAKER, a row of small bowls, a start page and a sleep, a build report)

**The bowl picture gets a row of small bowls (and the exhibition plays on it), GLOBAL gets a start page and a sleep, and every release carries its
sizes.** (1) *The row of small bowls* replaces the counter (4/12) in the title row of the bowl picture (the second picture of EDIT). Under the picture there
are nine small bowls at most, the set around the cursor, each as wide as its own ring's bowl, the one shown marked with a bar, and a thin line under them
that shows where this window is among all the rings. Each small bowl rings when its ring is struck, as the big one does (a key, a track, the arp, MIDI,
the exhibition): the rim wobbles, the water ripples, a drop or two is thrown up, all dying away over that ring's own decay time. In the **exhibition**
the first piece, and every odd one after it, is shown on this picture: the row is the piece's own rings, lowest pitch first, and the big bowl follows the ring
struck last (it moves to another ring at most every 1.2 s, because the plate is made again at each move); the even pieces show the sand as before.
(2) *GLOBAL has two new settings on its last row.* **START** (SELECT turned) is the page the FM-1 opens on at power-on, any of the eighteen of the page
picker (MAKE as it comes). **SLEEP** (OCT- and OCT+, which are the banks of keys on every other page) is how long the FM-1 must be left alone before the
screen goes to the standby by itself: off, 1, 2, 5, 10 or 30 minutes. It counts from the last touch (a key, a button, a knob, MIDI) and does not begin while
anything plays, sounds, the clock runs or the exhibition plays; the first touch wakes it and only wakes it, as after GLO held. Both are saved with the settings
in two bytes that were spare, so nothing else moved: settings saved before read as MAKE and never. (3) *A build report.* `tools/build.py` writes
`build/BUILD-REPORT.txt`, three lines (flash image, RAM, pool: used, size, free), and the release publishes it next to the package, so the real margins can
be read after each build. The new code is in `firmware/src/setbowl.h` (the small bowls, the window, the exhibition's rings), `setapp.h` (the two settings and
`sleep_due`), `setui.h` and `dinghy.c`; on the computer's compiler the code grows by about 6.7 KB and RAM by 16 bytes (the exhibition's list of rings, 188
bytes, is in the pool). `tests/setui_test.c` draws 258 screens (5 new) and checks the window of bowls (3, 17 and 188 rings), that the counter is gone from the
bowl picture and kept on the others, that a struck ring moves its small bowl and that it is still again after the decay, that the exhibition's row is the
piece's rings, once each, lowest first, and that the big bowl waits and then follows the ring struck; `tests/setapp_test.c` checks the two settings, their
limits and the sleep's clock across the 32-bit turn (146 checks); `tests/web_test.mjs` runs the real main loop through 73 checks (14 new: START and SLEEP
set on GLOBAL, saved, the next power-on opens on the page, the screen stays on at 52 s, a touch starts the quiet again, it shuts at a minute and a touch
wakes it, it never sleeps as it comes, the exhibition begins at a minute of quiet on the bowls, draws the row and sounds, and a touch stops it).
**Not checked:** an FM-1 (the row is drawn every frame while a bowl rings and every fourth frame otherwise, about 8,000 pixels each time on top of the big
bowl and the plate: how long that takes the chip, and whether it ever starves the audio block, is unmeasured; the size of the small bowls and their drops
on the real panel; whether the sleep's minutes feel right); the flash size and the pool of the real build (BUILD-REPORT.txt will say).

## 3.2.1 (SET-MAKER, cuts and a living bowl)

**Cuts can be taken back from the keys of the Correction way, and the bowl picture moves.** (1) *SEL held 0.7 s on MAKE, in Correction,
takes every cut back* (the notice says CUTS TAKEN BACK, or NO CUTS TO TAKE BACK when there were none). FX held had always done this, but nothing on the
screen said so and FX also leaves the page when tapped; the cut count now carries a small note, HOLD SEL: UNDO, for as long as there are cuts. A
tap of SEL still cuts every ring that needs it, now when the button is let go (as on TONE) so that a hold is not also a cut; SEL held with a key
does what it did on the other pages. The other ways are untouched. (2) *The bowl* (the second picture of EDIT) was a still drawing. It is now
drawn from the same numbers, but it moves: **at rest** the water in it rocks slowly and the plate beside it breathes (the parts of the plate that
move rise and fall, each partial's mode at its own slow rate, with lines of equal height running over it; the sand lies where it lay, as on the site);
**struck** (a key, a track, the arp, MIDI: any strike of the ring shown) the rim wobbles in and out, ripples run over the water, drops are thrown up
out of it in high arcs and fall back, and the plate moves faster and wider, all dying away over the ring's own decay time (the TIME under the picture, as
DECAY sets it) as a square, so it is gone at the end; a low ring wobbles slower than a high one. Every ring remembers when it was struck, so a ring struck
while another is shown is still ringing when you go to it. **When the ring changes** the bowl grows or shrinks to the new one in about half a second and
the SIZE number runs with it. The bowl's size and depth and the plate's sand are the site's (the test compares every pixel of the sand with the site's
drawing); the motion is the FM-1's own, so the site's bowl studio does not move. The new code is `firmware/src/setbowl.h` (about 270 lines, integers
only, no 64-bit arithmetic); the plate's per-partial maps (ten bytes a pixel, 92 KB) are in the pool, so RAM grows by about 90 bytes and the code by about
6.5 KB on the computer's compiler. `tests/setui_test.c` draws 253 screens (17 new) and checks the sand against the site, the bowl against the still bowl,
the envelope, that the water and the plate move at rest and the sand does not, that the rim moves when struck and is still again after the decay,
that a bowl grows and shrinks to the next ring, that a ring struck while another was shown rings when shown, and that the mark appears with cuts and goes
without; `tests/setapp_test.c` checks taking the cuts back (134 checks); `tests/web_test.mjs` runs the real main loop through 59 checks (14 new: the mark,
SEL held, a tap still cuts, FX held still clears, the bowl is never one picture, the plate moves, nothing is in the air at rest, a struck ring throws drops up,
the air is clear again). **Not checked:** an FM-1 (the plate is drawn every other 50 ms frame, about 9,000 pixels each time, and the bowl every frame:
how long that takes the chip, and whether it ever starves the audio block, is unmeasured; the drops' size and speed on the real panel; whether the
hold of SEL is comfortable under the thumb); the flash size and the pool of the real build.

## 3.2.0 (SET-MAKER, motion)

**The screen moves a little, slowly.** (1) *A struck ring ripples.* When any ring is struck (a key, a track, the arp, MIDI) a spot of teal runs out
along the rule under the tab bar from where that ring sits on the pitch strip, and fades in under a second; up to four at once, on every page.
(2) *Pages are rubbed out.* Going to another page, or to another picture of EDIT, rubs the old page out from the left with a thin teal edge in six
steps of 22 ms before the new page is drawn; the same page drawn again does not wipe. (3) *The start-up bell rings.* Three rings go out from the
bell while the bar fills. (4) *The standby shuts like a shutter* from top and bottom to a thin line, in 0.4 s, then the standby page; a touch
during it wakes the screen as before. (5) *The waterfall* dims as its rows age (the oldest is a little over half as bright) and a strike leaves a
small tick at both edges of its row. (6) *The orbit* has a faint arm that turns once in twelve seconds, and a struck ring sends a ripple out
from the place of its first partial. The strikes are read from the voices' own event queue, so the ring, the arp, the tracks and MIDI all show
the same; every step is one small call from the main loop that returns at once (nothing waits). RAM grows by about 116 bytes and the pool by 80
(the real figures come from the GitHub build). The test draws 236 screens (12 new, among them each step of the ripple, the wipe, the bell's
rings and the shutter) and `tests/web_test.mjs` runs the real main loop through 45 checks (11 new: the bell's rings move, a key lights the rule and it
is plain again, a page change is wiped from the left, the standby is a shutter). **Not checked:** an FM-1 (how fast the screen takes a 40-column
fill, whether six steps of 22 ms look smooth or jerky on its panel, the backlight at the end of the shutter); the flash size of the real
build (the code grew by about 5 KB on the computer's compiler); Safari, Firefox and a phone for the browser panel.

## 3.1.0 (SET-MAKER, see it)

**Two more pictures of what sounds, and the FM-1 in a browser.** (1) *WATERFALL,* the seventh picture on EDIT (press EDIT again after the
scope): the live spectrum laid down one row every 50 ms and scrolling away, newest at the top, four seconds in all. A struck ring is a line that
thins as its partials die; two rings are two sets of lines. ENV freezes it, as on the scope (again: let it run). (2) *ORBIT,* the eighth
and last: a pitch wheel with one orbit for every octave (the highest outside) and the note round it, C at the top. Each partial that sounds is a
dot where its pitch falls, larger and darker the louder it is, and it fades for about a second after it is gone; the bell and the partial counts
sit under it. EDIT once more is back at the bars. (3) ENV's light is now on while the scope or the waterfall is frozen; the button reference
has said so since 3.0, but the light did not do it. (4) *The FM-1 in a browser.* The release also builds the app's own main loop
(`firmware/src/dinghy.c`, unchanged for the chip) as WebAssembly, with a host in `firmware/web/` that gives it the screen, the keys, the
buttons, the knobs, their lights, a store for the settings and the sound: `web/fm1emu.js` is a one-file module that mounts it as a panel in
any page (three looks, the computer's keys, a MIDI keyboard, the settings kept in the browser). The workflow's new `emulator` job builds and tests
it and publishes `fm1-<version>.wasm` and `fm1emu-<version>.js` to the branch `emulator`. The 3.0.2 fix (EDIT no longer blank when the left-out set
is empty) is in this release; 3.0.2 was not pushed on its own. The two pictures' buffers (about 10 KB) are in the pool, so RAM grows by about 20
bytes. The test draws 224 screens (11 new) and `tests/web_test.mjs` runs the real main loop through 34 checks: start-up, every EDIT view
with every knob in every way, the new views with a key sounding, the freeze and its light, standby and wake, the sound, the saved settings.
**Not checked:** an FM-1 (the new pictures, the standby, the backlight); Safari, Firefox and a phone's touch for the browser panel (Chrome on a
computer only); the new workflow job on GitHub; the panel's layout is a drawing of what the FM-1 has, not a photograph of it.

## 3.0.2 (SET-MAKER, the empty set)

**EDIT no longer goes blank.** The ARP button's quick tap on a normal page hears what the set left out (the keys then play the rings the set
dropped). When the set left nothing out (for example every chip kept), that left an empty list: the keys had nothing to play and the EDIT
page drew only an empty ring. The tap now says NOTHING LEFT OUT and keeps the set, a saved "left out" with nothing left out is turned off when
the settings load, and an empty EDIT page says THE SET IS EMPTY and PRESS HOME TO MAKE. A new check in tests/setapp_test.c covers it. This is the
one way I found by reading and by drawing every screen to make EDIT blank; it has not been seen on an FM-1.

## 3.0.1 (SET-MAKER, on and off)

**A start-up screen and a standby screen.** At power-on the FM-1 shows the bell, SET-MAKER, the version and a bar of eight segments for 1.8 s
(any touch ends it and acts as usual). Hold GLO for 0.7 s and it goes to standby: the sound, the loops, the rhythm and the clock stop, the
lights go out, the screen goes dark and, on the FM-1, the backlight is switched off (the SMK-37's has no switch). Any new touch (a key, a
button, a knob, a MIDI message; not the clock) wakes it, and only wakes it. A change is saved before it sleeps for good, so switching the FM-1
off from the standby loses nothing. GLO's tap, which opens GLOBAL, now acts when it is let go. The settings are not reset (version 10 as in
3.0); the standby is not saved. 213 screens are drawn by the test (the start-up at three points of its bar, and the standby). The FM-1's
backlight switch (one pin, PA2, active low, a helper in hal/ that writes inside the key scan's lock) and the wake are not run on an FM-1 yet.
New check: tests/hal_rule_check.py runs the build's register rule (nothing outside hal/ touches a register) without the JieLi compiler.

## 3.0 (SET-MAKER, rhythm)

**The set plays itself on the clock, the whole keyboard plays, and K3 answers.** (1) *Rhythm,* two new pages under the voice's tab, reached
by holding the ARP button for 0.7 s (hold it again for the next page, again to go back) and from the page picker. **ARP** is an arpeggio:
the keys you hold are the notes, walked up, down, up and down, as played or at random, at a quarter down to a thirty-second of the clock, over
one to four ranges, with a gate (an eighth to the whole step, or the ring rings out), swing, and a hold that keeps it going when you let
go. **STEPS** is a sixteen-step sequencer: each step a rest or a note, its place up the set's list (0 to 24), an accent, a length of 1 to 16, the
same rate, gate and swing, a dice that throws a new pattern, the lowest key you hold as the base, and a WRITE mode (REC) in which the keys
you strike write the steps. The first key (or PLAY on STEPS) starts the clock if it is stopped and stops it again when the rhythm stops. The
pitch rule holds: in the set mode a note is a ring of the set's own list, exactly as measured; only the free mode moves pitch, in semitones.
The mode is off whenever the FM-1 starts, and F3 + G5 together, a new set and a stopped clock all silence it. (2) *The whole keyboard.* Until
now only the keys at the left, as many as the set has rings, played; the rest were silent. A new HANDS row, KEYS (K4), is WHOLE by
default: every key past the set's end plays the set again from its start, each ring exactly as measured. SET brings back the old behaviour.
Track keys, the key lights and the rhythm follow the same rule. (3) *K3.* Every turn now says BRIGHTNESS and the percent on the screen, and
ARP (the range) and STEPS (the gate) keep K3 for their own job. The button reference and the guide have the two pages (24 cards); eight
new symbols (arpeggio, steps, gate, swing, accent, rest, dice, write), 107 in all; the page picker has eighteen pages.
Behaviour that changed: **the saved settings are reset once** (the settings' version is 10: the rhythm's 24 bytes and the keys row are
new); the ARP button's old job (hear what the set left out) now acts when it is let go, as the FX button's does.
`tests/rhythm_test.c` (3,641 checks) tests the arithmetic and patterns; `tests/rhythm_run_test.c` (57) runs the engine tick by tick against the
real ring voice. RAM: 196 bytes more in what the chip rules measure, and about 50 in `dinghy.c`, which that measure leaves out. Not run on an FM-1.

## 2.9 (SET-MAKER, hands)

**KNOB 3 is no longer the volume, and the keys learn to hold, to chord and to glide.** (1) *K3.* Until 2.8 KNOB 3 was a software level
on most pages, which duplicated the panel's MASTER knob. Now, on every page where it has no job of its own (MAKE, TONE, EXHIBITION,
TRACKS, LANES, the pitch map, the keyboard, LABEL), K3 is the brightness: the filter's cutoff, the same one VOICE's K3 turns (with
the filter off, turning it down closes a low-pass from fully open). The software level moved to GLOBAL: ALGORITHM turns it, and a bar
beside the click shows it. (2) *HANDS,* a new page (a tap of LFO now goes VOICE, LFO, TOUCH, SCULPT, HANDS, then back): **hold**
(a key let go keeps ringing, the next press lets it go; ENV lets all go), **chords** (in the set mode a key also sounds the rings next
to it in the set's own list, each exactly as measured; in the free mode, semitones above it: a fifth, an octave, major, minor,
suspended, two sevenths) and **glide** (the free mode only: a key slides to its pitch from the note before it, a thirtieth of a
second to two seconds). The pitch rule holds: a ring's pitch is never moved in the set mode, by a chord or by anything else.
The page picker has sixteen pages (four rows of five); the tab bar is still eight, and HANDS sits under the voice's tab. Four new
symbols (hands, hold, chord, glide), 99 in all. The button reference and the guide have a HANDS card and say K3 is the brightness.
Behaviour that changed: **the saved settings are reset once** (the settings' version is 9: HANDS' 4 bytes are new); TONE's held FX no
longer resets the level.
With hold, chord and glide off the sound is bit for bit what 2.8 made (the engine of 2.8 and of 2.9 were run side by side over
1,500 blocks of random strikes using every 2.8 option, and gave the same samples). `tests/hands_test.c` (150 checks) tests the
chord tables, the hold's moments, the voice tags and the glide in the engine. RAM: 344 bytes more in what the chip rules measure,
and 384 for the chord tags and a little state in `dinghy.c`, which that measure leaves out. Not run on an FM-1.

## 2.8 (SET-MAKER, touch)

**The screen as an instrument.** Two new pages and a destination, all on top of the set. (1) *TOUCH.* The FM-1's keys have no velocity
and no pressure, so the touch is made of what a hand can do on a switch: the speed of playing becomes the strike's velocity
(dynamics), a soft strike darkens the ring by holding back its higher partials (hardness), a held key opens one partial after
another (bloom), and no two strikes are the same (life: each partial's level and decay, and the tuning of every partial but the
ring's own pitch). SEL is the STRUCK preset, ENV the BOWED one. (2) *SCULPT.* Eight drawbars, one for each partial of a ring, that
change a bell while it rings, on everything that sounds: 0 mutes, 8 is the ring as measured, 10 is 6 dB up. A slope tilts the whole
ring, a light lifts a few neighbouring partials and lowers the rest, and the eight bars on the screen are the live levels, so they
move with what you play. (3) *Sweep,* a fifth destination for each LFO: it moves the light along the partials.
Buttons: a tap of LFO now goes VOICE, LFO, TOUCH, SCULPT, then back to where you were. On TOUCH the knobs are dynamics, hardness,
bloom and life; on SCULPT the slope and the light's place, depth and width; K3 is not the level on those two pages. The page picker
has fifteen pages (three rows of five); the tab bar is still eight, and TOUCH and SCULPT sit under the voice's tab.
Behaviour that changed: **the saved settings are reset once** (the settings' version is 8: the touch's 16 bytes are new); each LFO's
destination row has a fifth value (in the set mode the pitch is still passed over).
With everything at its start (no dynamics, hardness, bloom or life, every drawbar as measured, no slope, no light) the sound is
bit for bit what 2.7 made: the engine was compared with 2.7's over 1,500 blocks, and a ring's own pitch partial is never retuned, in
any setting.
New: `firmware/src/settouch.h`; the strike's touch, the bloom and the drawbars are in `ringsynth.h`; `tests/touch_test.c` (914
checks: every gain against its formula, the drawbars, the slope and the light, the dynamics' table, the hardness, the life over forty
strikes, the bloom block by block, the glide with no click, the sweep LFO); `tests/voice_test.c` now 381 checks; 8 new symbols (95);
182 screens; two new cards in the button reference (21). About 0.4 KB more RAM (94,796 of 98,304 bytes by the host compile of the
build rules). Built and tested on a computer, and the release workflow does the JieLi build. Not yet run on an FM-1: how the
dynamics from the speed of play feel on the keys, whether the bloom and the life are musical, how the drawbars and the sweep sound
on a ringing bell, how closely the screen's bars follow the sound, and the processor load with every voice on are all unchecked.

## 2.7 (SET-MAKER, voice)

**An instrument you can play.** Two new pages and a mode, behind the LFO button. (1) *The envelope.* Attack from none to 2.5 s,
sustain (a held key can hold like an organ's, or ring as the bell does, or anything between), release from 80 ms to 10 s. (2) *A
resonant filter* on everything that sounds: low-pass, band-pass or high-pass, 12 dB an octave, 32 cutoff steps from 100 Hz to
16 kHz, eight resonances. (3) *Two LFOs*, each 0.05 to 20 Hz or on the beat at the transport's tempo, in five shapes (sine,
triangle, square, falling saw, steps), sent to the level, the cutoff or, in the free mode, the pitch. (4) *A free mode.* The 27
keys become the semitones of one ring you choose, the wheel bends it by 2, 7 or 12 semitones, OCT- and OCT+ are octaves. The sets,
MAKE, the label, the tracks, the loops and the exhibition keep the pitch rule and the bell's own envelope: the free mode is a
switch you throw (VOICE, SEL), and the status row shows it.
Buttons: a tap of LFO is VOICE, again LFO, again back to where you were; **HELP moves to LFO held for 0.7 s.** On VOICE the knobs
are attack, release, cutoff and resonance; on LFO each LFO's rate and depth; the level knob is not on those two pages. The page
picker has thirteen pages, the tab bar eight.
Behaviour that changed: **the saved settings are reset once** (the settings' version is 7: the voice's 20 bytes are new); a tap of
LFO no longer opens the help; OCT- and OCT+ are octaves while the free mode is on; the help's hidden-chords card has ten lines.
With everything off (the defaults) the sound is exactly what 2.6 made: `tests/ringsynth_check.py` still passes and
`tests/voice_test.c` checks that the filter and the LFOs leave the sound bit for bit as it was.
New: `firmware/src/setvoice.h`; the envelope and the bend are in `ringsynth.h`; `tests/voice_test.c` (379 checks: the envelope's
times, the bend, the free mode's ratios against 2^(n/12), the LFO rates and shapes, the filter's response against its formula for
every type and its stability at all 768 settings); `tests/chord_test.c` now 1,257 checks; 22 new symbols (87); 165 screens; two new
cards in the button reference (19). About 0.4 KB more RAM (94,368 of 98,304 bytes by the host compile of the build rules). Built
and tested on a computer, and the release workflow does the JieLi build. Not yet run on an FM-1: how the filter and the LFOs sound
on the chip, the processor load with the filter on (the load bar will show it; the voices' partial budget backs off by itself when
it runs high), how the free mode feels under the fingers, and whether the new symbols read well on the panel are all unchecked.

## 2.6 (SET-MAKER, the room)

First release of this fork on GitHub. Versions 2.0 to 2.5 below were internal builds and were not published.

**New**

- **The beat.** With a ring pinned (SEL held 0.7 s), the pitch map and the keyboard show, beside the interval, the beat between the ring under the cursor and the pinned one, in Hz to a tenth: how often a second their nearest loud partials wobble against each other. A grey symbol with no number means no two partials are within 20 Hz.
- **A fifth track.** The rings none of the four collected sets kept, played as they were measured (no cut), with its own level, mute, solo and lane on TRACKS, LANES and the keys. It is empty when the four sets keep all 200 rings, as Ordering does as it starts. A solo on an empty track silences nothing.
- **Set codes.** One way's settings as a few bytes with a checksum, in text as `SM1-...`, the same on the site and on the FM-1. Over USB MIDI the FM-1 answers HELLO, GET (the working way's code) and PUT (a code in: that way becomes the working way). `docs/setcode/setcode.ts` is the site's twin, for Copy, Paste, Send and Get on the four Make pages.
- **Exhibition mode.** GLOBAL's ENV switches it on. After a quiet minute (no key, button, knob, MIDI message other than the clock, or set code, and nothing you started still playing) the FM-1 plays the collected sets in the exhibition's listening modes, one piece after another, five modes in turn, with six seconds of silence between pieces, in the sand view. The first touch stops it, gives the page back and only wakes the FM-1.

Pitch is untouched by all four: a key never bends a ring.

**Changed**

- The saved settings are reset once (settings version 6: a fifth track's level, mute and solo, and the exhibition switch are new), so the ways, collected sets and effects come back as they start.
- GLOBAL's rows move up a little to make room for the exhibition row. The left-out symbol is a ring of eight dots.
- The lanes' "together again" can count five lengths and read very large.
- MIDI messages other than the clock now count as a touch for exhibition mode.

**Under the hood.** `firmware/src/setbeat.h`, `setcode.h`, `kit_setcode.h`, `setdemo.h`; `tests/beat_test.c` (148,270 checks), `setcode_test.c`, `setcode_check.py` and `.mjs` (52 and 31 checks, the C under sanitizers), `demo_test.c` (46); 65 symbols (a beat and the exhibition's); 148 screens. The release workflow runs the new tests, and Node 22 for the site's twin. About 1.7 KB more RAM (93,964 of 96 KB, by the host compile of the build rules).

**Status.** Built by the release workflow with JieLi's compiler and SDK; the build rules passed. Not yet run on an FM-1: the SysEx path over a real USB cable, the main loop's wiring of exhibition mode, how the beat and the new symbols read on the panel, and how a first touch feels are all unchecked.

## 2.5 (SET-MAKER, symbols)

**Less to read, more under the buttons.** Every page is redrawn as symbols and numbers: 63 symbols (16 by 16) and a tiny type
for ratios, one frame for all pages (seven tabs, the page's symbol and count, six chips for what the knobs and SEL and ENV do,
and a status row with the bank, the MIDI channel, play and load), and notices of two words at most. The LABEL page keeps its
running text, word for word as the site writes it. Hidden features, with no new buttons: HOME held and SELECT turned is a page
picker; SEL held and a key puts the cursor on that key's ring; SEL held for 0.7 s pins a ring, and the pitch map, the
keyboard and the scope's tuner measure the others against it (a ratio such as 3:2, or cents); OCT- and OCT+ together go back to
the first bank; the lowest and highest key together are silence; EDIT held is the scope and SEQ held is the lanes; ENV freezes
the scope. Behaviour that changed: HOME, EDIT, SEQ and, where it strikes a ring, SEL act when let go (a few tens of
milliseconds later); the help is four cards of pictures; the notices are shorter. New: `tools/gen_glyphs.py`,
`firmware/gen/glyph_data.h`, `firmware/src/setglyph.h`, `setchord.h`, `setinterval.h`, `tests/chord_test.c` (and its step and the
symbol check in the release workflow), 136 screens in `tests/setui_check.py` (all eleven picker places, all fifteen notices,
eleven GLOBAL states), `docs/FM1-BUTTONS.md` with a picture card for every page (`tools/gen_buttons.py`). The page picker's tab row now follows
the pick, and Ordering's K1 chip shows the tolerance symbol (the knob sets the width row), not the duplicates symbol. About 84 bytes more RAM (92,228 of 96 KB). Identity FM-1_949.

## 2.4 (SET-MAKER, the tools)

**More of the FM-1 in use.** Four pages and the panel's lights, with no new buttons (each sits behind "press again"):
HOME again gives the PITCH MAP (every ring of the way on one pitch scale, the set, the sounding and the left out told apart, the
bank's keys marked) and again the KEYBOARD (the 27 keys with the ring each reaches, lit as they sound); SEQ again on the tracks
gives the LANES (the four loops side by side with their playheads and the step where they meet again); EDIT's sixth view is the
SCOPE and TUNER (20 ms of the output as a wave, its peak, and the loudest ring against its nearest note, or against the way's
target and tolerance). The key lights now say something: dim when the key has a ring, full while that ring sounds (held,
ringing out, or struck by a loop), and SEL and ENV, which had no light, show a state of the page. The help text covers all of it.
Behaviour that changed: a key's light used to be full when the key had a ring and off while it was held. "dB" is now written
as "dB" on screen. New: `firmware/src/setscope.h`, `setlights.h`, `settools.h`, `tests/tools_test.c` (and its step in the release
checks), 18 more screens in `tests/setui_check.py` (91). About 1.3 KB more RAM (about 92 KB of the 96 KB). The scope is drawn on
the FM-1 only. Identity FM-1_949.

## 2.3 (SET-MAKER, sand)

**Sand on the plate.** One more view on the TONE page, after SPECTRUM (EDIT turns to it): a round plate with 480 grains of sand
on it, shaken by what sounds now. While a ring sounds, the grains leave the parts of the plate that move and pile up on its rest
lines, so the figure of the ring forms in a second or two (the plate is the one BOWL draws, built here from the live partials of
every voice, so a chord, or the four tracks looping, shakes one plate together); it changes as the high partials fade, and the
sand lies still when the sound is gone. New: `firmware/src/setsand.h`, `tests/sand_test.c` (and its step in the release checks).
About 0.9 KB more RAM. The sand is drawn on the FM-1 only: the site has no twin of it yet. Identity FM-1_949.

## 2.2 (SET-MAKER, tracks and FX)

**Play the four collected sets together, and shape them.** SEQ on the exhibition, again, is TRACKS: the four collected sets
as four tracks, each with a level, a mute and a solo. The keys (and MIDI in) can play every track that sounds at once, one
key striking the matching ring of each at its own level, and PLAY loops each track through its own set on the clock, the
tracks drifting against one another because their sets are of 12, 40, 60 and 200 rings. FX is now a page of four effects:
BOUNDARY (a filter that leaves out what is above or below a pitch), DRIVE, ECHO (in sixteenths of the tempo) and ROOM.
Pitch is still given: none of them moves a pitch, and with every effect off the sound is what it was. **FX held for 0.7 s
resets the page as FX did before** (a short press now opens the page). The voice tag is 16 bits so that two tracks can hold
the same ring; settings are version 5 (an older save is cleared once). About 23 KB more RAM (the effects' lines are 22 KB).
**The interface now looks like the website**: white paper, ink text, teal for what is kept, grey for what is left out, the pitch field as stacked dots, sentence case, and the pictures (bowl, plate, fade, spectrum) in the same colours on the FM-1 and on the site. New: `firmware/src/setfx.h`, `settracks.h`, `tests/setfx_test.c`, `tests/tracks_test.c`, `tests/scripts/tracks_fx.txt`, Identity
FM-1_949.

## 2.1 (SET-MAKER, pictures)

**See a ring as a bowl, a plate and a spectrum.** On TONE, pressing EDIT again turns through BOWL (a bowl in section from
the ring's pitch and decay, and a plate moving in its partials, in the style of a Chladni figure), FADE (the partials over
the ring's decay time) and SPECTRUM (what sounds now, live). The same method runs on the site, which draws the same pictures: `tests/viz_parity.py` compares
every pixel in C (`firmware/src/setviz.h`) and JavaScript (`tools/ringviz.js`). About 2.7 KB more RAM. Identity FM-1_949.

## 2.0 (SET-MAKER, the whole concept)

**The FM-1 carries all of Set-maker, not only its rings.** A set is made on the device by one of the four ways (Control,
Correction, Gathering, Ordering; PRESETS picks the way), read as a label (the seven fields, and what the set leaves out
at three scales), heard on the keys (the set's rings, lowest to highest, 27 to a bank; ARP plays what it left out),
tuned on the TONE page, and collected, one set a way, in an exhibition that plays the four together in five listening
modes. All 200 rings of the live pool are in the firmware. Pitch is the given: a ring is never transposed, so there is no
bend or vibrato. 24 voices share a budget of 64 partials that the main loop lowers when the audio block runs long.
The set logic and the labels are an integer port of the site's own; `tests/setlogic_check.py` compares 368 sets with the
site's, word for word. Also new: `tests/setapp_test.c`, `tests/setui_check.py`, `tests/chip_rules.py`. The ring voice
checks now cover all 200 rings. Identity FM-1_949.

## 1.0 (SET-MAKER, a fork of Dinghy 0.6.1)

**The keys play a set of bell rings.** Each ring is a sum of up to 8 sine partials with their own decay times, made from
Set-maker's rings.json by `tools/rings2c.py` and played by the integer-only voice in `firmware/src/ringsynth.h` (4 voices).
SELECT picks the ring; KNOB 1 how many partials are heard, KNOB 2 the decay, KNOB 3 the level, KNOB 4 the damp. The screen
shows the ring's partials as bars, and the CPU load of the audio block. Identity FM-1_949. The platform, the updater and
the kit are Dinghy's, unchanged. Checked on a computer: `tests/ringsynth_check.py`. Not yet run on an FM-1.

## 0.6.1 – 2026-11-26

**The newer FM-1s' screen.** The units with the FM-1 / M-VAVE logo under the screen (most with the UC25HQ80 flash,
0xB36014) showed washed-out colours, no reds, or a blank screen. Until now Dinghy sent the ST7789V only a reset, the
colour format, the scan direction and inversion; everything else stayed at the panel's own defaults, which the first
FM-1s happen to get right and the newer panels do not.

- **M-VAVE's own register values, in M-VAVE's order** (`firmware/src/lcd.c`): display off, sleep out, porch, gate,
  VCOM, the supplies (LCM, VDV/VRH), 60 Hz, both gamma curves, then pixel format, scan, one data line (E7) and full
  brightness (51), inversion, normal mode. The display clock stays at 12 MHz, M-VAVE's own.
- Found and measured by **Jake Handy** for h1 ([jakehandy/h1](https://github.com/jakehandy/h1), 0.3.1) – thank you.
- **Your fork:** take `lcd.c`'s new `LCD_SEQ` (the FM-1 branch). Nothing else changes; the first FM-1s look as before.
- **Any other FM-1 firmware** (fm1-base, Felucca forks): [docs/NEWER-FM1-SCREEN.md](docs/NEWER-FM1-SCREEN.md).

## 0.6 – 2026-11-24

The basics OberVave has grown, brought over as the kit: headers you include after `platform.c` when you want them.
`dinghy.c` uses all of them, so a fork starts with an instrument that behaves like one.

- **MIDI clock sync** (`kit_clock.h`): the clock and transport are taken where they arrive (`MIDI_RT_HOOK` in
  `usb.c` and `midi_uart.c`), never when the main loop gets round to them, so a redraw cannot move a beat. The master's
  tempo is measured in rendered frames and our beat held on its quarters by OberVave 3.5.4's PI loop: 5 minutes at odd
  tempos with jitter, no drift (`tests/clock_sync_test.py`). A tick 24 times a quarter in the audio ISR, to the
  frame (`CLOCK_TICK`). SYNC AUTO (a clock that comes in leads) or INTERNAL. START / CONTINUE from the top, STOP.
- **Our own tempo and transport**: PLAY starts and stops it, tap tempo, 40..240 BPM, kept in flash.
- **MIDI basics** (`kit_midi.h`): the channel (OMNI or 1..16, in and out), pitch bend (slewed, +-2 semitones),
  the mod wheel (a vibrato in Dinghy), the sustain pedal (CC 64), volume (CC 7), all notes off (CC 120 / 123),
  program change and every other CC handed to the app.
- **FM-1 Mirror** (`kit_mirror.h`, Patrick F. Kellogg's `screen_mirror`, MIT): the screen live and big on a computer.
- **Backup** (`kit_backup.h`): settings, blobs and slots to a file and back over SysEx, OberVave's protocol with a tag
  of the firmware's own (Dinghy: `DY`).
- **VIBE LINK** (`kit_link.h`, FM-1): the FM-1 as the VIBE FM's controller, beside the sound (ON) or instead of it
  (CONTROL).
- **The GLOBAL page** in `dinghy.c` (GLO): MIDI channel, SYNC, tempo, a click on the beat, REC = tap tempo, SELECT =
  VIBE LINK. 0.5's settings (octave, channel) come over.
- Tests: `tests/scripts/basics.txt`, `tests/clock_sync_test.py`, `tests/backup_test.c` in `tests/run_tests.sh`.
- USB audio is unchanged: the FM-1 is a 16-bit stereo audio input at 44.1 or 48 kHz for any DAW or phone.

## 0.5 – 2026-11-07

- Newer FM-1s' flash chip, the UC25HQ80 (JEDEC 0xB36014), beside the Puya (0x856014): before, a firmware built on
  Dinghy saved to RAM only on them.
- CI: only the release builds are attached and attested; the `.fwsc` files reach the release again.

## 0.4 – 2026-10-23

OberVave's platform: the TRS MIDI IN, clock and transport to the app, the MIDI channel, blobs and slots, `LCD_IDLE`,
the update loader's screen, the SMK-37 (Pro, Elite, MKE-P37), the test suite, and a CI release with attestation.
The README's "Build your own", step by step.

## 0.3 – 2026-10-09

A key stops the note it started (an octave change while it was held left it hanging); host mode runs a script file
and films at a frame rate. Tested on the FM-1: install, MIDI in, USB audio at 44.1 / 48 kHz, keys, screen, the octave
in flash, and back to another firmware through the hub.

## 0.2 – 2026-10-09

The logo (the designburg signet in dark purple) and lilac as the screen's accent; the credits (based on Felucca, its
platform as SLOOP carries it).

## 0.1 – 2026-10-09

The first: a 4-voice sine on Felucca's platform, as SLOOP carries it.
