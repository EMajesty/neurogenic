# Dual-cloud granular synthesizer

`synth.granular.v1` is the first production consumer of the shared granular
kernel. It is registered as a native instrument and therefore uses the common
prepared lifecycle, timed events, identity-owned NDS2 state, generic Sound
pages, controller parameter resolution, automation, locks, modulation and
macro discovery.

## Processing and ownership

Two kernel instances provide independent Cloud A and Cloud B scheduling and
immutable prepared sample views. Both clouds participate in each musical
voice, while `NoteIdentity` owns release; overlapping notes of equal pitch are
not conflated. Fifteen note voices are available and slot 15 is reserved for
explicit continuous generation. Default authored polyphony is eight.

The per-instance grain budget is 1–256 (default 64). When both clouds are
enabled, A receives the odd extra slot and B receives the remaining half. A
disabled cloud admits no new grains and the enabled cloud receives the whole
budget. Existing grains finish normally. Pressure rejects new grains without
stealing an audible grain. Kernel start limits remain bounded at 16 starts per
sample per cloud.

Attack and release are applied per musical voice. New grains continue during
release and voice generation stops when the bounded release reaches zero;
existing grains then finish within the 1000 ms maximum duration. PANIC/reset
clears all voices and grains and latches continuous generation off. Continuous
generation can only resume after its authored switch is toggled off and on (or
a newly activated project explicitly enables it).

Each cloud persists its own asset reference, root note, region, position,
freeze, signed scan speed, spray, duration, density and variation, pitch and
variation, reverse probability, stereo width, window, interpolation and
boundary policy. Freeze stops traversal, not grain production; authoring the
position while frozen remains valid. Pitch and scan speed are independent.
Active grains retain their spawn-time immutable source view when a prepared
asset version changes.

The output stage provides a smoothed one-pole low-pass tone control, drive and
level. Density/polyphony gain management is deliberately conservative and no
hidden limiter is used.

## Generic presentation

The descriptor publishes an Overview page and separate Source and Grain pages
for each cloud. Pages are consumed unchanged by generated Sound presentation
and Reference Controller V2. P1–P8 labels correspond to the physical encoders
on the right of the display in the two-column/four-row order; F1–F8 labels
remain along the bottom edge. Asset choice is structural authored state, not a
fake real-time scalar parameter.

## Current production milestone limitations

The registered device and ordinary processing path are functional, but the
following requested production refinements remain explicit follow-up work:

- chromatic/scale/octave pitch-variation modes and tempo-synchronized density
  or traversal are not yet exposed;
- seed authoring and pan/amplitude variation remain kernel-level rather than
  production descriptors;
- the resonant component of the requested filter is not yet implemented (the
  current tone stage is a stable one-pole low-pass); and
- the generic Sound UI is authoritative; a bounded dual-waveform/activity
  visualization and portable asset-bearing factory presets are not included.

Consequently this is a coherent playable production milestone, not full
Task 104A acceptance. Physical G10 audio and listening acceptance remain not
run.
