# Task 108B validation

## Scope

108B adds a dedicated dual-cloud presentation inside the existing SOUND
workflow for `synth.granular.v1`. It reuses the generic device descriptor,
parameter-bank and source-assignment authorities; it does not add a page,
physical control or second parameter model.

The new presentation reports Cloud A and Cloud B independently, including
source identity, readiness/missing state, selected cloud, active parameter
context, source position and scan values. When a cloud references a loaded
sample, the UI receives bounded 64-point left/right waveform peaks from the
immutable active sample on the non-realtime application/UI path. Retained
regions are identified without attempting to transfer their audio ownership.

Grain activity is deliberately labelled unavailable. No decorative animation
or parameter-derived activity is presented as engine telemetry. The generic
presentation remains the fallback for unsupported devices and all stable
granular parameters remain reachable through the existing contextual banks.

## Implementation and interaction

Cloud A/B selection uses the existing semantic device-instance selection and
parameter-page selection actions. Assigning a source continues through the
existing granular asset workflow. A selected cloud is shown in the SOUND
header, its source status is visible beside the independent waveform, and the
selected parameter context is displayed as the active bank. Missing,
unassigned and retained-but-not-persisted sources have explicit status text.

The waveform is a visualization of the active immutable sample version, not
audio-thread state. It is refreshed with the normal copied UI snapshot and is
bounded to 64 points per channel. No allocation, lock, file access, waveform
analysis or resource destruction was added to the audio callback.

## Exact validation commands and results

Commands were run from the repository root with at most four compilation jobs
and serial CTest execution.

```sh
cmake --build build/105d-dev --parallel 4
```

PASS. The dependency-enabled CLAP build completed.

```sh
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
```

PASS: **75/75** tests, 18.11 seconds.

Focused granular/lifecycle/presentation validation:

```sh
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
  -R 'neurogenic_(slint_adapter|granular|device_lifecycle|device_parameter)'
build/105d-dev/neurogenic_slint_adapter_tests
```

PASS: **5/5** CTest cases and the direct adapter test. The adapter output
confirmed independent source readiness and waveform identity.

The focused sanitizer build was run as:

```sh
cmake --build build/105d-sanitize --target neurogenic_slint_adapter_tests --parallel 4
ASAN_OPTIONS=detect_leaks=0 LSAN_OPTIONS=detect_leaks=0 \
  build/105d-sanitize/neurogenic_slint_adapter_tests
```

PASS. AddressSanitizer/UndefinedBehaviorSanitizer adapter execution passed;
LeakSanitizer remained disabled because this workstation environment cannot
start its leak runtime, as in the established validation workflow.

The headless device-enumeration smoke test passed:

```sh
env -u LD_LIBRARY_PATH build/105d-dev/neurogenic --headless --list-devices
```

It reported explicit Null audio and ALSA raw MIDI backends, with no physical
endpoints discovered.

The integrated Slint tree was rebuilt with:

```sh
cmake --build build/105e-slint --target neurogenic_slint --parallel 4
```

The Slint generated sources, dependencies, engine, adapter and
`src/ui/slint_frontend.cpp` all compiled successfully. The final executable
relink did not complete in the restricted workstation build wrapper and the
existing executable timestamps remained unchanged, so the integrated target
is recorded as **PARTIAL / not accepted as a completed link**. No source
compile error was observed. This is a validation-environment limitation, not
a claim that the stale executable contains 108B.

The following checks were not run because the user explicitly prohibited full
Nix builds in the restricted Codex sandbox:

```sh
nix build path:. --no-link
nix flake check path:.
```

## Screenshots and owner launch

No screenshots were generated. The available renderer-independent tests do
not capture a real Slint window, and the integrated Slint executable did not
finish relinking in this environment. An owner with a graphical Nix session
can capture both required sizes with:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105e-slint/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

Resize the window to 1920x1200 and 1280x800, select a granular instrument,
assign both clouds, and capture the SOUND page. This is an owner-run capture
procedure, not evidence of interactive acceptance.

The ordinary development launch command is:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105d-dev/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

## Remaining limitations

- The engine does not currently publish bounded actual active-grain position
  telemetry, so the presentation explicitly says that activity telemetry is
  unavailable.
- Retained rolling-buffer versions have identity/status presentation but no
  arbitrary retained-version browser or direct mutable-history binding.
- Screenshot capture, interactive desktop acceptance, physical controller or
  audio/MIDI acceptance, and subjective listening are **NOT RUN**.
- Nix build and flake checks were not available in the restricted sandbox.
