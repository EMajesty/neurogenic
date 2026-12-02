# Task 104B validation

Baseline: `0acd8da6edbec7041a6ad33531373ddcfeb8473a`.

Status: software production milestone complete. Physical listening and G10
performance are **NOT RUN**.

## Implemented evidence

- `fx.granular.v1` is a functional registered stereo effect with 54 stable
  descriptor parameters and zero declared fixed latency.
- The prepared eight-second stereo ring uses monotonic absolute addressing,
  validates unwritten/future/expired reads, and costs 3,072,000 bytes at 48 kHz.
- Focused lifecycle tests prove exact fully-dry PCM, finite audible wet PCM,
  frozen-history continuation, bounded maximum feedback and reset retirement.
- `audio.granular-effect` inserts the effect through ApplicationService,
  processes an ordinary subtractive-synth track, captures audible PCM, freezes,
  saves and reopens through a fresh fixture.
- Shared grain admission is the same strict deterministic two-cloud authority
  used by the production granular instrument.

## Validation matrix

- Dependency-enabled development CTest: **69/69 passed** (14.98 s).
- ASan/UBSan: binaries built successfully. LeakSanitizer cannot start under the
  managed ptrace environment, so the complete suite ran with
  `ASAN_OPTIONS=detect_leaks=0`: **68/69 initial passes**, with only
  `neurogenic_preset_tests` exceeding its load-sensitive timeout; its isolated
  rerun passed **1/1** in 8.22 s. No sanitizer diagnostic occurred.
- Production generated-Slint CTest: **73/73 passed** (45.98 s), including both
  rendered resolutions, missing-display and frontend-preflight coverage.
- Declarative audio group: **4 workflows passed**; the new granular-effect
  workflow executed 28 operations and 6 assertions. Seven listening captures
  executed 41 operations.
- CMake-installed production tree: headless Null-device enumeration and
  protocol 1.3 byte-stream simulator passed with `LD_LIBRARY_PATH` removed.
  Protocol 1.4 remains covered by production CTest.
- Local default, KMS and flake checks: **BLOCKED**. Each connected to the Nix
  daemon only outside the sandbox, emitted no evaluation/build output and was
  interrupted by its bounded 60-second timeout. No local Nix pass is claimed.
- GitHub Actions run 46865054785 for the separate CI correction is still in
  progress at this record: native AArch64 and Slint jobs passed; locked x86
  flake, package, closure and headless smoke steps passed; sanitizer build/test
  remained active. The feature commit requires its own CI result.

Focused TSan and a fresh feature-revision AArch64 run were not completed in the
local managed environment; CI/local development results are not relabeled as
those checks.

## Performance

Measured on the current shared x86-64 development host at 48 kHz, with 128
samples per case and no deadline overruns:

| Grains | Block | Linear median / p95 / peak | Cubic median / p95 / peak |
| ---: | ---: | ---: | ---: |
| 64 | 64 | 152 / 165 / 336 us | 186 / 192 / 199 us |
| 64 | 128 | 314 / 326 / 416 us | 370 / 400 / 502 us |
| 64 | 256 | 606 / 635 / 642 us | 763 / 892 / 1,311 us |
| 128 | 128 | 568 / 623 / 731 us | 710 / 744 / 789 us |
| 256 | 128 | 1,107 / 1,163 / 1,199 us | 1,443 / 1,513 / 1,961 us |

Feedback 0.6 produced comparable distributions; it did not cause an overrun.
Each instance prepares 3,072,000 history bytes plus two fixed kernel pools.
The short shared-host samples are engineering evidence, not G10/N150
guarantees and not a controlled comparison with Task 104A4 host load.

## Known limitations

- A custom live-history waveform/activity UI is not implemented; generic FX
  controls are complete and the bounded diagnostic snapshot contract is ready.
- Volatile rolling history is deliberately not project or preset state.
- Engine-wide maximum-density admission remains a measured deployment budget,
  not an unlimited guarantee.
- Hardware audio, subjective listening and G10/N150 timing remain pending.
