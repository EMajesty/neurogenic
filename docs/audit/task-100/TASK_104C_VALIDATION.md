# Task 104C validation

Status: **coherent capture-foundation milestone; full Task 104C not accepted**.

## Delivered

- Corrected `fx.granular.v1` manual position, per-sample traversal,
  deterministic cloud order, authored state capture, reset/freeze agreement,
  and history-generation identity in commit `0629c80`.
- Added `granular::RollingCapture`, two retained slots, four preallocated
  immutable-version banks, incremental callback materialization, cancellation,
  generation/range expiry, counters, and bounded snapshots.
- Added ordinary engine taps for track post-fader, group post-fader, auxiliary
  return, master pre-effects, and master post-effects sources.
- Added deterministic evidence for wrap, reset invalidation, stereo retention,
  incremental publication, cancellation, independent A/B regions, overwrite
  survival, and actual post-master engine PCM capture.

## Validation evidence before the foundation commit

- Development build and CTest: **69/69 passed**, 11.44 seconds.
- ASan/UBSan build passed. Aggregate CTest with leak detection disabled for the
  managed ptrace environment: **67/69 passed**; the two timeout-only cases
  (`slint_adapter`, `preset`) passed **2/2** alone. The initial LeakSanitizer
  attempt was stopped after 10 environment-fatal ptrace failures.
- Clean headless enumeration passed with Null audio.
- `nix build path:. --no-link` produced no output and timed out at 180 seconds.
- `nix flake check path:. --no-build` produced no output for 60 seconds and was
  stopped. No Nix success is claimed.
- Runs corresponding to the stale-marker correction, Task 104B and the owner UI
  reorganization (155–157) completed successfully. The correction commit
  `0629c80` workflow was still `in_progress` at final inspection.

## Final capture-foundation matrix

- Development build and CTest: **69/69 passed**, 20.15 seconds.
- ASan/UBSan build and CTest with the managed-environment leak workaround:
  **69/69 passed**, 43.68 seconds.
- Production/Slint build and CTest: **73/73 passed**, 12.52 seconds, including
  both rendered resolutions and frontend preflight.
- Final clean production headless device enumeration: passed.
- Final `nix build path:. --no-link`: silent and timed out at 60 seconds.
- Final `nix flake check path:. --no-build`: silent and timed out at 60 seconds.
- Focused TSan, KMS package, installed-package, AArch64 cross-build and physical
  hardware checks were not run for this milestone.

## Open acceptance blockers

- Application capture/retain/commit transactions and acknowledgements.
- Ordinary Cloud A/B binding, playable project workflow, and explicit
  sample-library persistence.
- Physical input, beat/bar history selection, UI/controller operation,
  listening renders, save/reopen, and dedicated capture benchmarks.
- Custom waveform summaries beyond bounded numeric diagnostics.

These are functional blockers. The protected owner files
`docs/assets/ui/drafts/ui.vectorcraft` and `docs/layout.svg` were not modified.
