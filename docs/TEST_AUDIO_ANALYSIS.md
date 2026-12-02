# Audio analysis and regression evidence

TEST-004 adds bounded, test-only PCM analysis to the deterministic scenario
harness. Captures come from `AudioEngine::process`; analysis is not linked into
production appliance targets and never executes in the audio callback.

## Capture model

`PcmCapture` owns one or two equal-length channels and records sample rate,
absolute engine-frame origin, relative origin, producing workflow step, musical
position, and whether advancement was synchronization-only. Analysis windows
are half-open frame ranges; zero length selects the capture remainder. Invalid
ranges, layouts, sample rates, and non-finite PCM are rejected.

## Metrics

Peak is maximum absolute sample; RMS is `sqrt(sum(sample^2)/sample_count)`;
mean is signed DC; energy is `sum(sample^2)`; crest factor is peak/RMS.
First/last non-silent frames use an explicit threshold. Clipping uses an
explicit absolute threshold. Discontinuity is the maximum adjacent-sample
difference. Onsets use attack/release hysteresis and minimum separation, not
zero crossings.

Stereo analysis reports channel energy, normalized balance, correlation, and
mid/side energy. A silent channel has correlation zero.

Spectral analysis uses a Hann-windowed radix-2 FFT of 2 through 65,536 frames.
Power is normalized by `N^2`. Dominant frequency uses parabolic interpolation
around the largest non-DC bin. Accuracy remains limited by window content and
`sample_rate/N` resolution. Band energy includes bin centers inside the
requested inclusive band. This is deterministic regression analysis, not a
perceptual codec or high-precision pitch tracker.

## Comparison and declarative use

Comparison requires matching sample rate, layout, and frame count and accepts a
sample only when `error <= absolute + relative * max(abs(a), abs(b))`. Reports
include maximum and RMS error and first differing frame/channel. No automatic
alignment hides timing changes.

`assert.audio` supports `finite`, `silence`, `non_silence`, `frame_count`,
`rms_range`, `peak_range`, `mean_range`, `energy_range`, `onset_frame`,
`onset_count`, `last_non_silent`, `dominant_frequency`, `band_energy`,
`stereo_correlation`, `maximum_discontinuity`, and `clipped_count`. Optional
`start_frame` and `frame_count` select the window. Spectral assertions require
an explicit `fft_size`. `assert.audio_equal` accepts absolute `tolerance` and
`relative_tolerance`.

```json
{"id":"pitch","op":"assert.audio","capture":"note",
 "predicate":"dominant_frequency","fft_size":4096,
 "minimum":430.0,"maximum":450.0}
```

Run the short production-path suite:

```sh
build/dev/neurogenic-scenario-runner \
  --workflow-directory tests/scenarios --group audio-regression \
  --output build/audio-regression-artifacts
```

## References and evidence

`neurogenic.audio-reference.v1` records workflow/capture identity, generated
source provenance, rate/layout, seed, callback partitions, device versions,
comparison method, and reviewed tolerances. Prefer analytical expectations such
as `tests/references/generated-sine-1000.json`. No failing test automatically
overwrites a reference; an update is a deliberate reviewed source change.

Failed assertions include observed metrics in bounded workflow artifacts.
Successful commit scenarios emit no large audio by default. Reference and
difference WAVs, compact envelope/spectrum CSV, and optional plots remain
follow-up extensions.

Exact comparisons are exact numerical evidence. Tolerance-qualified metrics
are evidence only within declared bounds. Scheduler traces are event-timing
evidence, not automatically audible-onset evidence. None replaces subjective
listening or physical audio-interface acceptance.
Successful listening workflows may use the bounded `audio.export` operation.
It preserves capture sample rate and channel count and writes only beneath the
runner output directory. Regression references remain deliberate, reviewed
artifacts; an export never overwrites repository reference expectations.
