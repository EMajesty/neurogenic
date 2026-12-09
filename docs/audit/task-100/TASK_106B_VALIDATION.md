# Task 106B — Practical sequencer workflow

## Implementation

The existing application service and Slint adapter were retained as the
authorities. The workflow coverage now exercises native subtractive-synth
playback, explicit pattern creation and selection, rename, long-pattern page
navigation, step resolution, note entry, pitch/velocity/duration/timing edits,
undo/redo, and project save/reopen assertions. No scheduler or physical
controller layout was changed.

The contextual function strip hides inactive assignments instead of painting
all eight placeholder labels. Tempo and sample-rate metadata use compact
display forms such as 120 BPM and 8 kHz. Desktop encoders 1–4 remain on
F9–F12; encoders 5–8 use -, =, /, and \, with Shift retaining the fine
reverse convention. F13–F16 are not required. Text-entry isolation and the
existing adapter focus-loss cleanup remain covered.

The shutdown test now starts the production application with --headless
--audio "" --no-reopen-last, making it independent of persisted PipeWire
preferences without changing production audio selection behavior.

## Exact validation

Development build, at most four compile jobs:

    cmake --build build/105d-dev --parallel 4

Result: PASS. This rebuilt the workflow, adapter, application, and
shutdown-test targets.

Integrated Slint frontend and applications:

    ninja -C build/105e-slint neurogenic_slint_frontend -j4
    ninja -C build/105e-slint neurogenic neurogenic-slint -j4

Result: PASS. The build emitted only the existing generated Slint header
anonymous-struct pedantic warnings.

Focused serial validation:

    ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
      -R '^(neurogenic_workflows|neurogenic_slint_adapter_tests|neurogenic_process_shutdown_tests)$'

Result: 3/3 PASS. The application workflow scenario passed the new native
sequencer authoring and rendered-audio checks; the adapter test passed the
desktop encoder mapping and focus-loss coverage; shutdown passed with the
explicit null-audio test configuration.

Full development suite:

    ctest --test-dir build/105d-dev --output-on-failure --parallel 1

Result: 75/75 PASS, 17.54 seconds.

git diff --check: PASS.

An existing recursive step-lock expansion was exercised when the new
keyboard route reached encoder position 5 under the sanitizer build. The
route was corrected to issue the bounded leaf lock action directly; the
development focused and full suites pass after that correction. The ASan/UBSan
rebuild was started again but not completed within this session after the
sanitizer tree regenerated its dependency graph.

The repository-required nix build, nix flake check, and headless
device-enumeration smoke command were not run because this task session
explicitly prohibits unnecessary/full Nix builds; no physical hardware or
subjective listening acceptance was performed.

## First-pattern walkthrough

Launch the integrated app with an explicitly chosen workstation output:

    nix develop path:. --command env -u LD_LIBRARY_PATH \
      ./build/105e-slint/neurogenic --frontend slint \
      --audio "PipeWire Sound Server" --no-reopen-last

If that output is not installed, use Setup to inspect the enumerated outputs
and select one by its displayed name. Then:

1. Select the Sequencer page with F2.
2. Select or create a pattern with the contextual buttons; confirm with
   Enter, and enter a name through the shared text-entry overlay.
3. Select a track, choose its existing instrument on Sound, and select a step
   with the DATA/navigation controls or a pad.
4. Press a pad to enter a note. Select the event and adjust pitch, velocity,
   duration, and timing with the contextual encoders.
5. Use PageUp/PageDown or the contextual page actions for longer patterns.
   Space starts/stops playback; the sequencer page publishes the current
   playhead.
6. Use the existing copy/paste/clear and G/Shift-J undo/redo actions.
7. Save from the project action, then reopen the saved project and verify the
   pattern name, notes, instrument, and edits remain.

## Keyboard reference

F1–F8 select primary pages; Shift+F1–F8 select their secondary destinations.
Q W E R T Y U I are contextual buttons. Pads are 1–8 and Z X C V B N M ,.
Encoders 1–4 are F9–F12; encoders 5–8 are - = / \. Shift makes encoder
adjustment fine and counter-clockwise. [ and ] adjust DATA, arrows and Tab
navigate, Enter confirms, Escape cancels, Space plays/stops, and focus-loss
cleanup is exposed through SlintFrontendAdapter::keyboard_focus_lost().
Printable keys remain text-entry input while the shared text-entry overlay is
open.

Physical controller acceptance, physical audio/MIDI, interactive desktop
acceptance, and subjective listening remain NOT RUN.
