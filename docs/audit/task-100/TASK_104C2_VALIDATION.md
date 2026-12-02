# Task 104C2 validation

Date: 2026-12-02. Baseline: `6855a83f2c516954729536435c8df6f89c415916`.

## Delivered

- Explicit prepared, queued, audio-copying, cancellation-requested,
  acknowledged, published and retired bank ownership. Cancellation does not
  permit reuse until callback acknowledgement; stale completions cannot publish.
- Immutable sample length is finalized before queueing. Coherent bounded
  publications cover history, source selection, region metadata and progress.
- Source type/identity activate together at a callback boundary and invalidate
  history generation. Exact requests reject stale or insufficient ranges.
- Application actions select/enable capture, retain/cancel/clear, bind volatile
  regions independently to granular Cloud A/B and explicitly commit through
  `SampleManager`. Snapshot state distinguishes acceptance from completion.
- Physical input, track/group post-fader, auxiliary return and master pre/post
  taps use existing routing. Unavailable sources never silently fall back.
- The generic Sound Sources picker exposes capture controls and retained A/B.
  Volatile project save is rejected until explicit commit and persistent rebind.

## Automated evidence

- Development build and CTest: 71/71 passed.
- Focused true-concurrency and deterministic rolling-capture tests passed,
  including cancellation races, reuse, two requests, old immutable consumers,
  source changes, snapshot publication and reset.
- `neurogenic_live_capture_application_tests` passed with injected stereo input,
  retain/cancel acknowledgement, actual granular PCM, library commit, missing
  source and volatile-save policy.
- `device.live-capture-retained`: 51 operations and 9 assertions; production PCM
  proves distinct A/B retained sources after eight seconds of history overwrite,
  source-aware MIDI release and PANIC.
- Generic Slint Sources picker and incremental-publication regressions passed.
- Separate Slint CTest: 75/75 passed. Production CTest: 75/75 passed.
- ASan/UBSan initially passed 70/71; the sole failure was an instrumented test
  stack overflow. Moving that test's substantial application fixture to explicit
  heap ownership made the focused sanitizer regression pass; the entire suite
  was not rerun after that fixture-only correction.
- Focused ThreadSanitizer rolling-capture concurrency test passed.
- Headless explicit Null device enumeration passed.
- Nix build and flake check were bounded but interrupted without useful output
  in the managed environment. Physical hardware was not run.

## Performance

At 48 kHz with the 4096-frame budget and eight-second regions, one request
completed in 94 callbacks and two fair concurrent requests in 188. Across 64,
128 and 256-frame callback fixtures, median cost was 24.7–26.0 us, p95
27.5–31.1 us and peak 30.2–48.0 us. No request expired. Prepared memory was
15,360,000 bytes. These desktop results are not G10/N150 guarantees.

## Remaining limitations

Clouds consume retained immutable regions, not mutable live history. Beat/bar
shortcuts use current tempo and cannot reconstruct exact historical boundaries
across tempo changes. Commit cancellation after sample publication, a polished
waveform editor, subjective listening, physical controller operation and
physical audio-interface acceptance remain open.
