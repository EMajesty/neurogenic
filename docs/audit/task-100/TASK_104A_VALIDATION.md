# Task 104A validation

## CI recovery

Two CI-only commits precede the musical feature. The second replaces the
ambiguous CTest `WILL_FAIL`/`PASS_REGULAR_EXPRESSION` combination with a CMake
process wrapper that independently requires a nonzero result and the expected
diagnostic. LinuxKMS failure coverage injects an empty DRM directory through
`NEUROGENIC_DRM_DIRECTORY`; it no longer depends on the test host lacking a
GPU. The wrapper invokes the real application frontend. Explicit
`SLINT_BACKEND_LINUXFB` continues to bypass DRM-card preflight.

Run 141 failed in the pre-correction KMS package because the former
`neurogenic_slint_missing_display` entered LinuxKMS and panicked waiting for a
session. Its separate Slint production job passed. The cache also reported
transient 503 egress-limit warnings. Run 142 was still executing when feature
implementation began; final status is recorded below at delivery.

## Production granular milestone

The native registry now contains `synth.granular.v1` with two asset
requirements and 50 stable parameters. The common factory retains immutable
prepared owners, creates two Task 103 kernels, and renders ordinary timed note
and parameter events. Tests cover configured grain admission, independent
cloud assets, overlapping equal-pitch note identities, finite audible PCM,
state capture and PANIC continuous-mode latching.

The two schedulers use deterministic fixed fairness under one authored budget.
No callback allocation, discovery, file access or owning asset destruction was
added. Asset owners are retained by the prepared processor and retired with
the graph on the control thread.

## Validation record

Final local candidate results:

- development CTest: 60/60 passed;
- ASan/UBSan CTest: 60/60 passed with LeakSanitizer disabled because the
  managed ptrace environment aborts LeakSanitizer startup;
- separate Slint CTest: 64/64 passed, including both rendered resolutions and
  deterministic desktop/KMS frontend preflights;
- production CTest: 64/64 passed;
- focused granular and registry tests: 2/2 passed; and
- the bounded `nix flake check path:. --no-update-lock-file
  --print-build-logs` attempt produced no output for five minutes and was
  terminated by `timeout 300`; default/KMS package and AArch64 results therefore
  remain delegated to CI rather than claimed locally.

Kernel benchmark samples on the development host at 128-frame blocks were
251,391 / 474,781 / 875,294 ns for 64/128/256 linear grains and 316,848 /
576,368 / 1,140,440 ns for cubic. Four 64-grain linear instances measured
1,020,660 ns per host block. These are host samples, not G10 guarantees.

Physical audio, MIDI, controller and G10 performance acceptance are **NOT
RUN**.

## Remaining acceptance

Tempo synchronization, musical pitch quantization modes, authored random
seeds, full resonant filtering, production listening presets, dedicated
waveform/activity UI, full application save/reopen fixture and representative
multi-instrument benchmark remain open. Task 104B and Task 104C must not infer
these as complete from registry presence.
