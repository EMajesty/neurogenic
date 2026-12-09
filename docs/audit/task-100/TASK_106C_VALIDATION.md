# Task 106C — Practical sampler and slicing workflow

## Implementation

The existing native sampler services remain authoritative. This task audited
and exercised the complete workflow rather than adding a second sampler path:

- WAV browsing/loading, asynchronous decode and bounded waveform metadata stay
  on the control side; failed loads retain the previous active immutable slot.
- Sample pages expose waveform zoom/navigation, preview, manual slices,
  equal/transient slicing, slice deletion and stable pad assignment.
- Nondestructive regions support bounded start/end, loop and loop boundaries,
  fades, gain, forward/reverse direction, preview and pad assignment.
- Native sampler pad settings persist playback mode, pitch/fine tuning, gain,
  reverse, envelopes and stretch metadata through the existing sidecar/project
  path. Missing sample files remain authored references.
- The application workflow covers region edits, looping, reverse playback
  metadata, pad settings, invalid boundary rejection, missing-file failure
  preservation, rendered audio, and project reopen.
- Slint keyboard events now pass their real Shift/Ctrl/Alt modifier state.
  Encoder keys support coarse clockwise, coarse counter-clockwise, fine
  clockwise and fine counter-clockwise adjustment on ordinary keyboards.

The current `neurogenic-control` checkout was inspected at revision
`cdfc766c85b145fdfd5a6e5bb9dd38a06a767968`. Its current manifest/protocol
describes 58 buttons, 16 pads, nine rotary encoders (eight contextual plus
DATA), and optional contextual encoder pushes. No physical layout was changed
or inferred from an obsolete eight-encoders-above-screen description.

## Exact validation

Development build, at most four compile jobs:

    cmake --build build/105d-dev --parallel 4

Result: PASS.

Integrated Slint build:

    cmake --build build/105e-slint --parallel 4

Result: PASS. Generated Slint headers emitted only the existing anonymous
struct pedantic warnings.

Focused serial workflow validation:

    ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
      -R 'neurogenic_slint_adapter_tests|neurogenic_workflows'

Result after the 106C changes: 4/4 PASS, including the application workflow,
audio regression workflow, declarative commit workflow, and Slint adapter
keyboard/modifier coverage.

Full development CTest:

    ctest --test-dir build/105d-dev --output-on-failure --parallel 1

Result: 75/75 PASS in 17.72 seconds.

The 106B recursive step-lock correction remains covered by the workflow and
Slint adapter tests. The sanitizer targets rebuilt successfully with four
compile jobs. CTest could not use the sanitizer configuration because its
LeakSanitizer runtime aborted before CTest's required output regex and the
sanitizer tree did not contain `neurogenic-scenario-runner` for tests 70/71.
With leak detection disabled only for this known sanitizer-runtime issue, the
two focused binaries passed directly:

    ASAN_OPTIONS=detect_leaks=0 LSAN_OPTIONS=detect_leaks=0 \
      ./build/105d-sanitize/neurogenic_slint_adapter_tests
    ASAN_OPTIONS=detect_leaks=0 LSAN_OPTIONS=detect_leaks=0 \
      ./build/105d-sanitize/neurogenic_workflows

Result: 2/2 direct focused sanitizer binaries PASS; the sanitizer CTest
invocation is recorded as unavailable rather than a clean sanitizer suite.

Repository-required checks not run in this task session: `nix build`, `nix
flake check`, and the explicit headless device-enumeration smoke command. The
task constraints requested reuse of existing development artifacts and no
unnecessary full Nix builds. Physical hardware, interactive desktop use and
subjective listening acceptance remain NOT RUN.

## Interactive sampler walkthrough

Launch the integrated app with an explicitly chosen workstation output:

    nix develop path:. --command env -u LD_LIBRARY_PATH \
      ./build/105e-slint/neurogenic --frontend slint \
      --audio "PipeWire Sound Server" --no-reopen-last

1. Select the Sample page with F3 and choose a slot.
2. Use Browse sample files, select a supported WAV, and wait for `Ready` and
   waveform metadata before previewing it.
3. Create a slice from the waveform or use equal slicing; select a slice and
   assign it to a pad. Use the region controls for nondestructive start/end,
   loop and fade edits.
4. On Sound, select the native sampler track and adjust mode, pitch, fine,
   gain or reverse settings. Use the pads to audition the result.
5. On Sequencer, select the sampler track, enter pad notes, edit velocity and
   duration, and press Space to play. The sampler follows the normal mixer and
   effect routing.
6. Save the project, close/reopen it, and verify the sample path, slices,
   region boundaries, pad mapping and playback settings.

If the source WAV is moved or missing, the project keeps its reference and
metadata; relink it explicitly instead of silently substituting another file.
