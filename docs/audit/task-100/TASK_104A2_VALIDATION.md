# Task 104A2 validation

## Correctness evidence

- Shared admission uses one bounded active counter for both kernels. Tests cover
  final-slot competition, disabled-cloud tails, budget reduction, rejection and
  recovery after retirement.
- Grains store their spawning voice generation and detached gain. PCM from an
  old grain is unchanged after its voice slot is reused at a different gain.
- Runtime traversal no longer writes the authored parameter array; capture
  after scanning retains the authored position.
- Cloud assets use two fixed slots. `{empty, B}` prepares, renders and captures
  without shifting B into A.
- Non-finite callback parameter events are rejected. Resonance is unavailable,
  read-only and excluded from automation/modulation/lock discovery because the
  current one-pole filter cannot implement it honestly.

## Performance sample

Local development host, 48 kHz, four musical voices, 96 measured callbacks.
At 128 frames with linear interpolation: one/two clouds measured 264/272 us at
64 grains, 487/488 us at 128, and 936/935 us at 256. Cubic two-cloud medians
were 334, 586 and 1,130 us. No sampled deadline overruns occurred. At 256-frame
two-cloud cubic/256 grains the median/p95/peak were 2.310/2.643/3.565 ms versus
a 5.333 ms deadline. These desktop measurements are not G10 guarantees.

## CI observation

Run 142 failed on the superseded frontend failure-fixture semantics. At review
run 143 completed successfully: locked x86/AArch64 flake checks, package
closure, installed headless smoke, Slint CTest, ASan/UBSan and native AArch64
smoke all passed. Run 144 was still in progress. No active run is reported as
green before completion.

## Validation matrix

- Dependency-enabled development build and CTest: **60/60 passed**.
- Focused granular/registry/lifecycle tests: **5/5 passed**.
- Production granular benchmark: completed; representative values above.
- ASan/UBSan: configure succeeded; the clean rebuild was interrupted before
  completion, so no sanitizer pass is claimed for this candidate.
- Focused TSan, separate Slint, production, installed package, Nix/KMS/flake and
  AArch64: **NOT RUN on the final candidate**. Run 143 supplies superseding CI
  evidence only if and when that workflow completes successfully.
- Physical audio, listening and G10 performance: **NOT RUN**.

The owner-authored UI draft and layout file were not modified or included.
