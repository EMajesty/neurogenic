# Task 107D validation

## Scope and implementation

The existing `RecordingService`, mixer tap publication path,
`RecordingWorkflowCoordinator`, `SampleManager` and sample/slice services remain
the single recording authority. 107D closes their application workflow rather
than adding another recorder:

- Internal resampling through the existing `master-post` path is exercised by
  semantic application actions.
- The captured result is published as an immutable sample, sliced, assigned to
  a pad, given playback settings, sequenced and rendered.
- The result is exported as a float WAV, saved in the project, reopened through
  the normal sample preparation path, and rendered again.
- Cancellation, unavailable group sources, active-version preservation and
  exporting over the active source path are covered. An armed take stopped
  before its first callback fails without publishing an empty replacement.
- A live-loop source mapping correction now emits the action spelling
  `group-post-fader`, matching the application action contract.
- Recording export rejects a path equal to the prior or currently active source
  asset, preventing silent truncation of the source file. This check is
  control-side and does not affect the callback.

No new top-level page, physical control, sample authority or callback resource
was introduced. Existing bounded buffers, immutable sample publication and
non-realtime WAV/project work remain in force.

## Supported sources and limits

The normal recording actions support external mono/stereo, physical input,
master pre/post-effects, track, group pre/post-effects/post-fader, aux,
external-FX return and external-FX wet/dry mix. Track, group, aux and external
FX sources require an existing stable routing identity; invalid IDs are
rejected. The recorder is mono or stereo with a preallocated capacity of
60 seconds at the engine rate by default. Fixed-length captures are bounded by
the configured recorder capacity. Overflow completes with diagnostics and does
not replace an existing active sample.

The application test uses an internal master tap because physical audio input
is not available in this environment. Physical input availability, hardware
latency, monitoring and subjective recording quality remain owner acceptance.

## Commands and results

Commands run from the repository root with the existing dependency-enabled
development build and at most four compilation jobs:

```sh
cmake --build build/105d-dev --parallel 4 \
  --target neurogenic_workflows neurogenic_slint_adapter
build/105d-dev/neurogenic_workflows mixer-recording-external
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
  -R 'neurogenic_(workflows|live_loop|loop_recording_overdub|sample_processing|sample_analysis|device_lifecycle|prepared_transaction)'
cmake --build build/105d-dev --parallel 4
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
```

Results on 2026-12-09:

- Integrated workflow target and Slint adapter: PASS.
- `neurogenic_workflows mixer-recording-external`: PASS. The scenario records
  deterministic generated audio, publishes it, slices and sequences it,
  exports it, saves/reopens the project, verifies the restored asset and pad
  settings, and checks cancellation/source validation plus empty-take failure.
- Focused recording/sample/lifecycle selection: 9/9 PASS.
- Full serial development CTest: PASS, 75/75 tests.
- Headless device enumeration: PASS on the existing development executable;
  Null audio and ALSA raw MIDI were enumerated with no physical endpoints.

The existing CLAP, sampler, project and Slint tests remained green through the
full suite. No physical input/output, external cabling or subjective listening
was performed.

## Interactive walkthrough

Launch Neurogenic with the existing development environment:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105d-dev/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

In the controller-oriented recording/SAMPLE workflow:

1. Select an available source (`master-post` is the safe internal resample
   source) and an unused sample slot.
2. Arm, start, perform or play the source, then stop. Wait for the status to
   reach audio-active before editing.
3. Select the slot in SAMPLE/SLICE, create or edit slices, assign a slice to a
   pad, and adjust the existing pad playback controls.
4. Select the sampler track, target the pad's note, add a step and play the
   pattern.
5. Export to a new WAV path, save the project, close/reopen it, and wait for
   the sample status to become loaded before playback.

Unavailable physical inputs, nonexistent groups/tracks and invalid sample
   destinations report errors and remain unmapped. Cancellation leaves the
   previously active immutable sample version intact.

## Remaining limitations

Physical audio input/output, monitoring latency, external FX cabling and
subjective audio acceptance are NOT RUN. The default recorder is bounded to
one active take and its configured capacity; streaming very large captures and
multi-track audio recording are not implemented. WAV export is explicit and
project assets remain path-referenced rather than embedding PCM. Nix package
checks and sanitizer validation retain the environment limitations documented
by earlier milestone reports and were not used as substitutes for the passing
development CTest evidence above.
