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

The per-instance grain budget is 1–256 (default 64). A callback-owned shared
counter includes active and retiring grains from both kernels. Enabled clouds
may borrow all idle capacity; because A is processed first, A wins a genuinely
simultaneous request for the final slot deterministically. Disabling a cloud
blocks its new starts but its tails remain counted. Reducing the budget below
the active count permits natural retirement and rejects every new start until
the count is below the new limit. No audible grain is stolen.

Attack and release are applied per musical voice. Grain ownership records the
voice-slot generation, so a surviving grain cannot inherit a newly stolen
slot's envelope. Voice stealing is deterministic (first admitted slot when all
are occupied), and stale note-off identity cannot release its replacement.
PANIC/reset
clears all voices and grains and latches continuous generation off. Continuous
generation can only resume after its authored switch is toggled off and on (or
a newly activated project explicitly enables it).

Each cloud persists its own fixed asset slot, root note, region, position,
freeze, signed scan speed, spray, duration, density and variation, pitch and
variation, reverse probability, stereo width, window, interpolation and
boundary policy. Freeze stops traversal, not grain production; authoring the
position while frozen remains valid. Pitch and scan speed are independent.
An empty A slot is represented explicitly and never shifts B into A. Active
grains retain their spawn-time immutable source view when a prepared
asset version changes.

Authored position is separate from the callback traversal cursor. Manual
position events reset the cursor; freeze holds it; unfreeze resumes from it;
capture/save persists the authored position, not transient playback progress.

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
- resonance is explicitly unavailable/non-assignable until a bounded resonant
  tone stage replaces the current stable one-pole low-pass; and
- the generic Sound UI is authoritative; a bounded dual-waveform/activity
  visualization and portable asset-bearing factory presets are not included.

Consequently this is a coherent playable production milestone, not full
Task 104A acceptance. Physical G10 audio and listening acceptance remain not
run.
