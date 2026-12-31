# Set-maker on the FM-1

Firmware for the M-VAVE FM-1 that carries the whole of [Set-maker](https://www.set-maker.eu/): you make a set of bell rings by one of four ways, read what it leaves out, play it on the keys, collect four sets in an exhibition, and play them together as the tracks of a multitrack. The site is the demo. This firmware is the instrument.

<p>
<img src="docs/fm1-screens/fm1-make.png" width="190" alt="The Make screen for the Control way: a target, a tolerance and what the set keeps">
<img src="docs/fm1-screens/fm1-exhibition.png" width="190" alt="The exhibition: four collected sets and what each leaves out">
<img src="docs/fm1-screens/fm1-tracks.png" width="190" alt="The tracks screen: the four sets and the rings they left out, looping together">
<img src="docs/fm1-screens/fm1-bowl.png" width="190" alt="A pool of water with three bowls in it, one for each ring that sounds, and ripples across the whole pool">
</p>

## What it does

- **Four ways to make a set** from a pool of 200 bell rings (60 measured, 140 synthetic): Control, Correction, Gathering and Ordering. Pitch is the given: in a set a key never transposes or bends a ring.
- **What the set leaves out.** Press ARP and the keys play the rings the set left out instead.
- **A label** for every set, in seven lines, derived from the set and never typed in.
- **An exhibition** of four collected sets, played as a concert, all as one, layered, in sequence or in dialogue.
- **Tracks and lanes.** Each collected set, and a fifth track of the rings none of them kept, loops on the tempo with its own level, mute and solo.
- **Pictures of one ring:** a pool of water that ripples when a ring is struck, with a bowl in it for each ring that sounds, a plate with sand, the fade of its partials with a cursor that runs along it, a live spectrum, a scope with a tuner, a waterfall of the spectrum over four seconds and an orbit, a pitch wheel with a dot for every partial that sounds.
- **Four effects** that never move a pitch: boundary, drive, echo and room.
- **Set codes** that move one way's settings between the site and the FM-1 over USB MIDI.
- **Exhibition mode:** left alone, the FM-1 plays the collected sets by itself.
- **A beat readout** between a pinned ring and the one under the cursor, in hertz.
- **A voice you can play (2.7).** An envelope (attack, sustain, release), a resonant filter, two LFOs (to the level, the cutoff or the pitch), and a free mode in which the 27 keys are the semitones of one ring you choose and the wheel bends it. The set, the exhibition and the tracks keep the pitch rule.
- **Touch and sculpt (2.8).** The screen as an instrument. TOUCH makes a strike feel the hand: the speed of your playing sets how hard a ring is struck (the FM-1's keys have no pressure), a soft strike darkens it, a held key blooms one partial at a time, and no two strikes are quite alike. SCULPT shows a ring's eight partials as drawbars you move while it rings, with a slope across them and a light that sweeps along them (an LFO can drive it). A ring's pitch is never touched.
- **Hands (2.9).** Keys that stay down (hold), a key that sounds the rings next to it in the set (a chord: each exactly as measured) or, in the free mode, semitones above it, and a glide in the free mode. KNOB 3 is the brightness now, never the volume; the software level is on GLOBAL.
- **Rhythm (3.0).** The set plays itself on the clock. ARP is an arpeggio over the keys you hold (up, down, up and down, as played, random; a quarter to a thirty-second; one to four ranges; gate; swing; hold). STEPS is a sixteen-step sequencer (rests, accents, a place up the set's list for each step, a dice, and a write mode where the keys you strike write the steps). In the set mode a note is a ring of the set, exactly as measured; only the free mode moves pitch. The whole keyboard now plays: a key past the set's end plays the set again from its start (HANDS, KEYS; SET brings back the old behaviour), and every KNOB 3 turn says BRIGHTNESS on the screen.
- **Shape (3.3).** A third rhythm page, after STEPS (hold the ARP button once more). It does not add notes, it shapes the steps: a Euclidean rhythm (hits spread evenly over the pattern, with a spin), a chance for each step (always, 3 in 4, half, 1 in 4), rolls (a step that strikes 2, 3 or 4 times, the later strikes softer) and an accent that falls every 2nd to 9th step and so drifts against the pattern. Settings saved before 3.3 are read as they were.
- **Natural bells, a way back, help on the device and the panel in the browser (3.8 to 4.1).** No two strikes alike: each strike gets a little chance, a slow shimmer of every partial and a soft, dull tick, and a soft strike is a darker one. GLOBAL's third card turns that off, light or full, and holding FX there puts the bells back to their original sound (the ring exactly as measured). Holding FX on GLOBAL's first card puts everything back to basic, to begin a new selection; holding LFO opens HELP, on what each control of the page you are on does. In the browser the panel plays from the computer's keys, answers a click on the screen, fills the window and speaks English or French.
- **Tide and personal settings (3.7).** One key strikes one bell (the chord on HANDS, or the keys-on-all-tracks switch on TRACKS, strike more). The bowls in the pool are bigger and leave when their ring is silent, not on a timer; ENV on the bowl picture (chip STOP) clears every bell. The water follows the pitch: a low ring pushes it slowly in broad crests, a high one quickly in small ones. The other pictures react to every ring struck, and a frame-time guard takes steps away from the water when frames run slow. GLOBAL has a second card (ARP flips it) of personal settings for the whole instrument, saved with the others: STAY (how long a ring stays shown), WAVES (how lively the water and the sand are), LOOK (teal, ink or sand colours on every screen) and NOTICE (how long a note stays on the hint line). Hold ARP on that card and all four go back as they came. `docs/USER-GUIDE.md` is the user guide for the whole firmware, one document, and `docs/FM1-BUTTONS.md` has every page with its screen.
- **The pool (3.6).** The bowl picture on EDIT is now one pool of water, still at rest, and it is the picture: every ring that sounds puts its bowl in it and pushes the water, so the ripples of all the rings cross and meet. A bowl grows into the pool when its ring is struck, stands beside the others in the order they were struck, and shrinks out when its ring has died away, so only the rings that sound are there (eight at most; more are drawn smaller to fit). The bowl in section, the round bowl beside it and the row of small bowls are gone. The exhibition plays on it too: the bowls of the rings a piece strikes, the title on the one struck last.
- **Water (3.5).** The bowl and the decay picture on EDIT move only when a ring is struck. The bowl picture's water is a simulated surface (a ripple tank), perfectly still at rest, that ripples for as long as the ring rings and then goes still again (3.6 made it the whole picture). On the decay picture a cursor runs along the time axis at real time when the ring is struck, the part it has passed dimmed and a bright head on each partial's row. It freed 46 KB of the pool and made the web build 85 KB smaller.
- **Keep (3.4).** A fourth page under the voice's tab, after SHAPE (hold the ARP button once more; the page picker has it last). REC takes the keys as you play them, the second press ends the take and it loops at once; REC again overdubs into the loop where you play, ARP undoes the last pass, K1 sets how loud the loop plays. Eight slots keep a take in the FM-1's flash (ENV saves, SEL loads). A kept note is a note, not a sound: the loop plays through whatever the voice, the hands or the arpeggio are now, and goes out over MIDI as the keys do. It is not locked to the clock.
- **A start page and a sleep (3.2.2).** (3.2.2 also put a row of small bowls on the bowl picture; 3.6 replaced it with the pool.) GLOBAL chooses the page the FM-1 opens on and, if you like, puts the screen to sleep after a few quiet minutes. Each release now carries a three-line build report (flash, RAM, pool: used and free).
- **Cuts and a living bowl (3.2.1).** In the Correction way, SEL held takes every cut back (a tap still cuts; the screen says HOLD SEL: UNDO while there are cuts). The bowl on EDIT moves with the ring: a struck ring makes the rim wobble and drops of water leap out of it, all dying away over the ring's decay (3.5 made the round bowl beside it a surface of water that is still at rest).
- **Motion (3.2.0).** The screen moves a little, slowly. A struck ring ripples along the rule under the tab bar from where it sits on the pitch strip; a page change rubs the old page out from the left; the start-up bell rings out; the standby shuts like a shutter; the waterfall dims as its rows age and ticks at a strike; the orbit has a slow turning arm and a ripple round a struck ring.
- **See it (3.1.0).** Two more pictures on EDIT (the waterfall and the orbit), and the FM-1 in a browser: the firmware's own main loop compiled to WebAssembly, with a panel that lights as the real one does and plays through the page (`web/fm1emu.js`, see [web/README.md](web/README.md)).
- **The empty set (3.0.2).** EDIT and the keys no longer go quiet when the ARP tap would hear a left-out set that is empty; an empty EDIT page says why.
- **On and off (3.0.1).** A start-up screen (the bell, the name, the version) at power-on, and a standby you call by holding GLO: the sound stops, the lights and the screen go dark (the backlight too on the FM-1), and the next touch wakes it.

The screens speak in 112 small symbols with almost no words. [docs/FM1-BUTTONS.md](docs/FM1-BUTTONS.md) shows what every button, knob and key does on every page.

## Status

Version 4.1.0. GitHub builds it with JieLi's compiler, runs the checks below and publishes the package with a build attestation. It has been tested on a computer, not yet on an FM-1: the main loop, the USB set-code path, how the filter, the LFOs, the touch, the drawbars, the chords, the glide and the rhythm sound and load the chip, and how the symbols read on the panel are unchecked. [SETMAKER.md](SETMAKER.md) lists what has and has not been checked.

Tests (all run by the release workflow): the set logic against the site's own (368 sets, none differ), the ring voice, the app's logic, tracks, effects, sand, chords, the voice (the envelope, the filter and the LFOs), touch and sculpt (the strike, the bloom, the drawbars), hands (hold, chords, glide), rhythm (the arpeggio and the steps, tick by tick against the real voices), the beat (148,270 checks), the set code (C under sanitizers, and its TypeScript twin), exhibition mode, 337 screens (and again in two more looks), the installers (the protocol against a simulated FM-1 and the page itself, the shell installer, the release script), the app's main loop in WebAssembly (130 checks: start-up, every EDIT view, the motion, the cuts and the bowl, the start page, the sleep and the exhibition's bowls, standby, sound, saved settings), the symbols, the chip rules and the pictures against the site's.

## Install

Installing firmware replaces what is on the FM-1, so save what you want to keep first. The way back is always there: the [FM-1 Firmware Hub](https://thefirmwarehub.com) offers **Back to official V15**, or hold **OCT-** while switching on for the USB rescue (no sound, only the updater). Installing is at your own risk.

1. **In a browser, nothing to set up.** Download `fm1-install-4.1.0.html` from the [latest release](https://github.com/nattanpp/set-maker-firmware/releases/latest) and open it in Chrome or Edge on a computer (Safari and phones cannot). Switch the FM-1 on, connect it with a USB data cable, press **Find my FM-1**, then **Install**, and keep the tab open and in front until it says it is done. The page holds the package, checks it before it sends anything, and asks MIDI permission for the FM-1 once.
2. **Or from a Mac or Linux terminal, one command.** Download `dinghy-4.1.0.fwsc` from the same release, clone this repository (or take the release's source archive), and run (the first time it makes its own small Python environment; it asks before it writes anything):

```sh
sh tools/fm1_install.sh dinghy-4.1.0.fwsc
sh tools/fm1_install.sh --info               # what runs on the connected FM-1
```

   (On Windows, or if you like to do it by hand: `pip3 install mido python-rtmidi`, then `python3 tools/fm1_install.py dinghy-4.1.0.fwsc`.)

3. The first screen is the Control way with 12 rings kept. Play a key, press ARP and play it again: it is now a ring the set left out.

## One command from a finished version to the FM-1

```sh
sh tools/release.sh 4.1.0
```

It checks that you are on main with nothing uncommitted, that CHANGELOG.md has the entry and `SM_VERSION` is the version, asks once, pushes main and the tag, waits for the release workflow's package (about three minutes), checks its SHA-256 against `SHA256SUMS`, prints the RAM that is free from `BUILD-REPORT.txt`, looks for the emulator and installer files on the CDN, and installs the package on the FM-1. `--no-install` stops after the download; `--yes` does not ask.

For a web page of your own, the release publishes `fm1install-4.1.0.js` (an ES module with no dependency) to the branch `emulator`; `web/README.md` shows how to use it.

## Build and test

```sh
./build.sh                       # needs the JieLi toolchain and SDK; see SETMAKER.md
tests/run_tests.sh               # the platform's own tests on a computer
```

The release workflow in `.github/workflows/release.yml` shows every check in order. The app is `firmware/src/dinghy.c` and the headers it includes (`firmware/src/set*.h`). The Dinghy platform's own README, with its API and build notes, is [docs/DINGHY.md](docs/DINGHY.md).

## Documentation

- [SETMAKER.md](SETMAKER.md): the firmware in full: the ideas, the panel, the tools, set codes, exhibition mode, and what has been checked.
- [docs/USER-GUIDE.md](docs/USER-GUIDE.md): the user guide, from installing to troubleshooting.
- [docs/FM1-BUTTONS.md](docs/FM1-BUTTONS.md): every control on every screen.
- [web/README.md](web/README.md): the FM-1 in a web page, one module and its options.
- [CHANGELOG.md](CHANGELOG.md): what changed in each version.
- [docs/API.md](docs/API.md), [docs/RULES.md](docs/RULES.md), [docs/SMK37.md](docs/SMK37.md): the platform's API, the chip's rules and the SMK-37 build.

## Licence and credits

GPL-3.0-only: you may change and share it, and whoever gets a firmware built from it gets its source. Details, credits and third-party parts are in [LICENSING.md](LICENSING.md).

- The concept and Set-maker: Nattan Pourriol.
- The platform: [Dinghy](https://github.com/zvenson/dinghy) by zvenson, which builds on Felucca by Leo Kuroshita (Hügelton Instruments), SLOOP (isod89) and OberVave (zvenson); the SMK-37 layer by M. Geisler (genkigenki); the loader's screen after Skiff (illuminus5).
- The ring data: measured partials of the Lurie Carillon (Elliot K. Canfield-Dafilou and Kurt J. Werner, from recordings by Isaac Levine and others, 2016, CC BY 4.0) and synthetic rings generated from them by a fixed script (also CC BY 4.0).
