# Task 098G validation

Starting revision: `c163f6ea27a3bfbc6a15e19645a20305749f8688`.

Task 098G implements non-destructive authored/effective event timing, exact
straight/triplet grids, input and post-recording quantization, strength,
straight-grid swing and manual microtiming through the existing timeline,
recording, prepared-publication and unified-history authorities.

`neurogenic_timing_workflow_tests` proves integer grid/tie/wrap mathematics,
non-cumulative strength and grid changes, metadata preservation, restore,
quantization+swing+microtiming order, Undo/Redo, exact prepared event tick,
exact scheduler frame, PCM onset, format-13 save/reopen, and reference
QUANT/SWING bindings. Existing continuous-overdub, recording, clipboard,
controller 1.3/1.4 and generated-component suites remain regression gates.

## Validation results

- `cmake --build --preset dev -j2 && ctest --preset dev`: **50/50
  passed**.
- `cmake --preset sanitize -DNEUROGENIC_ENABLE_GUI=OFF && cmake --build
  --preset sanitize -j2 && ASAN_OPTIONS=detect_leaks=0 ctest --preset
  sanitize`: **50/50 passed** under combined AddressSanitizer and
  UndefinedBehaviorSanitizer. Leak detection was disabled because this is the
  established sanitizer configuration.
- `cmake --preset slint && cmake --build --preset slint -j2 && ctest --preset
  slint`: **53/53 passed**, including generated-component callbacks and
  software renders at 1920x1200 and 1024x600.
- `cmake --preset production && cmake --build --preset production -j2 && ctest
  --preset production`: **53/53 passed**.
- `build/production/neurogenic_benchmark`: passed its budget and emitted
  `neurogenic.integration.metrics.v1` with peak callback 388,484 ns, zero
  deadline overruns, zero MIDI drops and zero recording overflows. The dense
  timeline case measured 358,780 ns/buffer and 236,296 ns preparation on the
  local Ryzen 7 7800X3D, Linux 7.3.0, GCC 15.3.0 release configuration.
- `build/production/neurogenic_slint_benchmark`: passed; full reconstruction
  median 253,660 ns, incremental median 71,435 ns, assignment discovery
  rebuilds 1. The comparable HW-006B baseline was 247,603 ns / 73,227 ns / 1:
  full reconstruction changed +2.4%, incremental publication -2.4%, and cache
  behavior did not regress.
- `build/production/neurogenic-diagnostics --controller-protocol-test`:
  passed the production protocol 1.4 simulator diagnostic.
- `build/production/neurogenic --headless --list-devices`: passed with the
  explicit Null audio backend and linked ALSA 1.2.15.3; no physical MIDI ports
  were present.
- `nix build .#default --no-link`: passed. The first attempt before staging the
  new test source correctly failed because flake Git sources exclude untracked
  files; the staged-source rerun is the reported result.
- `nix build .#kms --no-link`: passed (build evidence only; KMS runtime NOT
  RUN).
- `nix flake check path:.`: **4/4 checks passed**, including production,
  headless, KMS and the existing `aarch64-unknown-linux-gnu` cross-compile
  derivation. Native `aarch64-linux` flake-system evaluation was omitted as an
  incompatible host system; no Raspberry Pi runtime claim is made.
- Installed store runtime
  `/nix/store/ihbh6b3jqjs8bzh2b7n1nphh5sfmhag5-neurogenic-0.1.0/bin/neurogenic
  --headless --list-devices` and the installed `neurogenic-diagnostics
  --controller-protocol-test`: both passed without a development-library path.

Physical audio, MIDI, display and controller acceptance remains **NOT RUN**.

## Remaining limitations

Automation-lane timing transformation and triplet swing are intentionally
unavailable. The legacy Lua destructive quantizer remains for compatibility.
Effective same-tick/same-pitch collisions retain every independently authored
event and dispatch them deterministically by stable event identity; timing
operations never silently delete an event. Task 099 should remain limited to a
bounded transient performance checkpoint: capture project generation and
stable performance targets, explicitly restore compatible launch/mute/solo/
macro/scene state through existing authorities, reject stale targets, keep the
checkpoint outside project persistence and musical history, and prove restore
through deterministic scheduler/PCM/MIDI evidence. It must not become a second
project snapshot or Undo stack.

## Task 100 follow-up

The ambiguous triplet statement was corrected: supported swing grids are
straight and their single playback transformation applies to every event's
effective position, including positions produced by triplet quantization.
Triplet swing grids remain unsupported. `neurogenic_timing_workflow_tests` now
proves exact synth and MIDI note-on/off scheduling, fresh-application and
fresh-engine serialized PCM onset equivalence, partial recording-range boundary
containment, active-playback edits without restart or catch-up, and 64
non-divisible loop passes without accumulated frame drift.
