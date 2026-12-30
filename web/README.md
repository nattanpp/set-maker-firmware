# The FM-1 in a web page

`fm1emu.js` mounts the SET-MAKER firmware itself, compiled to WebAssembly (`tools/build_web.py`), as a panel in any page: the 240 x 240
screen, 27 keys, 14 buttons and 7 knobs, their lights, and the sound. One ES module, no dependency, no build step.

```html
<div id="fm1"></div>
<script type="module">
  import { mountFM1 } from "https://cdn.jsdelivr.net/gh/nattanpp/set-maker-firmware@emulator/fm1emu-3.11.0.js";
  const fm1 = await mountFM1(document.getElementById("fm1"), { theme: "auto" });
</script>
```

The release workflow publishes `fm1-<version>.wasm` and `fm1emu-<version>.js` to the branch `emulator`; the module loads the `.wasm` beside it.

| Option | Values | Default |
| --- | --- | --- |
| `theme` | `"auto"` (follows the page's light or dark), `"paper"`, `"graphite"`, `"night"` | `"auto"` |
| `sound` | `true`, `false`: sound on at the first touch (a page may not play before) | `true` |
| `persist` | `true`, `false`: the FM-1's settings kept in this browser | `true` |
| `keyboard` | `"active"` (when the panel has focus), `"always"`, `"off"`: the computer's keys play the FM-1's keys | `"active"` |
| `layout` | `"auto"`, `"azerty"`, `"qwerty"`: the letters the strip's **Key letters** shows (the keys themselves go by their place on the keyboard; `"auto"` asks the browser, or goes by the page's language) | `"auto"` |
| `fit` | `"width"` (as wide as its place allows, up to 1100 px) or `"screen"` (as large as the window allows, whole: the height of the window less `chrome`, wide as that and no wider than its place) | `"width"` |
| `chrome` | pixels the page keeps for what is around the panel (its header, the strip under it), used by `fit: "screen"` | `64` |
| `lang` | `"en"`, `"fr"`: the panel's own words (the strip, the labels, the key names: Fa3, Do4); the FM-1's screen is the firmware's and stays English | `"en"` |
| `midi` | `true`, `false`: ask for a MIDI keyboard at once (otherwise when the MIDI switch is turned on) | `false` |
| `controls` | `true`, `false`: the strip under the panel (sound, volume, key letters, MIDI, look, reset) | `true` |
| `wasm` | a URL for the `.wasm` | the file beside the module |

It returns an object with `el` (the panel's element), `version`, `ms` (the FM-1's own clock), `audio` (the audio context's state), `level` (the output level, 0 to 1),
`press(name, ms)` (a button by its panel name: `"EDIT"`, `"HOME"`, `"ENV"` and so on), `key(n, down)` (key 0 is F3, key 7 is C4),
`knob(name, n)` (`"K1"` to `"K4"`, `"SELECT"`, `"ALGORITHM"`, `"PRESETS"`; n clicks, negative for the other way), `tap(x, y, back)` (a click at a place of the 240 x 240 screen, as below),
`rows()` and `chips()` (what a click can reach on the page that shows: the rows, with the one under the cursor, and GLOBAL's option chips), `setLang("en" | "fr")`, `midi(status, d1, d2)`, `screenshot()` (a PNG data URL of the
screen), `setTheme`, `setVolume`, `setSound`, `reset()` (forget the saved settings and start again), `step(n)` (n milliseconds of the FM-1's clock, for tests) and `destroy()`.

The computer's keys go by their place on the keyboard (`KeyboardEvent.code`), so a French and an English keyboard play the same keys. The home row (`Q S D F G H J K L M` on a
French keyboard, `A S D F G H J K L ;` on an English one) plays the ten white keys from F3; the row above it (`A Z E R T Y U I O P`, or `Q W E R T Y U I O P`) plays the black
keys between them, with none where a piano has none (so `T`, `I` and the first key of that row play nothing). Shift: an octave higher. The arrow keys
turn the focused knob, and so does the wheel while the pointer is over it.

**Clicks on the screen.** Nothing is drawn for them: the firmware says, as it draws a page, where its rows are (`fm1_rows_n`, `fm1_row_y`, `fm1_row_h`, `fm1_row_cur`; only in this
build) and the module turns a click into what the knobs would do. A click on a row the cursor is not on turns SELECT by the distance; a click on the row the cursor is on turns ALGORITHM
one step up (Shift, or a right click: one down). That is every list page: EXHIBITION, TRACKS, LANES, VOICE, LFO, TOUCH, HANDS, ARPEGGIO, EFFECTS and MAKE on Ordering. On GLOBAL each option
chip (`fm1_chips_n` and the others) knows the knob or the button that would choose it, and a click on one chooses it. On HELP the right of the screen turns to the next card and the left to the
one before. Other pages take no clicks. The FM-1 itself has no touch screen: this is for the page only.

**What it is and is not.** It runs the firmware's own main loop, so the pages, the pictures, the keys and the settings are the FM-1's. The panel
is a drawing of what the FM-1 has, with schematic places for its controls; it is not a photograph of the unit. Timing is the app's, not the
chip's. Tried in Chrome on a computer only.

## Installing from a web page (`fm1install.js`)

`fm1install.js` installs a release on an FM-1 from a page, over Web MIDI: **Chrome or Edge on a computer**, nothing to install first (no Python, no driver, no
terminal). One ES module, no dependency. It is the update `tools/fm1_install.py` does, step for step, and it checks the package (header, file list, every
file's CRC, the model) before it sends a byte. The browser asks for MIDI with SysEx once.

```html
<button id="go">Install Set-maker</button>
<script type="module">
  import { supported, connect, prepare } from "https://cdn.jsdelivr.net/gh/nattanpp/set-maker-firmware@emulator/fm1install-3.11.0.js";
  if (!supported()) { /* say: open this page in Chrome or Edge on a computer */ }
  document.getElementById("go").onclick = async () => {
    try {
      const access = await connect();                       // the browser's MIDI permission prompt
      const job = await prepare({ access });                // fetches this release's package and checks it; finds the FM-1
      // job.device is { identity, port, loader } (what is connected), job.product what will be installed: show both, and ask
      const id = await job.install((step, value) => { /* "start" "check" (reads) "loader" "write" (percent) "reboot" "done" */ });
      /* id is what the FM-1 now runs */
    } catch (e) { /* e.code, e.message: what happened; nothing was written for "unsupported", "denied", "notfound", "badpkg", "model", "foreign" and "download" */ }
  };
</script>
```

`fm1install-<version>.js` is the file the release workflow publishes to the branch `emulator` (with `dinghy-<version>.fwsc` beside it); it knows its own
package's address, size and SHA-256 and checks the download against them. `prepare` also takes `{ bytes }` (a `Uint8Array`), `{ file }` (a `File` the visitor chose) or
`{ url, expect: { bytes, sha256 } }`. `job.close()` gives up before `install()`. Errors are `InstallError` with a `.code` (`unsupported`, `denied`, `notfound`, `badpkg`,
`model`, `foreign`, `lost`, `stopped`, `badreq`, `noloader`, `noreturn`, `mismatch`, `download`) and an `.exit` (the numbers of the Python installer's exit codes).
The tab has to stay open and in front while it writes (a hidden tab is slowed down by the browser), and the FM-1 plugged in; if the cable is pulled, the FM-1 stays in update
mode and installing again finishes the write.

The release also attaches `fm1-install-<version>.html`: the same module and the package inside one page (`web/fm1install.html`, made by `tools/make_web_installer.py`), which
installs with no network once it is open. **Not run yet on a real FM-1 in a real browser:** the tests (`tests/web_install_test.mjs`) run the module against a simulated FM-1
and the page against a stub page.
