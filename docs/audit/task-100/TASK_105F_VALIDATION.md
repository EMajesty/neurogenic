# Task 105F — Interactive acceptance readiness and complete CLAP workflow validation

## Changes

105F keeps the existing Slint pages, controller layout and generic device
authority. The application-level CLAP fixture workflow now runs its audio
callback on a separate thread, authors a sequencer step, renders nonzero
instrument audio through the fixture gain effect, exercises direct note and
parameter actions, saves and reopens a project, verifies stable plugin
identities, parameter values and bounded opaque state, and reopens the same
project without authorization to verify missing-plugin placeholders preserve
the original identities.

Prepared device graphs now capture bounded processor-owned state before the
audio callback can activate them. This is a control-thread operation and does
not add allocation, locking, I/O or destruction to the callback. The fixture
was also corrected to use the plugin instance passed to `process`, so an
instrument and effect can be used together without sharing test state.

## Development validation

The existing cached dependency-enabled build was reused. Compilation was
bounded to four jobs:

```text
cmake --build build/105d-dev --parallel 4
```

Result: **PASS**.

Full CTest was run serially as required:

```text
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
```

Result: **75/75 PASS**, 17.09 seconds.

Focused CLAP and UI/lifecycle validation:

```text
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
  -R '^(neurogenic_clap_tests|neurogenic_clap_workflow_tests|neurogenic_device_lifecycle_tests|neurogenic_device_parameter_tests|neurogenic_controller_mapping_authoring_tests|neurogenic_interaction_navigation_tests|neurogenic_slint_adapter_tests)$'
```

Result: **7/7 PASS**, 4.71 seconds. The new application fixture specifically
verified discovery, explicit authorization, track creation, sequencer note
rendering, effect routing, generic parameter edits, project round-trip,
opaque state, missing-plugin recovery and identity preservation.

The sanitizer build was refreshed and run serially:

```text
cmake --build build/105d-sanitize --target \
  neurogenic_clap_tests neurogenic_clap_workflow_tests \
  neurogenic_device_lifecycle_tests neurogenic_device_parameter_tests \
  --parallel 4
ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build/105d-sanitize \
  --output-on-failure --parallel 1 \
  -R '^(neurogenic_clap_tests|neurogenic_clap_workflow_tests|neurogenic_device_lifecycle_tests|neurogenic_device_parameter_tests)$'
```

Result: **4/4 PASS**, 8.92 seconds. Leak detection remains disabled for the
existing CLAP test-local replacement allocator, as documented in 105D.

After the final application-fixture assertion was added, the workflow was
rechecked under the same sanitizer build:

```text
cmake --build build/105d-sanitize --target neurogenic_clap_workflow_tests \
  --parallel 4
ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build/105d-sanitize \
  --output-on-failure --parallel 1 -R '^neurogenic_clap_workflow_tests$'
```

Result: **1/1 PASS**, 0.49 seconds.

The Slint development build reused cached Slint and Corrosion sources:

```text
cmake --build build/105e-slint --target neurogenic-slint \
  --parallel 4
cmake --build build/105e-slint --target neurogenic-clap-scanner \
  --parallel 4
cmake --build build/105e-slint --target neurogenic --parallel 4
```

Result: **PASS**. The Slint frontend, scanner and integrated application
linked successfully. `neurogenic-slint --help` also passed.

The clean-environment device check was:

```text
env -u LD_LIBRARY_PATH build/105e-slint/neurogenic --list-devices
```

Result: **PASS**. ALSA enumerated the discard device, PipeWire Sound Server
and Default ALSA Output. No MIDI input or output endpoints were present.

The scanner was verified against the deterministic fixture:

```text
env -u LD_LIBRARY_PATH build/105e-slint/neurogenic-clap-scanner \
  build/105d-dev/fixture-gain.clap
```

Result: **PASS**, emitting the expected stable descriptor metadata. The
scanner is beside the Slint executable, which is the location used by the
standard Setup scan action.

## Launch and interactive acceptance

From the repository in the existing Nix development environment, the owner
should select a real output explicitly and launch the integrated application:

```text
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105e-slint/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

The alternative direct frontend executable is useful for UI-only checks but
does not open the physical audio device itself:

```text
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105e-slint/neurogenic-slint --width 1280 --height 800
```

The application command-line device list currently reports these workstation
choices: `Discard all samples`, `PipeWire Sound Server`, and `Default ALSA
Output`. Setup audio selection should be verified before playing; do not
accept Null/discard audio as musical output.

Keyboard controls currently wired into the Slint controller abstraction are:

- `Space`: play/stop transport;
- `Shift`: hold the semantic shift modifier;
- `1`–`8`: trigger the corresponding performance pads;
- `F1`–`F8`: select the corresponding contextual page.

The existing Slint adapter does not yet provide a complete arrow/Enter
keyboard navigation layer for every page. Mouse/touch and the physical
controller remain required for some selection, project-dialog and encoder
interactions. This is documented as an acceptance limitation rather than a
new page or hardware-layout change.

Short owner walkthrough:

1. Launch with the explicit PipeWire output command above and confirm the
   Setup audio status names that output.
2. In Setup → CLAP, scan standard locations. Review identity, type,
   availability and untrusted status; authorize only an installed plugin the
   owner has reviewed.
3. Create/select a track in the normal workflow and choose the authorized
   instrument in SOUND/PRESET. Enter a short step pattern, press Space, and
   listen through the selected output.
4. Use the existing eight contextual encoders and parameter pages/banks to
   edit the plugin sound. Verify names and value feedback.
5. In MIX/FX, insert the authorized effect and edit its parameters.
6. Save the project, close/reopen it, and verify plugin identity, parameter
   values and state. Remove the plugin from availability and reopen again to
   verify a preserved missing instance rather than substitution.

No plugin is downloaded, installed or automatically authorized. The fixture
workflow is deterministic and automated; installed third-party plugins were
not authorized during this validation.

## Environment limitations

The Slint binaries compile and the headless/rendered Slint checks pass, but a
real desktop launch was attempted and could not initialize this workstation's
display session. `WAYLAND_DISPLAY=wayland-1` was present but no compositor was
available; forcing X11 then failed to connect to `DISPLAY=:0`. No system
configuration was changed. The exact attempts were:

```text
env -u LD_LIBRARY_PATH timeout 3s \
  build/105e-slint/neurogenic-slint --width 1024 --height 600
env -u LD_LIBRARY_PATH WAYLAND_DISPLAY= SLINT_BACKEND=winit-x11 \
  timeout 3s build/105e-slint/neurogenic-slint --width 1024 --height 600
```

Both terminated with the expected environment errors (`Could not find
wayland compositor` / `Failed to open connection to X server`). Interactive
frontend acceptance therefore remains **NOT RUN**. Physical audio/MIDI
hardware and subjective listening acceptance remain **NOT RUN**. `nix build`
and `nix flake check` were not run per the task constraint to avoid full Nix
builds.
