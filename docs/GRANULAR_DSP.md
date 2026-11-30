# Shared granular DSP kernel

Task 103 introduces `neurogenic::granular::Kernel`, a portable C++20 DSP
primitive shared by future granular instruments, effects and rolling buffers.
It depends on numeric prepared source views, not ApplicationService, UI,
controller, project or recording code.

## Processing model

The kernel separates fixed-pool voice scheduling, spawn-time grain state,
window evaluation, interpolation, boundary mapping, seeded randomization and
stereo accumulation. A `SourceView` describes immutable mono/stereo interleaved
PCM, version, rate and a half-open valid region. A bounded reader callback is
also available for future ring-buffer views. The owner stays in the prepared
device asset table; each grain copies the view and version, never PCM.

Sixteen parent voices and 256 grain slots are preallocated. A note voice owns a
deterministic random stream and fractional frames-to-next-spawn accumulator.
Scheduling executes in sample order, so the same seed, events and parameter
sequence consume randomness identically for every supported callback
partition. Grain properties are frozen at spawn. Host events remain bounded
device events; internal grain starts do not consume the host's 256-event pool.

Periodic density is 0–1000 grains/second. Explicit triggers have sample offsets
at the wrapper boundary. At most 16 starts are accepted in one sample. A full
pool or excess start rejects the new grain, preserves audible grains, and
increments diagnostics. The kernel never steals an existing grain.

## Windows and interpolation

Durations clamp to 5–1000 ms. Hann, triangle and Tukey use a normalized
`age/(duration-1)` convention and therefore reach zero at tapered endpoints;
rectangular deliberately remains one. Tukey alpha is 0–1.

Linear and Catmull-Rom cubic interpolation support fractional positions,
signed increments, semitone pitch ratios and source-rate conversion. This is
interpolation-based resampling, not alias-free pitch shifting; extreme ratios
can alias. Stop returns silence outside the declared region, wrap maps every
tap into that region, and clamp repeats its endpoint. Single-frame sources and
reverse/high-increment reads are bounded.

## Randomization and stereo

Position/duration/density/amplitude/pitch variation, reverse probability and
stereo spread use a per-voice xorshift64* stream. Seeds and voice indices fully
determine results. Non-finite controls receive safe defaults and all domains
are clamped.

Mono grains use constant-power panning. Stereo sources retain independent left
and right content and apply the same constant-power balance. Output is the
explicit sum of windowed grains multiplied by output gain; there is no hidden
limiter, compressor or feedback. Wrappers must choose conservative grain level
for dense clouds.

## Real-time and ownership contract

`process`, note operations, triggering and reset allocate nothing, lock
nothing, perform no I/O or string lookup, and visit at most 16 voices and 256
grains per frame. Preparation and immutable asset retention happen on the
control thread. The source owner must outlive every grain that copied its view;
prepared graph retirement provides this guarantee for the reference device.
Resource destruction remains off the callback.

The fixed kernel object is approximately 33 KiB on the validated x86_64 build
(reported benchmark storage: 130 bytes per grain including apportioned shared
kernel state). The G10 has not been measured.

## Listening fixtures

Generate compact deterministic fixtures without repository audio binaries:

```sh
build/production/neurogenic-offline-renderer /tmp/cloud.wav granular
build/production/neurogenic-offline-renderer /tmp/scan.wav scan
build/production/neurogenic-offline-renderer /tmp/pitched.wav pitched
build/production/neurogenic-offline-renderer /tmp/reverse.wav reverse
build/production/neurogenic-offline-renderer /tmp/dense.wav dense
build/production/neurogenic-offline-renderer /tmp/sparse.wav sparse
build/production/neurogenic-offline-renderer /tmp/stereo.wav stereo
```

These generated sine sources prove reproducibility and finite output. They are
not subjective listening acceptance for production devices.
