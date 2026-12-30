# The FM-1 in a web page

`fm1emu.js` mounts the SET-MAKER firmware itself, compiled to WebAssembly (`tools/build_web.py`), as a panel in any page: the 240 x 240
screen, 27 keys, 14 buttons and 7 knobs, their lights, and the sound. One ES module, no dependency, no build step.

```html
<div id="fm1"></div>
<script type="module">
  import { mountFM1 } from "https://cdn.jsdelivr.net/gh/nattanpp/set-maker-firmware@emulator/fm1emu-3.5.0.js";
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
| `midi` | `true`, `false`: ask for a MIDI keyboard at once (otherwise when the MIDI switch is turned on) | `false` |
| `controls` | `true`, `false`: the strip under the panel (sound, volume, key letters, MIDI, look, reset) | `true` |
| `wasm` | a URL for the `.wasm` | the file beside the module |

It returns an object with `el` (the panel's element), `version`, `ms` (the FM-1's own clock), `audio` (the audio context's state), `level` (the output level, 0 to 1),
`press(name, ms)` (a button by its panel name: `"EDIT"`, `"HOME"`, `"ENV"` and so on), `key(n, down)` (key 0 is F3, key 7 is C4),
`knob(name, n)` (`"K1"` to `"K4"`, `"SELECT"`, `"ALGORITHM"`, `"PRESETS"`; n clicks, negative for the other way), `midi(status, d1, d2)`, `screenshot()` (a PNG data URL of the
screen), `setTheme`, `setVolume`, `setSound`, `reset()` (forget the saved settings and start again), `step(n)` (n milliseconds of the FM-1's clock, for tests) and `destroy()`.

The computer's keys are two piano rows: `z s x d c f v b h n j m , l . ; /` from F3 and `q 2 w 3 e 4 r t 6 y 7 u i 9 o` from F4. The arrow keys
turn the focused knob, and so does the wheel while the pointer is over it.

**What it is and is not.** It runs the firmware's own main loop, so the pages, the pictures, the keys and the settings are the FM-1's. The panel
is a drawing of what the FM-1 has, with schematic places for its controls; it is not a photograph of the unit. Timing is the app's, not the
chip's. Tried in Chrome on a computer only.
