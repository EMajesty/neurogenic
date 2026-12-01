# TEST-004 validation

## Delivered foundation

- Bounded test-only time, stereo, spectrum, onset, and PCM comparison library.
- Capture provenance with sample rate and absolute engine-frame origin.
- Strict window, threshold, FFT, channel, and finite-value validation.
- Declarative metric/comparison assertions in the existing workflow executor.
- An analytical 1 kHz reference and short production sampler/synth workflows.
- Synthetic validation for sine metrics, spectral bands, impulse onsets,
  clipping, stereo polarity, tolerances, and first-difference diagnostics.

The short group proves generated sample import, production MIDI routing,
sampler PCM capture and mono-compatible routed output, synth spectral output, note release,
and bounded retirement. Existing focused tests are not relabeled as
declarative end-to-end evidence.

## Explicitly incomplete

- Full sampler pitch/region/gate/mute/solo comparisons.
- Stereo sample preservation: the current ordinary sampler path produced
  perfectly correlated output from the phase-offset stereo fixture, so the
  workflow records mono-compatible output rather than claiming preservation.
- Gain/filter/saturation/delay declarative response fixtures.
- Quantization, swing, microtiming, tempo-change, and looping PCM assertions.
- Independent granular-cloud spectral, reverse, freeze, budget, and
  partition-invariance workflows.
- Reviewed reference PCM and difference-WAV artifact generation.
- Exhaustive reserved-release-queue saturation PCM evidence.

These require further typed authoring/observation operations and reviewed
fixtures. Remaining granular musical behavior belongs to Task 104A3 and was
not added by TEST-004.

Final command results, exact counts, CI status, and commit/push identity are
reported in the completion report. Physical audio and subjective listening are
NOT RUN.
