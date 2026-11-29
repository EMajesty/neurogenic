# Task 101A validation

Status: implementation candidate. Physical hardware validation is NOT RUN.

## Starting point and Gate A

The starting revision was
`b9c514c7be2ef158a8f451faecb6f55c665c5ab1`. Validation used a clean local
clone under `/tmp`, so mutable in-tree build outputs were not part of Nix source
inputs. Exact final counts and commands are recorded after the final sequential
matrix below; incomplete checks are not represented as passes.

## Prepared transaction evidence

`neurogenic_prepared_transaction_tests` covers coordinated queue/activation
acknowledgement, invalid mixer, invalid modulation and invalid timeline
preparation, bounded pressure, PANIC cancellation, retirement and successful
retry. `neurogenic_performance_checkpoint_tests` retains actual PCM evidence:
rejected restore under plan pressure leaves application and active mixer state
unchanged, while a later retry restores audible output. Checkpoint restoration
no longer issues unchecked compensation commands.

History rebasing now rejects insertion of captured active/queued PatternIds
into historical timeline states that do not contain those patterns. Existing
Undo/Redo and stable-track/macro compatibility tests remain regression gates.

## Registry evidence

`neurogenic_device_registry_tests` verifies stable lookup, aliases, duplicate
and collision rejection, invalid metadata, deterministic enumeration, revision,
capacity and the six native descriptors. Its synthetic audio-effect descriptor
is registered without adding an `EffectProcessorType`; descriptor discovery is
therefore extensible even though processing instantiation is intentionally not
implemented.

## Final matrix

- Clean baseline Slint: `cmake --preset slint` with pinned local dependency
  sources, `cmake --build --preset slint -j2`, `ctest --preset slint
  --output-on-failure`: PASS, 54/54.
- Clean baseline sanitizer: the first 8/51 passed and 43 executables terminated
  in LeakSanitizer because the managed environment uses ptrace. Repeating
  `ASAN_OPTIONS=detect_leaks=0 ctest --preset sanitize --output-on-failure`:
  PASS, 51/51. ASan and UBSan remained enabled; only leak detection was disabled.
- Final development: `cmake --build --preset dev -j6 && ctest --preset dev
  --output-on-failure`: PASS, 53/53. The corrected registry test was rebuilt and
  rerun after descriptor-consistency validation changed.
- Final production/Slint: `cmake --preset production && cmake --build --preset
  production -j8 && ctest --preset production --output-on-failure`: PASS,
  56/56, including generated Slint callbacks and 1920x1200/1024x600 renders.
- Final sanitizer: `cmake --build --preset sanitize -j6 &&
  ASAN_OPTIONS=detect_leaks=0 ctest --preset sanitize --output-on-failure`:
  PASS, 53/53. AddressSanitizer and UndefinedBehaviorSanitizer remained enabled;
  LeakSanitizer alone was disabled because ptrace is unavailable in the managed
  runner.
- Production audio benchmark: PASS, peak callback 398,759 ns, zero deadline
  overruns, MIDI drops and recording overflows. Task 100 was 404,856 ns
  (-1.5%); this host comparison is not a physical latency claim.
- Production Slint benchmark: PASS; full median 249,489 ns, incremental median
  73,719 ns, discovery rebuilds 1. Task 100 was 251,289 / 73,767 / 1
  (-0.7% / -0.1% / unchanged).
- Reproducible packages: `nix build .#default .#kms --no-link`: PASS for both
  the desktop production and LinuxKMS derivations. An initial clean attempt
  exposed a build-tree RPATH regression (`libslint_cpp.so` unavailable to three
  appliance lifecycle tests); separating build and install RPATHs fixed it,
  and the complete production suite was rerun 56/56 before the successful Nix
  rebuild.
- Flake and cross-build: `nix flake check . --no-write-lock-file`: PASS. Both
  flake checks built, including the renderer-independent AArch64 derivation;
  Nix reported only that native checks for the incompatible `aarch64-linux`
  system were omitted on this x86_64 host.
- Installed runtime: `cmake --install build/production --prefix
  build/appliance-stage`, followed by `env -u LD_LIBRARY_PATH
  ./build/appliance-stage/bin/neurogenic --headless --list-devices` and
  `env -u LD_LIBRARY_PATH ./build/appliance-stage/bin/neurogenic-diagnostics
  --controller-v2-sim-test`: PASS. The clean closure resolves installed Slint
  and libremidi without a global library path; the simulator negotiated the
  protocol 1.3 baseline with 67 controls.

The clean baseline clone excluded mutable build trees. Hardware audio, MIDI,
USB controller, DRM, touch and appliance runtime remain NOT RUN.
