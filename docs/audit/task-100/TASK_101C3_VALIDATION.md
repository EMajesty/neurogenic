# Task 101C3 validation

## Baseline and scope

Task 101C3 started from `1db8494b1703f1818f3cedd01eaa8739f421ad71`.
It closes the generic-device gates required before native-effect migration:
pending ownership, mixed legacy/generic processing, acknowledged history,
stable automation/lock and modulation destinations, and registry-driven FX
browsing. It does not migrate production DSP.

## Correctness results

- Parameter edits are rejected while structural activation is pending. No
  accepted base value can be overwritten by later graph adoption.
- Cancellation reconciles only affected track instrument identities against
  the current timeline. It no longer restores an old complete timeline over
  unrelated edits; reconciliation failures are surfaced.
- Every post-prepare failure releases the unadmitted graph slot. Four-slot
  pressure and recovery are deterministic.
- Instrument replacement preserves the track's effect chain and canonical
  preparation orders one source before its effects. Effect movement searches
  the selected track rather than adjacent global-vector entries.
- Legacy sampler/synth track buffers can feed generic effects without a
  generic instrument or duplicate source rendering. Generic effects precede
  the still-legacy `NativeEffectRack` during the migration interval.
- Structural operations and parameter edits use value-owned generic graph
  history. Undo/Redo republishes through the acknowledged graph transaction;
  failed or cancelled publication creates no history entry.
- Stable `device.<instance>.<parameter>` destinations resolve to prepared
  numeric indices before callback processing for ordinary automation, locks
  and macro modulation. Removing referenced instances is rejected instead of
  redirecting authored ownership.
- Registry-driven experimental effects are exposed by the generated FX
  catalogue. Native and generic chain positions are counted in their own
  authoring domains.

## Deterministic evidence

- `neurogenic_device_lifecycle_tests` proves effect-only processing of an
  existing mixer track buffer, graph-slot pressure/recovery, and an ordinary
  stable automation event at tick 1 changing PCM at frame 25.
- `neurogenic_device_parameter_tests` proves pending-edit rejection,
  structural and parameter Undo/Redo, live generic note ownership across focus
  change, held-note replacement rejection, and generic macro compilation into
  the ordinary modulation graph.
- `neurogenic_slint_adapter_tests` proves registry catalogue insertion and
  mixed native/generic effect authoring through the production adapter.

## Validation

- Development dependency-enabled build and final CTest: **55/55 passed**
  (6.31 s; the earlier clean configure run was 9.48 s).
- ASan/UBSan build and CTest: **55/55 passed** (31.27 s), with
  `ASAN_OPTIONS=detect_leaks=0`; LeakSanitizer alone is disabled because ptrace
  is unavailable in the managed runner.
- Separate Slint build and CTest: **58/58 passed** (11.96 s), including
  software-rendered 1920x1200 and 1024x600 fixtures.
- Production build and CTest: **58/58 passed** (6.86 s).
- Production audio benchmark: 486,148 ns peak callback, zero deadline
  overruns. Task 101C2 reported 508,720 ns; this sample is 4.4% lower.
- Production Slint medians: 67,907 ns idle, 271,046 ns full, 86,722 ns
  incremental. Against Task 101C2 (66,464 / 270,636 / 85,499 ns), changes are
  +2.2%, +0.2% and +1.4%, consistent with host/load variation.
- `nix build path:.#default --no-write-lock-file` and `nix flake check
  path:. --no-write-lock-file` were each attempted sequentially. Both produced
  no progress or diagnostic output and were interrupted after several minutes;
  they are **INCOMPLETE**, not passing. The KMS package, immutable AArch64
  cross-build, installed-runtime smoke tests and focused TSan configuration
  are consequently **NOT RUN** in this candidate.
- Physical audio, MIDI, display and controller acceptance: **NOT RUN**.

## Explicit limitations

- Structural generic graph edits currently reconstruct generic processors;
  generic voices and effect tails are reset. Ordinary parameter edits do not
  reconstruct the graph.
- Generic effects on group, aux and master paths remain future migration work.
- Stable generic automation currently uses existing arrangement automation and
  event-lock schemas; no parallel lane system was added.
- Full repeat, event-recording and physical MIDI acceptance for generic proof
  instruments remains incomplete and is not claimed.
- Scene-specific generic destination capture has not received new end-to-end
  audible evidence in this task.

## Task 101D readiness

The source/effect ordering, mixed legacy-source bridge, acknowledged history,
and stable destination prerequisites are implemented. Task 101D may migrate
gain, low-pass, saturation and stereo delay incrementally, provided each
migration proves legacy-project compatibility and equivalent PCM. Seamless
tail/voice preservation across structural edits remains an explicit migration
quality gate, not a completed guarantee.
