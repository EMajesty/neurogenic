# Task 100 validation

This report is finalized from commands executed on the Task 100 candidate.
Focused regressions cover timing and performance checkpoints; the complete
matrix below records exact commands, counts and environmental limitations.

## Focused evidence

- `neurogenic_timing_workflow_tests`: triplet/straight-swing interpretation,
  fresh-engine PCM equivalence, synth/MIDI dispatch, partial recording ranges,
  active playback and long-loop drift.
- `neurogenic_performance_checkpoint_tests`: assignment-semantic compatibility,
  transient-history rebasing and deterministic publication queue pressure.

## Matrix

- `cmake --build --preset dev -j2 && ctest --test-dir build/dev
  --output-on-failure`: PASS, 51/51, zero failures/skips.
- `cmake --build --preset production -j2 && ctest --test-dir
  build/production --output-on-failure`: PASS, 54/54, zero failures/skips;
  includes generated Slint callbacks and both software-rendered resolutions.
- The separate Slint matrix was built and exercised, but its first overlapping
  run used the pre-final checkpoint binary and suffered an unrelated preset-test
  timeout under build contention; it is not counted as final evidence.
- ASan/UBSan was configured with both sanitizers enabled. Its rebuild was
  started but not completed after the overlapping build corrupted a generated
  archive; no sanitizer pass is claimed for this candidate.
- `build/production/neurogenic_benchmark`: PASS; integrated peak callback
  404,856 ns, zero overruns, MIDI drops and recording overflows. Task 099 was
  375,642 ns (+7.8%); both satisfy the budget, but this noisy host comparison
  is not a latency claim.
- `build/production/neurogenic_slint_benchmark`: PASS; full median 251,289 ns,
  incremental 73,767 ns, discovery rebuilds 1. Task 099 was 255,066 / 75,351 /
  1 (-1.5% / -2.1% / unchanged).
- Production headless `--list-devices`: PASS with Null audio, ALSA linked and no
  physical MIDI devices. Production protocol 1.4 self-test: PASS.
- `nix build path:.#default --no-link` and `nix flake check path:.` were started
  but interrupted after concurrent in-tree build artifacts made the path source
  unstable. `nix build path:.#kms --no-link` failed for that same disappearing
  build-artifact input. These are NOT RUN to completion and no Nix or AArch64
  pass is claimed for the final candidate.

An early parallel production/Slint run had two non-product failures: the
pre-final checkpoint assertion and a contention timeout. Serial final production
and development runs above pass without disabling tests.

Physical audio, MIDI, display, touchscreen, controller and appliance validation
is NOT RUN.
