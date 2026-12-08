# Task 105C-R1 — CLAP graph integration and lifecycle corrections

## Scope

This revision incorporates the verified 105C implementation from PR #7
(`69a9288ff6c36f61ebe9f6e626934a6c2883cd91`, direct child of baseline
`32ec68734bd41dd0c756fd405382bcf998eca1c7`) and corrects two lifecycle review
findings. It does not begin 105D generic UI or persistence work.

## Corrections

- `PreparedDeviceGraph::prepare()` rejects replacement while its runtime is
  active, before allocating a candidate. The existing active runtime remains
  untouched; after callback deactivation, failed preparation remains
  transactional.
- CLAP processing ownership is claimed only by callback-side activation.
  `start_processing()` rejects calls from an unclaimed or different thread;
  wrong-thread stop remains a no-op, and callback retirement precedes control-
  thread deactivation and destruction.

## Deterministic coverage

The host fixtures cover CLAP discovery and scanner failure paths, trusted
preparation, parameter mapping, state capture/restore, instrument and effect
routing, sample-accurate note and parameter events, allocation-free process
blocks, host request bounds, wrong-thread lifecycle calls, graph integration,
active graph replacement, failed replacement rollback, and graph retirement.

## Validation status

- Development configure/build: **PASS** (`cmake --preset dev`,
  `cmake --build --preset dev --parallel 4`). Focused CLAP and lifecycle CTest:
  **2/2 PASS**.
- CLAP-disabled configure/build and full CTest: **PASS**, **73/73 tests**.
- ASan/UBSan configure and focused build: **PASS**. Focused lifecycle test:
  **PASS**. The CLAP sanitizer fixture requires
  `ASAN_OPTIONS=detect_leaks=0` because its existing test-local replacement
  allocator conflicts with LeakSanitizer and reports an existing
  alloc/dealloc mismatch in libstdc++ temporary-buffer cleanup.
- The dependency-enabled development CTest run had **71/74 PASS**; three
  unrelated frontend/controller tests (`controller_mapping_authoring`,
  `interaction_navigation`, `slint_adapter`) segfaulted both in the parallel
  run and when rerun serially. They are outside the changed files; the
  CLAP/lifecycle tests passed. The CLAP-disabled full suite passed.
- `env -u LD_LIBRARY_PATH build/dev/neurogenic --headless --list-devices`:
  **PASS**; explicit Null audio and no physical MIDI endpoints.
- `nix build path:. --no-link --no-write-lock-file` and
  `nix flake check path:. --no-write-lock-file`: **NOT COMPLETED**; the
  workstation Nix daemon invocation produced no progress and was interrupted
  after the sandbox first denied daemon access.

Physical hardware, physical MIDI/audio device checks, and subjective listening
acceptance are **NOT RUN**.
