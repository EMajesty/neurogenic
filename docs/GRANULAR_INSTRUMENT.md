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

Attack, decay, sustain and release are applied per musical voice. Velocity
response continuously selects between fixed-level and velocity-scaled notes.
Parameter changes affect the active stage from the next processed sample;
release remains bounded by the authored release time. Grain ownership records the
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

Each cloud now appends stable 1.1 descriptor identities for an authored seed,
gain variation, pan variation, pitch-variation mode, scheduling mode, density
sync and traversal sync. Pitch modes are continuous, chromatic, C-major scale
and octave-only. Played-note key tracking is measured from each cloud's root
note and is added to base grain pitch before the independently randomized and
quantized offset; none of these values changes traversal speed.

Free density is expressed in grains/second. Synchronized density uses quarter,
eighth, dotted-eighth, eighth-triplet, sixteenth and sixteenth-triplet host
divisions. Synchronized traversal covers one region in 1/2, 1, 4, 8 or 16
beats. It reads the host transport tempo and pauses while transport is stopped;
free scheduling and continuous generation remain transport-independent. Tempo
changes alter the next intervals without a second BPM clock. A later musical
phase-lock refinement is still required for discontinuous transport seeks.

The output stage uses a smoothed, bounded two-integrator state-variable
low-pass with 20 Hz–20 kHz cutoff and 0–0.95 resonance, followed by drive and
level. Non-finite filter state is cleared locally. No limiter is hidden in the
instrument.

## Generic presentation

The descriptor publishes an Overview page, Source and Grain pages for each
cloud, Voice/Envelope, and per-cloud Texture pages. Pages are consumed unchanged by generated Sound presentation
and Reference Controller V2. P1–P8 labels correspond to the physical encoders
on the right of the display in the two-column/four-row order; F1–F8 labels
remain along the bottom edge. Asset choice is structural authored state, not a
fake real-time scalar parameter.

## Resource fairness

The strict shared active counter still includes retiring grains. When both
clouds have active scheduling ownership, each receives a deterministic half
share (A receives the odd slot); either cloud may borrow the full budget while
the other has no scheduling owner. Kernel service order also alternates every
sample. Admission never steals an audible grain. Budget reductions below active
usage reject all starts until natural retirement. Fairness is cloud-level; a future engine-wide granular
admission service and stronger per-voice weighted fairness remain open.

## Current production limitations

The registered device and ordinary processing path are functional, but the
following requested production refinements remain explicit follow-up work:

- synchronized scheduling follows tempo but does not yet re-phase grain clocks
  on transport seeks or pattern boundaries;
- the scale-constrained mode currently supplies the stable C-major set; project
  scale selection and glide are deferred;
- `device.asset-assign.v1` and `device.asset-clear.v1` are the authoritative,
  undoable asset workflow, but the generated Sound page still lacks a dedicated
  sample-library slot picker;
- the generic Sound UI is authoritative; a bounded dual-waveform/activity
  visualization and portable asset-bearing factory presets are not included;
  reproducible workflows remain the listening-fixture source; and
- engine-wide granular admission and physical G10 listening/performance are not
  accepted.

Consequently the core musical processor is substantially complete, but full
Task 104A acceptance remains blocked by musician-facing asset selection,
transport re-phasing, presets/visualization and broader declarative PCM
coverage. Physical G10 audio and listening acceptance remain not run.
