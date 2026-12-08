# Task 106A — Desktop controller emulation and keyboard navigation

## Implementation

Desktop keyboard input remains in `SlintFrontendAdapter`, alongside the
existing Slint controller callbacks. It dispatches the same semantic
application actions and parameter paths used by the Reference Controller V2
profile; it does not add a desktop-only application authority.

The mapping covers the eight primary and eight shifted reference destinations,
eight contextual functions, sixteen held performance pads, navigation and DATA
adjustment, eight contextual encoders in both directions, editing actions,
transport actions, Shift press/release, and intentional key-repeat behavior.
Printable input is handed to the shared text-entry model while a text-entry
overlay is active. Held keys are edge-tracked, duplicate key-down events do not
repeat edge-triggered actions, and `keyboard_focus_lost()` releases held pads
and Shift. Adapter shutdown performs the same cleanup. The authoritative
physical inventory and owner-authored UI assets were not changed.

The concise reference is [DESKTOP_CONTROLLER.md](../../DESKTOP_CONTROLLER.md).
The Reference Controller V2 specification defines no encoder push controls;
the desktop mapping therefore does not invent one. Enter remains the semantic
navigation/data confirmation action.

## Exact validation commands and results

The existing dependency-enabled development build was reused with at most four
compile jobs:

```text
cmake --build build/105d-dev --parallel 4
```

Result: **PASS**.

The Slint frontend and integrated application were rebuilt:

```text
cmake --build build/105e-slint --target neurogenic-slint --parallel 4
cmake --build build/105e-slint --target neurogenic --parallel 4
```

Result: **PASS**. The build emitted only the existing upstream Slint generated
header pedantic warnings about anonymous structs.

Focused controller/navigation coverage was run serially:

```text
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
  -R '^(neurogenic_slint_adapter_tests|neurogenic_reference_controller_tests|neurogenic_controller_mapping_authoring_tests|neurogenic_interaction_navigation_tests|neurogenic_controller_v2_protocol_tests|neurogenic_controller_v2_protocol_14_tests)$'
```

Result: **6/6 PASS**, 1.06 seconds. This includes deterministic checks for
shifted pages, all sixteen desktop pad routes, encoder direction/fine mode,
navigation confirmation, text-entry shortcut isolation, focus-loss modifier
cleanup and existing physical-controller semantic behavior.

The full development suite was run serially:

```text
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
```

Result: **74/75 passed**, 1 failed. The only failure was
`neurogenic_process_shutdown_tests`, which could not find the workstation
PipeWire output while its headless startup preference requested
`PipeWire Sound Server`:

```text
audio backend 'Null (explicit headless selection; ALSA 1.2.15.3 linked)' \
found no output matching: PipeWire Sound Server
```

The test was rerun individually with the same result. This is an unavailable
workstation audio-runtime condition, not a controller test failure; no system
configuration was changed. The previously validated 105F full suite passed
when that backend was available.

## Launch command

```text
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105e-slint/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

For UI-only launch without opening the audio device:

```text
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105e-slint/neurogenic-slint --width 1280 --height 800
```

The desktop compositor was not available during the 105F workstation check,
so this report does not claim an interactive desktop launch. Physical
controller, hardware audio/MIDI and subjective listening acceptance remain
**NOT RUN**. `nix build` and `nix flake check` were not run because the task
explicitly prohibits full Nix builds.
