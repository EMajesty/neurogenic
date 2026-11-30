# Task 101F validation

Baseline: `bcf74e6b669be2e9877d2305135ecb7ab51bcb60`.

## Implemented evidence

- Transfer compatibility is precomputed on the control thread. Callback
  activation validates graph generation, bounded source index and numeric
  instance identity; it performs no stable-string or vector comparison.
- Live parameter events no longer make compatible delay/synth processors
  ineligible. Exact uninterrupted/reference tests cover a changed feedback
  value and a changed synth cutoff before transfer.
- The synth factory uses the legacy 32-voice default.
- `sample.main` has a functional host-rendered lifecycle adapter. Deterministic
  mixer PCM proves it consumes the one existing rendered track buffer without
  duplication.
- Prepared asset tests prove stable identity/version validation and immutable
  owner retention after the original control-thread owner is released.
- Project tests prove atomic single-owner sampler migration with sample/slice
  preservation and retention of shared sampler configurations.

## Validation results

- Development CTest: **55/55 passed** (5.95 s final rerun; the pre-fix baseline
  run was 6.22 s).
- ASan/UBSan CTest: **55/55 passed** (32.67 s) with both sanitizers enabled.
  The first run exposed a test-only stack overflow from automatic `AudioEngine`
  fixtures; moving those long-lived fixtures to heap ownership fixed the cause,
  and the complete rerun passed. LeakSanitizer alone remains disabled because
  the managed ptrace runner cannot start it.
- Focused pinned-dependency ThreadSanitizer transaction/lifecycle CTest:
  **2/2 passed** (2.04 s), with no TSan diagnostic.
- Separate Slint CTest: **58/58 passed** (14.24 s), including generated
  callbacks and software rendering at both supported resolutions.
- Production CTest: **58/58 passed** (7.27 s).
- A CMake-installed production tree was exercised with `LD_LIBRARY_PATH`
  removed. Headless device enumeration passed with the explicit Null backend;
  the installed protocol 1.3 simulator and protocol 1.4 self-test both passed.

The production integrated benchmark reports **504,081 ns peak callback**, zero
deadline overruns, zero MIDI drops and zero recording overflows. The comparable
`generic_native_fx_8_tracks_2_each` case is **51,267 ns/256-frame block**,
**104.031x realtime**, and **53,051,392 resident bytes** (Task 101E: 51,859 ns,
102.843x and 53,112,832 bytes; -1.1% time and -0.1% memory, subject to host
load). Representative sampler results include **67,998 ns** for 48 kHz sample
playback, **115,914 ns** for 32 overlapping slice voices and **217,327 ns** for
the integrated eight-sampler/four-synth/modulation/aux/record/MIDI workload.

Slint medians are **73,868 ns idle**, **278,770 ns full** and **96,801 ns
incremental** (Task 101E: 72,796 / 281,386 / 95,749 ns; +1.5%, -0.9%, +1.1%).
These host samples are regression indicators, not latency guarantees.

`timeout 90s nix build path:.#default --no-link -L`, `timeout 60s nix build
path:.#kms --no-link -L` and `timeout 60s nix flake check path:. -L` were each
run through the available daemon. Every command produced no evaluation or build
log and exited 124 at its explicit bound. Consequently the default package,
KMS package, flake checks and flake-owned renderer-independent AArch64
cross-build are **INCOMPLETE**, not passing. The exact owner-side commands are
the three commands above without `timeout`.

The shared prepared-event capacity remains 256 events per block, the authored
graph limit remains 16 devices, the prepared asset table admits 32 immutable
versions, and the production sampler keeps the existing shared voice budget.
Overflow and non-migratable configurations retain explicit diagnostics or the
complete legacy compatibility representation; no capacity was increased merely
to make the migration pass.

## Accurate limitations

The production sampler remains a shared engine-owned voice/version service
behind the registered lifecycle adapter. Multi-track shared sampler instances,
voice-local synth modulation, shared synth instances and legacy preset/Scene
destinations retain compatibility paths. Physical audio, MIDI, display, touch,
controller and G10 appliance acceptance are **NOT RUN**.
