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
Parameter changes affect the active stage from the next processed sample.
Release duration is latched at note-off from the actual release-start level,
so low sustain and velocity do not shorten the requested release; sustain
changes use a short smoothing transition. Grain ownership records the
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
sync and traversal sync. Pitch modes are continuous, chromatic, selected-scale
and octave-only. The appended per-cloud scale identity selects major, natural
minor or pentatonic; existing states default to major. Played-note key tracking is measured from each cloud's root
note and is added to base grain pitch before the independently randomized and
quantized offset; none of these values changes traversal speed.

Free density is expressed in grains/second. Synchronized density uses quarter,
eighth, dotted-eighth, eighth-triplet, sixteenth and sixteenth-triplet host
divisions. Synchronized traversal covers one region in 1/2, 1, 4, 8 or 16
beats. It reads the host transport tempo and pauses while transport is stopped;
free scheduling and continuous generation remain transport-independent. Tempo
changes alter the next intervals without a second BPM clock. Transport start,
restart, seek, pattern-loop discontinuity and sync-mode changes re-arm the
fractional scheduler from the host block-start musical tick. Integer host tick
resolution is documented; sub-tick phase accuracy is not claimed.

The output stage uses a topology-preserving-transform state-variable low-pass.
Its prewarped coefficient provides useful 20 Hz–20 kHz control at 48 kHz
without the former 0.99 integration clamp and 7.9 kHz saturation. Cutoff and
damping are smoothed, resonance is bounded to 0–0.95, and the explicit drive
stage follows the filter. No limiter is hidden in the instrument.

Stereo source width and grain pan variation are separate. Width 0 produces a
mono-compatible mid signal, width 0.5 preserves the prepared left/right
channels, and width 1 doubles mid/side width. Per-grain pan is a stereo balance
and does not first collapse stereo source content.

## Generic presentation

The descriptor publishes an Overview page, Source and Grain pages for each
cloud, Voice/Envelope, and per-cloud Texture pages. Pages are consumed unchanged by generated Sound presentation
and Reference Controller V2. P1–P8 labels correspond to the physical encoders
on the right of the display in the two-column/four-row order; F1–F8 labels
remain along the bottom edge. Asset choice is structural authored state, not a
fake real-time scalar parameter. The generated Sound `Sources` view enumerates
descriptor-owned slots and loaded project samples and invokes ordinary
assign/clear transactions.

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

- glide is deferred;
- the generic Sound UI and reusable source picker are authoritative; a bounded dual-waveform/activity
  visualization and portable asset-bearing factory presets are not included;
  eight reproducible WAV fixtures remain the listening source; and
- engine-wide granular admission and physical G10 listening/performance are not
  accepted.

The musical processor and essential asset workflow are accepted in software.
The custom waveform/activity visualization, reviewed portable asset-bearing
presets, broader automation/macro PCM matrix and physical G10 listening remain
explicit acceptance gaps.

Render the deterministic listening set with:

```sh
tools/render-granular-listening-fixtures.sh \
  ./build/dev/neurogenic-scenario-runner /tmp/neurogenic-granular-listening
```

Task 104C adds immutable retained-region versions suitable for the prepared
asset boundary. Task 104C2 adds acknowledged volatile binding to either cloud;
the instrument still never inspects mutable rolling history. A volatile binding
must be committed and rebound to a project sample before save.
