# Granular device design handoff

The experimental SDK device
`org.neurogenic.experimental.granular-reference.v1` proves prepared immutable
assets, ten descriptor-driven parameters, timed notes/parameters, NDS2 capture,
ordinary prepared-graph PCM and offline rendering. It is an architecture
fixture, not a production instrument.

## Task 104A — granular instrument

The production instrument is registered as `synth.granular.v1`: two
independent prepared sample clouds share one deterministic per-instance grain
budget and ordinary polyphonic note ownership. Task 104A4 completes corrected ADSR release timing,
authored randomness, pitch modes, host-tempo density/traversal, resonant tone
shaping, alternating cloud admission, transport-discontinuity phase re-lock and
the generic asset picker. See `GRANULAR_INSTRUMENT.md` for the remaining
visualization, portable-preset and physical-listening gates.

Build a project-authored sample selector on the prepared asset handoff; retain
stable NoteIdentity-to-voice ownership; add note envelopes, source traversal,
freeze semantics, musical defaults, modulation and generic pages. Preserve old
asset versions for active grains. Add application-level save/reopen, recording,
automation, controller and Slint acceptance. The kernel already separates note
pitch from source traversal.

## Task 104B — granular insert effect

Task 104B registers `fx.granular.v1`. It consumes actual stereo effect input
through a prepared eight-second absolute-addressed ring and runs two shared-
budget kernel clouds. Freeze, bounded feedback, dry/wet, TPT tone shaping and
generic FX parameter pages are specified in `GRANULAR_EFFECT.md`. Mutable
history is intentionally distinct from immutable prepared sample assets.

Provide a separately owned bounded input-history source, wet/dry and freeze.
Specify pre/post-fader placement and latency. Feedback, if added, belongs to the
wrapper and needs an explicit safe bound; the shared kernel has none.

## Task 104C — rolling live buffer

Add control/callback ownership for a circular capture buffer, monotonic source
versions, read/write separation, frozen regions and safe replacement. Recording
policy remains with existing authorities. A ring-buffer source adapter must
provide stable readable ranges without copying or invalidating active grains.

Task 104D remains the independently registered continuous-generation drone
synthesizer. Task 104E remains drum synthesis. Neither is required to use this
kernel.

## Remaining production decisions

- a bounded dual-waveform/activity snapshot remains a host presentation task;
- glide remains a later musical design decision;
- CPU admission must choose practical per-device grain budgets, especially on
  the unmeasured G10;
- anti-aliasing, transient preservation and phase-coherent stretching are not
  implemented;
- live input history and feedback require separate bounded ownership designs.
