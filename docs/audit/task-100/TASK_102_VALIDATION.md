# Task 102 validation

Baseline: `31fd93e9d61a90d7d5a715051d0e208dce175d94`.

Task 102 exposes SDK 0.1 as a C++20 source contract, installed CMake target,
explicit generated registration, three examples, validator and offline WAV
renderer. The graph ceiling is 32 instances; other callback/state bounds remain
explicit.

Final matrix results and environmental limitations are recorded before commit.
Physical G10/display/audio/MIDI/controller validation is NOT RUN; the owner is
waiting for the display before initial boot.

## Final matrix

- Development CTest: **57/57 passed** (8.80 s).
- ASan/UBSan CTest: **57/57 passed** (33.97 s), with
  `ASAN_OPTIONS=detect_leaks=0` because LeakSanitizer cannot run under the
  managed ptrace environment.
- Focused pinned-dependency ThreadSanitizer transaction/lifecycle tests:
  **2/2 passed** (2.08 s). An initial broad regex also selected an unbuilt
  diagnostics executable; the exact two-test selection passed.
- Separate Slint CTest: **60/60 passed** (10.35 s), including real generated
  callbacks and both software-rendered reference sizes.
- Production CTest: **60/60 passed** (7.22 s).
- SDK validator/offline renderer: **2/2 passed** in every applicable matrix.
- Installed SDK consumer: PASS from a separate source/build directory against
  `Neurogenic::neurogenic_device_sdk`.
- Source-linked host extension: PASS; the external example source and explicit
  registrar built into a clean host tree without core source edits.
- Installed headless runtime, protocol 1.3 simulator and protocol 1.4 self-test:
  PASS with `LD_LIBRARY_PATH` removed.

Production benchmark samples: integrated peak **569,577 ns**, zero deadline
overruns, MIDI drops and recording overflows; generic 8-track/2-effect workload
**52,155 ns/block**, 102.259x realtime, 53,387,264 resident bytes; integrated
8-sampler/4-synth workload **226,514 ns/block**, 23.545x realtime, 87,109,632
resident bytes. Task 101F reported 504,081 ns, 51,267 ns and 217,327 ns
respectively; the increases are +13.0%, +1.7% and +4.2% on a noisy shared host.
No callback regression is attributed solely to the dormant SDK interface.

Slint medians are 75,972 ns idle, 276,698 ns full and 92,342 ns incremental
(Task 101F: 73,868 / 278,770 / 96,801 ns; +2.8%, -0.7%, -4.6%).

Bounded daemon attempts—`timeout 60s nix build path:.#default --no-link -L`,
`timeout 45s nix build path:.#kms --no-link -L`, and `timeout 45s nix flake
check path:. -L`—produced no evaluation/build output and exited 124. Default,
KMS, flake and flake-owned AArch64 checks are **INCOMPLETE**, not passing. Run
the same commands without `timeout` on the owner environment.

## Limitations

The SDK is source-linked, shares the host compiler, and exposes no stable ABI.
The TOML manifest is deliberately small validation metadata; compiled
descriptors remain authoritative. Prepared assets can be injected into device
preparation and retained immutably, but project-to-SDK asset selection remains
host-authoring policy. The examples inherit the already-tested generic
controller/Slint/automation/macro paths; no new device-specific presentation
was added. Physical hardware remains NOT RUN.
