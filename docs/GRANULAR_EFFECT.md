# Production granular insert effect

`fx.granular.v1` is the production stereo live-history granular insert. It is
registered through the ordinary device registry and is valid in every routing
scope accepted by the common effect graph (track, group, auxiliary return and
master). It has no device-specific mixer or scheduler path.

## Signal and history contract

The processor prepares an eight-second, stereo `float` circular history
(3,072,000 bytes at 48 kHz). `history-length` selects the active 0.25–8 second
region without resizing. Every write has a monotonic absolute frame address.
Grains retain that address; once the writer has physically overwritten it the
reader returns silence instead of unrelated wrapped audio. Four newest frames
are guarded so interpolation cannot read future or unwritten input. Startup
therefore remains wet-silent until enough real input exists.

Freeze stops writes, preserves the current valid region and continues grain
generation and manual position changes. Dry audio continues through the mix.
On project reopen an authored freeze is armed only after the new history has
received a small valid prefix; transient rolling audio is never serialized.
Unfreeze resumes capture at the monotonic head. Reset and PANIC logically
invalidate history without clearing multi-megabyte storage in the callback.

Bypass follows the common graph boundary. Capture is suspended while bypassed;
re-enabling clears volatile history and grains so stale texture cannot return.
Compatible graph transfer may retain the processor and its history; removal,
incompatible replacement and project replacement retire it normally.

## Processing and parameters

Two independently seeded clouds share the strict 1–256 active/retiring-grain
admission object. Idle capacity is borrowable and the kernel's deterministic
fairness policy arbitrates simultaneous demand. Each cloud supplies level,
history-relative position, signed traversal, spray, duration and variation,
density and timing mode, pitch and pitch mode, reverse probability, source
width, pan and gain variation, window and interpolation. Tempo density uses
the host transport view and re-locks after a reported discontinuity.

The wet path is granular output -> prewarped TPT resonant low-pass -> bounded
drive -> output. Feedback takes that wet signal through a finite `tanh` safety
stage and writes it on the next sample; its range is 0–0.85 and its minimum
delay is one sample. Freeze also freezes feedback recording. There is no hidden
limiter. `wet` is a smoothed linear crossfade: zero is exact dry, one is wet
only. Reported fixed algorithmic latency is zero; intentional history-relative
playback delay is musical state, not dry-path latency.

The generic FX pages are Overview, Input/History, Cloud A/B Source, Grain and
Texture, Feedback/Tone, and Timing/Quality. Numeric controls use the common
automation, modulation, lock, macro and history authorities.

## Bounded diagnostics and Task 104C

`granular::RuntimeSnapshot` is the reusable bounded publication payload. It
contains only counts, two positions, history duration/head, freeze state and
rejection totals—never source pointers or the grain pool. A host publisher must
copy it through the existing revisioned control mailbox; direct audio-thread
inspection is forbidden. A custom visual consumer is deferred.

`granular::StereoHistory` and its absolute-frame reader are the Task 104C
foundation. Task 104C may add capture ownership, frozen regions and external
recording handoff, but must retain the same no-allocation reader and must not
turn mutable history into a project sample asset.

Task 104C keeps absolute addresses monotonic across reset and adds explicit
capture generations, so a pre-reset view cannot read unrelated post-reset PCM.
`RollingCapture` reuses this reader and materializes retained versions into
prepared banks incrementally. Effect freeze is not conflated with retaining a
region or pausing a recorder.

## Listening renders

The reproducible workflows use generated sources and the scenario runner. Run:

```sh
tools/render-granular-effect-listening-fixtures.sh /tmp/neurogenic-granular-fx
```

The command renders frozen wash, rhythmic fragmentation, reverse delay,
octave shimmer, metallic, evolving dual-cloud and feedback-texture captures.
No copyrighted or generated WAV collection is stored in the repository.

Software regression does not replace subjective listening or physical G10
acceptance; both remain NOT RUN unless owner evidence is recorded.

Task 104C2 reuses this effect's generation-aware `StereoHistory` contract for
application-owned rolling capture. Capture source changes invalidate history
generation; retained immutable versions remain distinct from effect freeze and
continue safely after the live ring overwrites their original addresses.
