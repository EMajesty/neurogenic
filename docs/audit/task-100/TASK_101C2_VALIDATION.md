# Task 101C2 validation

## Scope

Task 101C2 started from `30c551ab8c840f2acd1f9500196958cca4357d15`.
It closes descriptor correctness, authored graph persistence, acknowledged
graph editing, generated Sound/FX presentation, controller pages, and
protocol-1.4 contextual feedback without migrating production DSP.

## Implemented paths

- Parameter pages use stable group/page identities. Discrete defaults, direct
  values, resets, normalization, restore and encoder adjustment share the
  declared step quantizer. Non-finite authoritative values are rejected.
- Project format 6 owns a bounded `DeviceGraphConfiguration`. `devices.ngd`
  stores stable identities, track/order/bypass/ports/assets, NDS2 parameters,
  and bounded opaque state. Older projects load with an empty generic graph.
- Instrument assignment, effect insertion/removal/reordering and bypass use a
  prepared graph plus coordinated timeline/mixer/modulation transaction.
  Application configuration is adopted only after callback acknowledgement;
  cancellation restores the pre-edit transient timeline.
- Generic instrument assignment writes the same stable type and instance to
  the timeline track, so ordinary scheduler and recorded notes target it.
- `ApplicationState::generic_devices` drives Slint and Reference Controller V2
  parameter resolution. P1-P8 dispatch stable generic parameter actions;
  protocol 1.4 RGB consumes the shared normalized `ContextControl` value.
- The ASan stack failure was traced to simultaneous automatic ownership of
  large bounded engine/application fixtures in the monolithic test. Those
  process-lifetime objects are now heap-owned; capacities and instrumentation
  were not weakened.

## Deterministic evidence

- Device parameter tests cover page collisions, integer steps, non-finite
  rejection, NDS1/NDS2 mapping, project round-trip, missing-device recovery,
  acknowledged graph assignment and an actual ControllerSession encoder turn.
- Device lifecycle tests save a two-track generic graph, reload it into a fresh
  engine, and require sample-for-sample equality with original ordinary
  scheduler/mixer output.

## Remaining limitations

- Native effects, subtractive synthesis and sampler remain legacy adapters.
- Stable generic automation/lock and modulation/macro authoring adapters in the
  existing timeline/modulation schemas remain incomplete. Direct bounded
  generic events are functional; metadata discovery alone is not counted as
  complete authoring evidence.
- Generic graph resource restoration is not yet a coherent unified-history
  operation. Timeline identity changes alone are insufficient evidence.
- Generic effects render in the FX presentation, but the generated catalogue
  insertion buttons still enumerate production native effects. Alternative
  clients can use `device.effect-insert.v1`.
- Physical acceptance is NOT RUN.

## Validation

- `ctest --preset dev --output-on-failure`: **55/55 passed** (5.54 s).
- `ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build/sanitize
  --output-on-failure`: **55/55 passed** (27.18 s), including the formerly
  stack-exhausting monolithic test. LeakSanitizer could not initialize under
  the managed ptrace environment; ASan and UBSan remained enabled.
- `ctest --preset slint --output-on-failure`: **58/58 passed** (10.10 s).
- `ctest --preset production --output-on-failure`: **58/58 passed** (6.76 s).
- Production audio benchmark passed with 508,720 ns peak callback and zero
  deadline overruns (Task 101C: 415,617 ns peak).
- Production Slint medians were 66,464 ns idle, 270,636 ns full and 85,499 ns
  incremental (Task 101C: 56,706 / 247,603 / 71,704 ns).
- The Nix default build was attempted but produced no progress or diagnostic
  output and was interrupted. KMS, flake, AArch64, installed-runtime and
  focused TSan checks are therefore **NOT RUN** in this candidate.
- Physical audio, MIDI, display and controller validation: **NOT RUN**.

## Task 101D gate

Task 101D should migrate gain, low-pass filter, saturation and stereo delay.
Generic history activation and stable automation/modulation destination
adapters remain explicit prerequisites for claiming full workflow parity.
