# Task 104D validation

Date: 2026-12-02. Baseline: `bf672f8391a5376fb3dd03db83caa535f3d924b0`.

## Implemented evidence

- `synth.drone.v1` is a common prepared native instrument with 40 stable
  descriptors and eight generic pages.
- Fixed storage admits eight pitched voices and one independent continuous
  voice. Full `NoteIdentity` controls release and deterministic oldest-voice
  stealing.
- Three oscillators, phase/ring/cross interaction, delayed feedback,
  wavefold/drive, six stereo resonator states per voice and seeded slow/random
  modulation execute inside the bounded callback.
- Focused tests prove registration, continuous PCM, explicit PANIC resume
  latch, pitched energy, bounded release, exact callback-partition invariance,
  authored state capture and four seconds of finite extreme output.
- `audio.drone-musical` proves ordinary insertion, generic parameter authoring,
  continuous and MIDI PCM, stereo movement, save/reopen and PANIC: 37 operations
  and 10 assertions.
- `listening.drone-starting-points` renders eight deterministic examples.

## Validation matrix

- Dependency-enabled development: 72/72 CTest tests passed (24.05 s).
- ASan/UBSan: build passed and 72/72 tests passed (26.69 s) with
  `ASAN_OPTIONS=detect_leaks=0`. LeakSanitizer cannot run under the managed
  ptrace wrapper; the initial unqualified run therefore failed uniformly at
  LSan initialization rather than in product code.
- Separate Slint build: 76/76 tests passed (20.56 s), including both rendered
  resolutions and frontend preflight coverage.
- Production build: 76/76 tests passed (7.51 s).
- Production workflow `audio.drone-musical`: 37 operations and 10 assertions
  passed. The eight-render listening workflow completed 40 operations.

The production benchmark used an AMD Ryzen 7 7800X3D, 48 kHz, 256 measured
iterations, and a 1,744-byte processor object. Representative 128-frame
results were: continuous default 17.5 us median / 21.8 us p95 / 34.9 us peak;
four pitched voices 72.1 / 78.7 / 89.5 us; eight pitched voices 149.2 / 161.0 /
175.7 us; and eight extreme voices 152.3 / 164.1 / 178.5 us. All 24 benchmark
configurations (64/128/256 frames, default/extreme, continuous/1/4/8 voices)
reported zero deadline overruns. These desktop measurements are not G10 or
N150 guarantees.

An installed production tree passed clean-environment headless device
enumeration with explicit Null audio and no `LD_LIBRARY_PATH`. Both
`nix build path:. --no-link` and `nix flake check path:. --no-build` produced no
output for bounded 90/60-second diagnostic windows and were interrupted; this
is the recurring managed-environment Nix stall, not a reported pass. CI run 162
for the baseline was owner-observed successful; this revision requires its own
workflow result and does not inherit that status.

Subjective listening, physical controller focus, physical audio, thermal and
G10/N150 performance are **NOT RUN**. A custom visualization, glide,
oversampling and installed factory-preset packages remain deferred.

The contradictory pre-104C2 section in `LIVE_GRANULAR_CAPTURE.md` was removed.
That document now records retained identity allocation, bounded old-version
discovery, failed-publication file provenance and lazy capture preparation as
explicit follow-ups. No capture runtime was redesigned in this milestone.
