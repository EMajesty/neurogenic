# Test and validation audit

Task 100 consolidated evidence and its exact candidate matrix are recorded in
`../task-100/CONSOLIDATED_ACCEPTANCE.md` and `../task-100/VALIDATION.md`.
Physical hardware evidence remains separate and NOT RUN.

Task 099 adds `neurogenic_performance_checkpoint_tests`: bounded lifecycle,
stable incompatibility rejection, content/history preservation, assignable
Reference V2 function dispatch, no stale MIDI replay, and ordinary AudioEngine
PCM differentiation/restoration. Generated Slint fixtures exercise authoritative
capture/restore/clear callbacks at the established two layout resolutions.

Task 098G adds `neurogenic_timing_workflow_tests` for exact quantization math,
non-cumulative timing, swing/microtiming order, history, persistence, prepared
scheduler dispatch and PCM onset. Generated-component and controller suites
retain timing interaction as regression coverage.

Task 098F adds `neurogenic_loop_recording_overdub_tests`: actual coordinator,
application, timeline, engine, prepared-scheduler next-pass PCM, transport-
continuing REC stop, session Undo/Redo, scoped replace, rollback, profile
bindings and ControllerSession LOOP/RANGE dispatch. Adapter/generated suites
cover copied recording state. Physical validation is NOT RUN.

Task 098E adds `neurogenic_live_event_recording_tests`, covering production
sample, polyphonic synth, external MIDI, repeat capture, stable destinations,
unrelated-pattern preservation, controller REC/REC MODE, history, clipboard,
persistence, and fresh-engine PCM playback. Physical controller and MIDI
hardware remain NOT RUN.

Task 098D adds `neurogenic_musical_clipboard_tests`: full event-property and
lock preservation, sparse/later-page placement, fresh IDs, strict compatibility,
atomic merge/replacement, source deletion, repeated paste, unified history,
independent pattern copy, controller chords and engine activation. Slint adapter
coverage asserts authoritative clipboard presentation.

`neurogenic_note_repeat_live_erase_tests` covers exact straight/triplet MIDI
frames across non-divisor callback blocks, gate note-offs, sample PCM, synth
voice activation, stable release/PANIC cancellation, matching event encounter,
unvisited/nonmatching preservation and unified Undo. Physical hardware and
persistent recorded-repeat insertion are NOT RUN/open respectively.

`neurogenic_solo_arm_panic_tests` covers transient additive solo state,
effective audibility, captured recording owner, arm cancellation, internal
synth cleanup, MIDI safety messages, coalesced repeated panic, and callback
acknowledgement. `neurogenic_reference_controller_tests` covers SOLO/ARM pad
chords, SHIFT clearing and SHIFT+STOP production dispatch.

`neurogenic_metronome_tests` adds deterministic PCM, rational boundary,
recording isolation, count-in cancellation and monotonic tap coverage.

## Task 097D additions

- `neurogenic_reference_controller_tests`: controller-authored later-page lock,
  prepared-plan inclusion, exact AudioEngine-applied value, base/pattern
  isolation, save/reopen playback, edit-group rollback, stale release rejection,
  stable Sound note audio and destination cancellation.
- `neurogenic_input_gesture_tests`: an intervening gesture deterministically
  interrupts SHIFT double-tap latch using the injected monotonic clock.
- `neurogenic_contextual_coverage_tests`: stable synth instance press/release
  arguments and explicit sample/slice audition targets.
- `neurogenic_controller_v2_protocol_tests`: bounded feedback saturation and
  exact final LED convergence before and after reconnect.

These are service, controller-session, engine and byte-stream simulator tests.
Physical hardware remains **NOT RUN**.

## Task 097C additions

- `neurogenic_contextual_coverage_tests` enumerates all sixteen destinations,
  normal/SHIFT layers, 16 context controls and 16 pads per layer. It asserts
  stable identities, inert unavailable positions and stable pad targets.
- Controller regression proves V2 destination-specific dispatch without
  changing legacy/global pad-mode profiles.
- Slint adapter regression proves the `song` secondary destination does not
  collapse to the reused Sequencer page bank and restores Sequencer correctly.
- Sound pad descriptors preserve press/release pairing; Sequencer primary and
  selection layers share an absolute stable step target.
- Physical controller, coordinate touchscreen and subjective musical validation
  remain NOT RUN.

## Task 097B additions

- Generated Slint: every one of the 48 Performance chooser rows is opened with
  stable bank/position/layer ownership and cancelled; representative P1/P8,
  F1/F8 and PAD1/PAD16 assignments are committed.
- Generated Setup: disconnected-device mapping target application, structured
  conflict cancel/replace, and MIDI-learn start/cancel use production callbacks.
- Adapter/service: descriptor-driven typed action validation, indexed
  contextual/Performance roles, conflict proposal retention, cancellation and
  confirmation.
- Rendering: the same generated workflow runs at 1920x1200 and 1024x600.
- Not covered by hardware evidence: physical touchscreen, USB controller PCB,
  encoder ergonomics and focus reachability on the unfinished panel.

## Task 096G additions

`neurogenic_controller_v2_protocol_tests` validates the canonical 67-control
manifest, independent byte-level CRC vector, protocol-1.3 identity/inventory/
state negotiation, production page and shifted routing, contextual parameter
dispatch, Performance Fill lost-release recovery, reconnect generation
rejection, heartbeat and full feedback refresh. The firmware simulator feeds
encoded bytes through the production frame decoder and `ControllerHost`; it is
not a direct-session substitute. `neurogenic-diagnostics
--controller-v2-sim-test` provides a no-audio host diagnostic smoke test.
Physical USB, MCU, PCB, RGB/electrical and timing validation remain **NOT RUN**.

## Task 096F additions

- `controller_mapping_authoring_tests`: disconnected manual source proposals,
  source/descriptor validation, typed actions, direct and Performance-role
  dispatch, bank-following versus stable direct targets, conflict replacement,
  `.ngc` reload and reconnect recovery.
- `slint_adapter_tests`: shared Performance target selection and cancellation,
  typed Fill action authoring, Setup source creation and explicit replacement.
- Production generated-component interaction invokes Performance editor open,
  target selection, confirm/cancel and Setup manual-source callbacks.
- Physical MIDI, PCB, touchscreen and audio validation remain NOT RUN.

## Task 096E additions

`neurogenic_performance_banks_tests` covers bank lifecycle foundations,
primary/SHIFT parameter isolation, macro control, typed safe action dispatch,
momentary release and bank-change cancellation, banked launch pads,
SHIFT-selection, missing-target retention/repair, unified Undo/Redo,
format-12 persistence and a deliberately non-reference controller.
Generated Slint callbacks cover bank creation/selection and banked pad
assignment; rendered tests retain both supported resolutions. Coordinate,
physical touch/controller and RGB validation remain **NOT RUN**. Full command
evidence is recorded in `TASK_096E_VALIDATION.md`.

Task 096D adds production V2 coverage for ordinary Sequencer taps, consumed
held taps, later-page stable property editing, compatible lock creation with
base preservation, one-entry gesture history, Undo/Redo, pattern isolation and
grouped multi-step editing. The generated Slint fixture checks P1/P8 descriptor
rows and invokes its encoder callback. See `TASK_096D_VALIDATION.md`. Physical
controller/touch validation remains NOT RUN.

Task 096B adds `neurogenic_reference_controller_tests` for the explicit V2
inventory and production ControllerSession routing. The generated Slint harness
invokes primary/secondary destination callbacks and SHIFT label changes, and
validates top/central/right-2×4/bottom shell geometry at both resolutions. See
[Task 096B validation](TASK_096B_VALIDATION.md). Coordinate input and physical
validation are NOT RUN.

Task 096C extends the same production executable through V2 TRACK/PAGE/MUTE/
ERASE chords, ordinary-pad suppression, absolute page addressing, reusable-
pattern erasure, unified Undo/Redo, momentary Fill, TAP+DATA, play/stop and
disconnect cleanup. See [Task 096C validation](TASK_096C_VALIDATION.md).
The generated component fixture now also invokes `track-selected` against a
two-track project and verifies the authoritative stable selection round trip.

## Commands executed at `d8172a7`

Task 090 superseding validation is recorded in
[`TASK_090_VALIDATION.md`](TASK_090_VALIDATION.md). The historical results below
remain the evidence that reproduced AUD2-004 before correction.

| Command | Result |
|---|---|
| `ctest --preset dev --output-on-failure` | 31/31 passed, 3.66 s |
| direct `ctest --preset slint --output-on-failure` | 25/33 passed; 8 aborted in libremidi udev assertion |
| `ASAN_OPTIONS=detect_leaks=0 ctest --preset sanitize --output-on-failure` | 31/31 passed, 17.73 s |
| `./build/slint/neurogenic_slint_benchmark` | passed; timings in architecture audit |
| `./build/dev/neurogenic_benchmark --iterations 200` | passed; checksum 58822531, 0 simulated overruns |
| `nix build path:. --no-write-lock-file` | passed |
| `nix flake check path:. --no-write-lock-file` | passed, including configured AArch64 compile check |
| `./result/bin/neurogenic --headless --list-devices` | passed; Null audio, ALSA MIDI, no MIDI endpoints |

The documented Nix Slint rerun was attempted three times; in this environment
`nix develop` did not complete during the bounded audit window and produced no
CTest log. It is therefore **not** reported as passing. Nix package/flake checks
and sanitizer results above are fresh Task 088 evidence. Physical tests: all
**NOT RUN**.

## Quality by class

- **Unit/service:** strong for transactions, descriptors, bindings, protocol,
  sample analysis/processing and persistence parsing.
- **Engine integration/audio:** meaningful numeric assertions cover sample and
  synth voices, effects, stretching, audio clips, live-loop boundary/PCM and
  parameter locks. `workflow_scenarios` proves audible save/reopen for a beat.
- **Recording:** live-loop tests check exact boundary and samples. Internal
  resampling checks non-silence/frame counts; a full external-input waveform
  round trip through production backend is not tested without hardware.
- **Preset:** tests cover library lifecycle, missing assets, activation queue,
  identity changes and PCM for sample presets. Preset activation is not tested
  as Undo/Redo because it is not history-integrated.
- **MIDI/controller:** protocol/session/coordinator tests exercise semantic
  dispatch, feedback, learn, routing, reentrancy and persistence using simulated
  endpoints. No physical timing/electrical validation exists.
- **Frontend adapter:** broad state/callback tests, but many call adapter methods
  directly rather than pointer/touch events.
- **Generated Slint:** `run_slint_frontend(interaction_test)` invokes production
  generated callbacks across all pages and renders PPMs at 1920x1200/1024x600.
  It asserts dimensions, artifact size, model counters and a small set of state
  transitions. Screenshots are generated but neither pixel-diffed nor manually
  approved in CI; clipping and hit targets are not proven.
- **Packaging:** CMake install/preflight smoke exists. The default Nix package
  explicitly has `NEUROGENIC_ENABLE_SLINT=OFF`, so it does not prove the
  deployable production frontend closure.

## Acceptance gaps from Tasks 081–087

1. Reusable pattern editing and arrangement authoring lack production-path
   tests because the UI path is absent.
2. External capture, low-latency loop handoff, hotplug, touch and controller
   claims need hardware.
3. Slow filesystem tests demonstrate supersession but cannot reliably model an
   uninterruptible kernel/network filesystem call during shutdown.
4. There is no coordinate-level Slint pointer/touch suite or accessibility
   geometry assertion.
5. Production package tests install a CMake tree; no Nix Slint package runtime
   closure is tested.
6. Direct missing-device Slint execution can abort in libremidi rather than
   degrade, now tracked as `AUD2-004`.

## Task 095 superseding frontend evidence

See [`TASK_095_VALIDATION.md`](TASK_095_VALIDATION.md). Production generated
callbacks now include arrangement Undo/Redo and a broader representative matrix;
the software renderer asserts actual shell-strip geometry at 1920x1200 and
1024x600. A non-Slint/non-SDL conformance fixture verifies audible musical and
save/reopen behavior plus a non-reference controller inventory. Coordinate-level
touch remains unavailable in the pinned offscreen integration and physical
validation remains NOT RUN. Historical packaging and udev statements above are
superseded by Task 090.

Task 097A adds `neurogenic_interaction_navigation_tests`, spanning protocol-1.3
V2 input, session arbitration, shared modal/focus state and the Slint adapter.
Generated testing publishes focus, DATA role, safe modal ownership and restored
focus. See [`TASK_097A_VALIDATION.md`](TASK_097A_VALIDATION.md). Coordinate touch
and physical validation remain NOT RUN.
## Task 097F profile-library coverage

`neurogenic_controller_profile_library_tests` covers stable identity,
independent duplication, disconnected definition validation, two endpoints,
independent dispatch, explicit activation, generation advancement, persistence,
fresh restoration, corrupt-file recovery and active removal. Slint adapter and
rendered tests cover library callbacks and descriptor forms beyond four fields.
Physical devices remain NOT RUN.
