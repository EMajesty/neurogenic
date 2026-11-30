# Native sampler migration

## Implemented boundary

`sample.main` now has a functional registered lifecycle factory. The factory is
a host-rendered adapter: AudioEngine's existing bounded sampler voice pool and
immutable sample-version table remain the sole production DSP and asset
authorities. The adapter consumes the already-rendered stereo track buffer and
places it in the ordered prepared device chain, allowing registered effects to
follow the sampler without rendering the source twice.

Eligible single-owner sampler tracks migrate atomically to stable device
instance state. State retains the instance and track identities, four existing
descriptor values, and stable project sample-slot asset references. Slice,
region, pad, choke, recording and waveform state remain in `SliceProject`,
SampleManager and their existing services. Migration is idempotent and retains
the complete legacy representation when identity/capacity/asset admission fails
or one sampler instance is deliberately shared by several tracks.

## Musical and asset semantics

Timeline, live pad, repeat, recording, overdub and erase events still enter the
ordinary scheduler and existing sample voice engine. Mono/stereo interpolation,
pitch, reverse, region loops, slices, choke, fades, voice stealing and stable
note release therefore retain their established behavior. Active voices keep
their original immutable sample version after replacement; new voices use the
new active version. Recording and live-loop finalization continue publishing
through SampleManager and AudioEngine's sample-version queue.

The scalar registry descriptors describe existing gain, pitch, start and end
concepts. Rich assignment, boundary, slice and recording operations remain in
the dedicated Sample/Slice presentation and are not misrepresented as scalar
device parameters.

## Retained compatibility paths

- The shared engine sampler voice pool is retained; it is not copied into each
  prepared device instance.
- Multi-track shared sampler instances remain legacy-authored because the
  current graph requires one routing track per instrument entry.
- Existing sample automation, locks, macros, Scenes and presets continue using
  their established stable destinations and services.
- The 16-device authored graph and 256-event prepared block limits remain.

These restrictions preserve valid projects and are explicit SDK-readiness
constraints, not claims of a fully independent sampler processor.
