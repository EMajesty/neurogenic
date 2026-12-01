# TEST-003A validation

TEST-003A hardens production musical input ownership and closes the generic
sample-backed device authoring gap found by TEST-003. This record distinguishes
implemented production behavior from validation still requiring CI or physical
hardware.

## Implemented corrections

- Live note ownership is keyed by source/session, original device instance and
  pitch, and retains the original track plus a stable `NoteIdentity`.
- Native sampler pad voices, native subtractive synth voices and generic device
  events receive the same source-aware identity. Equal pitches from separate
  MIDI endpoints or controller sessions are independently releasable.
- Controller and MIDI disconnect submit releases for only their retained
  ownership. Selection changes cannot redirect an existing note-off; reconnect
  quarantine remains owned by `ControllerHost`/`ControllerSession`.
- Generic sample-backed device slots are addressed by descriptor identity.
  Assign/clear validates project samples, preserves zero placeholders, prepares
  immutable assets off the callback, publishes transactionally, and uses the
  existing history/dirty/persistence path.
- The workflow reader now rejects duplicate keys, malformed Unicode/escapes,
  invalid or overflowing numbers and structural/resource excess before fixture
  construction. Aggregate execution budgets cover processed frames, generated
  bytes, retained PCM and synchronization work.

## Deterministic evidence

- `controller.disconnect-held-note` selects a non-default native synth, holds a
  protocol pad, changes tracks, disconnects, and requires actual PCM retirement.
- `midi.overlapping-endpoints` retains independent native synth ownership.
- `device.granular-assets-ownership` binds independent mono/stereo assets to
  Cloud A/B, exercises equal-pitch endpoints, endpoint disconnect, selection
  change, release, save/reopen, restored audible PCM and PANIC.
- `device.granular-missing-asset` retains predictable local silence without an
  implementation bypass.
- Focused parser tests cover duplicate keys, escapes, Unicode pairs, raw
  controls, malformed/overflowing numbers, nesting, file/step limits, unsafe
  paths, invalid controls/personalities and aggregate audio budgets.

## Validation results

- Development build: PASS.
- Development CTest: PASS, 66/66 tests in 14.22 seconds.
- Declarative commit group: PASS, 13/13 workflows, 192 operations and 34
  assertions in 0.16 seconds of runner execution (0.27 seconds under CTest).
- Focused parser/ownership/controller selection: PASS, 4/4 CTest targets.
- GitHub Actions run 150 (`a119c2e`) was inspected while in progress: native
  AArch64 and Slint production jobs were complete and successful; x86-64 flake,
  package, installed smoke and sanitizer build steps had succeeded, while its
  sanitizer CTest was still running. This is not reported as a completed run.

- ASan/UBSan CTest: PASS, 66/66 in 58.81 seconds with
  `ASAN_OPTIONS=detect_leaks=0`. LeakSanitizer cannot run under the managed
  ptrace environment and fails before test code when enabled.
- The sanitizer run exposed a real large automatic history-restore allocation;
  `PresetActivationRequest` and `PendingHistoryRestore` preparation are now
  heap-owned. The previously overflowing test and the full matrix pass.

- Slint-enabled production CTest: PASS, 70/70 in 13.57 seconds, including both
  rendered resolutions and frontend preflight.
- Clean-environment production headless device enumeration: PASS using explicit
  Null audio and ALSA raw MIDI with no physical endpoints discovered.
- `nix build path:. --no-link`: INCOMPLETE; bounded at 120 seconds with no build
  output in the recurring managed-environment Nix stall.
- `nix flake check path:.`: INCOMPLETE; bounded at 60 seconds with the same
  silent evaluation/build stall. KMS, installed-Nix and AArch64 checks for this
  revision were therefore not rerun locally. Run 150's AArch64 job for the
  preceding `a119c2e` revision was successful, but is not evidence for this
  revision.

Physical controller, MIDI and appliance acceptance remain NOT RUN.

## Remaining limitations

The generic asset action is an application authoring contract, not a completed
custom granular asset-browser UI. TEST-004 advanced PCM analysis, reference
fixture management and spectral evidence remain intentionally deferred.
