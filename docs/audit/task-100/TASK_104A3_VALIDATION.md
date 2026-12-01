# Task 104A3 validation

## Implemented production work

- Preserved every existing granular type, asset and parameter identity. The 17
  new descriptors are appended after the original 50 runtime indices.
- Added decay, sustain and velocity response to the generation-owned voice
  envelope; release remains bounded and PANIC retains its restart latch.
- Added deterministic per-cloud seeds, gain/pan/timing variation, periodic or
  randomized scheduling, and continuous/chromatic/C-major/octave pitch modes.
- Added host-tempo density and traversal divisions. The engine now supplies the
  real project tempo and integer musical transport tick to all prepared devices
  instead of a hard-coded 120 BPM/zero tick view.
- Replaced the unavailable one-pole resonance placeholder with a smoothed,
  bounded state-variable low-pass and restored automation/modulation/lock
  discovery.
- Added deterministic half-share reservation during simultaneous cloud demand,
  idle borrowing, and alternating service order while retaining the strict
  shared active/retiring-grain counter.

## Stereo finding

The decoder, immutable sample, sampler interpolator, mixer and granular source
reader preserve two channels. The TEST-004 workflow had invoked
`instrument.note-on.v1` on a legacy sampler track, which exercised a synth
instance. It now uses the real `pad.trigger.v1`/`pad.release.v1` sampler path and
an independently identifiable 440 Hz left/660 Hz right generated fixture.
Production PCM correlation is approximately zero. No sampler/mixer DSP change
was required.

## Performance sample

Local desktop, 48 kHz, production processor. Two clouds at 128 frames measured
median/p95/peak of 290/332/428 us (64 linear grains), 507/535/704 us (128
linear), and 954/1150/1189 us (256 linear). Cubic equivalents were
326/366/577 us, 610/635/856 us, and 1168/1237/1427 us. At 256 frames and 256
cubic grains the median/p95/peak were 2.333/2.377/2.393 ms with zero sampled
deadline overruns. Compared with Task 104A2's 128-frame two-cloud samples,
64-grain linear rose about 6.7%, cubic fell about 2.3%, and the 256-frame
256-grain cubic median rose about 1.0%; these short samples include host/load
variation and are not G10 guarantees.

## Acceptance boundary

The generic parameter UI and controller pages consume all numeric descriptors,
and transactional asset actions remain production-authoritative. A dedicated
generated sample-library slot picker, bounded waveform/activity visualization,
reviewed portable presets, transport-discontinuity phase re-lock, project scale
selection, glide, broad automation/macro declarative audio workflows and
physical listening are not complete. Task 104A is therefore not reported as
fully accepted.

## Validation

- Dependency-enabled development CTest: **69/69 passed**.
- ASan/UBSan CTest: **69/69 passed** with leak detection disabled because the
  managed ptrace environment cannot run LeakSanitizer; address/undefined checks
  remained enabled.
- Focused TSan transaction/lifecycle/granular suite: **3/3 passed**.
- Separate generated Slint CTest: **73/73 passed**, including both rendered
  resolutions and frontend preflight.
- Production CTest: the first pass had **72 passed, 1 timeout** while the host
  was under load; the timed-out preset test then passed in 0.10 s and the full
  clean rerun passed **73/73**.
- Audio regression workflow group: **1 workflow, 16 operations, 5 assertions**.
- Default Nix build and flake/AArch64 checks: **BLOCKED**. Both connected to the
  daemon only with elevated sandbox permission, then produced no evaluation or
  build log before bounded interruption. No pass is claimed.
- Existing installed package headless enumeration: passed in a clean
  `LD_LIBRARY_PATH` environment, but the blocked Nix build means this is the
  previous installed closure rather than a newly built candidate closure.
- GitHub Actions run 46745415190 for baseline `4ad1ad3d` completed successfully.
  The new commits require their own workflow completion; local results are not
  relabeled as CI evidence.
- Physical G10 audio, listening, touch/controller and thermal acceptance:
  **NOT RUN**.
