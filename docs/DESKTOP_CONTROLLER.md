# Desktop controller reference

The Slint desktop frontend sends keyboard input through the same semantic
controller actions used by the Reference Controller V2 profile. These are
defaults, not a second application authority.

## Default mapping

| Keyboard | Reference control |
| --- | --- |
| `F1`–`F8` | Primary pages 1–8: Performance, Sequencer, Sample, Sound, Mixer, Modulation, Macros, Browser |
| `Shift` + `F1`–`F8` | Secondary pages 1–8: XY, Song, Slice, Preset, FX, Route, Scene, Setup |
| `Q W E R T Y U I` | Contextual buttons 1–8 |
| `1`–`8` | Performance pads 1–8 (held press/release) |
| `Z X C V B N M ,` | Performance pads 9–16 (held press/release) |
| `F9`–`F12` | Contextual encoders 1–4, coarse clockwise |
| `-` `=` `/` `\` | Contextual encoders 5–8, coarse clockwise |
| `Shift` + encoder key | Coarse counter-clockwise |
| `Ctrl` + encoder key | Fine clockwise |
| `Ctrl` + `Shift` + encoder key | Fine counter-clockwise |
| `[` / `]` | DATA encoder down/up; `Shift` gives fine adjustment |
| Arrow keys | Navigation focus previous/next; `Shift` changes page |
| `PageUp` / `PageDown` | Navigation page previous/next |
| `Home` / `End` | Navigation first/last |
| `Tab` / `Shift` + `Tab` | Focus next/previous |
| `Enter` / `Escape` | Confirm / cancel |
| `Space` | Play/stop; `Shift` + `Space` restarts |
| `9` / `0` | Record / stop; `Shift` + `0` panics |
| `O` / `P` | Metronome / tap tempo; `Shift` + `O` cycles count-in |
| `;` | Quantization; `Shift` + `;` opens swing |
| `'` held | Momentary fill |
| `\` | Next note-repeat division |
| `.` | Transport loop |
| `A S D F G H J L` | Mute, solo, arm, next track, previous track, step toggle, undo, copy |
| `Shift` + `S D J L` | Clear solo, clear arm, redo, paste |

The Reference Controller V2 specification has no encoder push controls, so no
desktop push mapping is invented. `Enter` is the semantic navigation/data
confirmation control. Key repeats are ignored for edge-triggered buttons;
navigation and encoder repeat events remain safe to send repeatedly.

The first four encoders use F9–F12 because they are widely available; the
remaining four use the punctuation row so F13–F16 are never required. Shift
selects coarse reverse and Ctrl selects fine adjustment, so all eight encoder
positions have both directions without consuming transport, pad, or editing
shortcuts. These keys are reserved while the normal groovebox surface is active. Text-entry
overlays continue to receive printable characters instead of controller
actions.

Printable keys are delivered to the shared text-entry model while a text-entry
overlay is active. Escape, Enter, arrows and Tab retain modal navigation. A
desktop host must call `SlintFrontendAdapter::keyboard_focus_lost()` when its
window loses focus; this releases held pads and Shift. The current Slint window
API does not expose a portable window-active/deactivated callback to the
generated `FocusScope`, so the integrated frontend cannot detect an OS focus
transition by itself. Adapter shutdown also clears the desktop-held state.

## Launch

From the repository development environment:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105e-slint/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

The integrated command is preferred because it keeps the selected audio
backend and application services together. Physical controller layout and
owner-authored UI assets are unchanged.
