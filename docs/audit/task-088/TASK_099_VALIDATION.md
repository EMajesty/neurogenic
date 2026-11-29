# Task 099 validation

Date: 2026-11-29. Starting baseline:
`79acdf137e58bfa866a81d5c8b3b9b34f4871d3c`.

## Authority inventory and implementation

`ApplicationService` owns the single bounded value checkpoint. `TimelineService`
remains the mute/pattern authority, the mixer configuration remains solo's
prepared engine authority, `PerformanceMacroService` remains macro/modulation
authority, and the existing selected Scene identity is retained without Scene
recall. `TimelineService::commit_transient_with` adds validated prepared adoption
without adding a second history. No project containers are copied.

Captured scope: project generation; stable active/queued Pattern IDs; at most 32
stable track mute/solo records; at most 32 stable macro values and 128 total
assignment signatures; selected Scene ID. Excluded: musical events/pattern bodies, PCM and
assets, voices/MIDI ownership, recording internals, profiles, history and UI.

Restore atomically rejects generation, structural, pattern, macro assignment or
Scene incompatibility before publication. Recording/live-erase/live-loop owners
block restore. Playing pattern restoration uses existing launch quantization;
transport position is not rewound. Capture and clear do not dirty or enter
history. Restore enters no history and marks dirty only because mute/macro values
are project-owned. The slot is non-serializable and invalidates on replacement.

## Deterministic evidence

`neurogenic_performance_checkpoint_tests` exercises empty/capture/replace/
restore/repeated restore/clear/invalidation; stable track/macro/Scene validation;
content preservation; history independence; Reference V2 assignable F5/F7
dispatch; and ordinary `AudioEngine` timeline rendering. A known sample produces
nonzero restored PCM, an all-muted experiment produces less than 5% of that
energy, and repeated restore returns above 80%. The test also asserts no MIDI
messages are replayed by restoration and incompatible macro deletion rejects
without partial track mutation.

The generated Slint production fixture invokes capture, restore and clear on the
real generated component and checks the authoritative round trip. Existing
structured layout tests render both 1920x1200 and 1024x600. Existing protocol
1.3/1.4 suites remain regression evidence; no wire change was made.

## Validation matrix

All commands ran from the repository root on x86_64 Linux 7.3.0 (AMD Ryzen 7
7800X3D, GCC 15.3.0):

- `cmake --build --preset dev -j2 && ctest --preset dev --output-on-failure`:
  PASS, 51/51 tests, 0 failures, 0 skips.
- `cmake --build --preset slint -j2 && ctest --preset slint
  --output-on-failure`: PASS, 54/54 tests, including generated component and
  1920x1200/1024x600 rendered tests, 0 failures, 0 skips.
- `cmake --build --preset production -j2 && ctest --preset production
  --output-on-failure`: PASS, 54/54 tests, 0 failures, 0 skips.
- `cmake --build --preset sanitize -j2 && ASAN_OPTIONS=detect_leaks=0 ctest
  --preset sanitize --output-on-failure`: PASS, 51/51 tests, 0 failures, 0
  skips. ASan and UBSan remained enabled; LeakSanitizer alone was disabled
  because it terminates under the traced execution environment. An earlier
  unqualified sanitizer run therefore was not counted as product evidence.
- `build/production/neurogenic_benchmark`: PASS; integrated peak callback
  375,642 ns, zero deadline overruns, zero dropped MIDI, zero recording
  overflows. The comparable Task 098G peak was 388,484 ns (-3.3%).
- `build/production/neurogenic_slint_benchmark`: PASS; full reconstruction
  median 255,066 ns, incremental median 75,351 ns, assignment discovery
  rebuilds 1. Task 098G reported 253,660 ns / 71,435 ns / 1 (+0.6% / +5.5% /
  unchanged), with no confirmed cache regression.
- `nix build .#default --no-link`: PASS.
- `nix build .#kms --no-link`: PASS (build evidence only; DRM/KMS runtime NOT
  RUN).
- `nix flake check path:.`: PASS, all four checks, including headless tests,
  production, KMS and renderer-independent AArch64 cross-compile. Nix noted
  that native `aarch64-linux` evaluation was omitted on this x86_64 host;
  AArch64 physical runtime is NOT RUN.
- Installed package smoke: `<store>/bin/neurogenic --headless --list-devices`
  PASS with the explicit Null backend and ALSA 1.2.15.3 linked; no physical
  audio or MIDI devices were present.
- Installed protocol self-test:
  `<store>/bin/neurogenic-diagnostics --controller-protocol-test` PASS and
  emitted the protocol 1.4 diagnostic snapshot. The complete protocol 1.3 and
  1.4 simulator suites also passed within every CTest matrix above.

Tests requiring physical audio, MIDI, display, touchscreen or controller
hardware are NOT RUN and are not inferred from deterministic software evidence.

## Remaining limitations

- One slot only; no persistence and no checkpoint naming.
- Exact structural compatibility intentionally rejects partial restoration.
- Scene selection is retained, but mutable Scene contents are not copied or
  recalled.
- Pattern restoration during playback is quantized; no absolute-position or
  active-voice restoration exists.
- Physical PCM/MIDI/controller evidence is NOT RUN.

## Task 100 audit handoff

Consolidate all 096-099 claims against exact production evidence and separately
review the Task 098G carry-forward items: reconcile triplet quantization/swing
semantics; add explicit fresh-engine PCM equivalence after timing save/reopen;
review exact synth and external-MIDI timing; cover partial recording-range
quantization boundaries; and cover active-playback timing edits plus long-loop
drift. Also audit checkpoint history coherence, multi-domain publication failure
recovery and physical acceptance without expanding Task 100 into a feature task.

## Task 100 resolution

Task 100 added deterministic queue-pressure failure/retry evidence, complete
macro-assignment semantic compatibility, no-op project-dirty behavior and
history snapshot rebasing for mute, solo, macro and launch state. Explicit
launches supersede pending checkpoint launches; checkpoint replacement or clear
is rejected while a launch restore is pending. Separate mixer,
modulation and timeline queues still lack a single atomic admission primitive,
so compensating publication remains an explicit architecture limitation.
