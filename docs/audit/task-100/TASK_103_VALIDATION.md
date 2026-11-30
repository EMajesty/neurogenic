# Task 103 validation

Baseline: `dfbd670e2edbf3048d3f7339fd2ed2a7466cdb62`.

Task 103 adds a fixed 16-voice/256-grain shared kernel, immutable source views,
four windows, linear/cubic interpolation, deterministic periodic/random/explicit
scheduling, stop/wrap/clamp boundaries, signed playback, stereo accumulation,
an experimental SDK wrapper, listening modes, tests and benchmark.

The final software matrix is recorded below. Physical audio, display,
controller-hardware and G10 acceptance are NOT RUN.

## Focused evidence

- periodic 100 grains/s at 1 kHz starts exactly 11 grains in frames 0–100;
- seeded randomized cubic output is exactly equal across 4096-frame and
  31/257/3/1024/511/2000/270 callback partitions;
- a different seed changes output;
- 256 grains are admitted and ten further starts are rejected without stealing;
- single-frame wrap/high-pitch processing stays finite;
- the SDK reference wrapper validates, retains a prepared asset, captures NDS2
  state and emits audible sample-offset PCM through `PreparedDeviceGraph`;
- offline rendering uses 127-frame blocks and reports no non-finite samples.

## Validation matrix

- Development CTest: **59/59 passed** (6.27 s).
- ASan/UBSan CTest: **59/59 passed** with
  `ASAN_OPTIONS=detect_leaks=0`; the final log contains 59 test records, 23
  direct passes and 36 required-regex passes, with no failure record.
- Focused ThreadSanitizer granular ownership/lifecycle executable: **1/1
  passed**. TSan complements but does not prove complete real-time safety.
- Separate Slint CTest: **62/62 passed** (10.80 s), including generated
  callbacks and both software-rendered reference resolutions.
- Production CTest: **62/62 passed** (9.09 s).
- SDK validator, oscillator renderer and granular renderer: **3/3 passed** in
  each applicable matrix.
- Installed headless runtime, protocol 1.3 simulator, protocol 1.4 self-test,
  SDK validator and granular renderer: PASS without `LD_LIBRARY_PATH`.
- Installed SDK template consumer: PASS. A second genuinely separate consumer
  linked and executed `granular::Kernel` through the installed SDK target: PASS.

Production integrated benchmark on an AMD Ryzen 7 7800X3D, Linux 7.3.0,
GCC 15.3.0, 48 kHz/256 frames reports **505,584 ns peak callback**, zero
deadline overruns, zero MIDI drops and zero recording overflows. The integrated
8-sample/4-synth scenario measured **217,434 ns/block** and the generic native
8-track/two-effect scenario **53,403 ns/block**. Task 102 samples were 569,577,
226,514 and 52,155 ns respectively; shared-host variation prevents attributing
the small mixed changes to the dormant reference device.

Granular kernel-only production samples at 48 kHz:

| Grains | Block | Linear | Cubic |
| ---: | ---: | ---: | ---: |
| 64 | 64 | 139,999 ns | 168,817 ns |
| 64 | 256 | 549,186 ns | 671,926 ns |
| 128 | 128 | 529,839 ns | 635,286 ns |
| 256 | 256 | 2,057,873 ns | 2,519,518 ns |

Four independent linear instances with 64 grains each and 128-frame blocks
measured **1,072,711 ns per host block**. The fixed object reports about 130
bytes per grain when shared kernel state is apportioned. These are desktop
samples, not G10 admission guarantees. Slint medians were **78,437 ns idle**,
**300,091 ns full** and **98,945 ns incremental** (Task 102: 75,972 / 276,698 /
92,342 ns); the shared host showed +3.2%, +8.5% and +7.1% variation.

Bounded 30-second attempts of `nix build path:.#default --no-link -L`, `nix
build path:.#kms --no-link -L`, and `nix flake check path:. -L` each produced
no evaluation/build output and were interrupted. Default, KMS, flake and the
flake-owned AArch64 cross-check are **INCOMPLETE**, not passing. Run those exact
commands without the bound on the owner environment.

## Limitations

The reference wrapper is experimental. It has no production asset browser,
note envelope, custom UI or project-authored traversal. Interpolation pitch can
alias. No live/ring source, feedback or transient-preserving time stretch is
implemented. Benchmark results are host samples, not G10 guarantees.
