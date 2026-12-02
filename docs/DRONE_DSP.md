# Drone DSP

`synth.drone.v1` is an original bounded NEUROGENIC synthesis topology. VHIKK X
and similar experimental instruments define a musical territory, not an API,
algorithm or compatibility target.

## Signal topology

Each voice owns three phase-continuous oscillators. A and B morph continuously
from sine through triangle to a PolyBLEP-corrected saw; C uses the same bounded
oscillator but defaults to a sine subharmonic. B has an authored ratio and fine
detune, C an independent ratio. B phase-modulates A, A/B feed a ring term, the
B/C difference supplies cross-coupling, and the previous shaped sample supplies
the only feedback path. There is no instantaneous algebraic loop.

The interaction sum enters a triangle-reflection wavefolder and a `tanh` drive
stage. Drive gain is explicitly compensated by its square root; this is gain
staging, not a limiter or automatic loudness normalizer. Discontinuous shapes
use PolyBLEP at their principal discontinuity. Nonlinear stages can still alias
at high pitches and extreme fold/interaction because version 1.0 deliberately
does not add oversampling or latency.

Three bounded topology-preserving-transform state-variable band-pass
resonators per channel receive the shaped signal. Bilinear integrators keep the
advertised tuning and damping range stable. Their ratios move from harmonic
toward inharmonic under Structure/Spread, and a small channel detune creates
genuine stereo energy. Frequencies are bounded below Nyquist and damping is
bounded away from zero. Non-finite recovery clears signal state, but it is not
the stability mechanism: feedback, frequency and damping are bounded before
processing.

## Evolution, ownership and bounds

Every voice has a slow sine source and deterministic smoothed sample-and-hold
source. Motion is a fixed musical mapping into fine pitch movement; authored
random depth and seed remain separate. This complements host automation rather
than introducing a second routing matrix. Seed changes occur only on authored
parameter events or preparation.

Slow and spatial modulation use bounded per-voice phase accumulators, avoiding
long-performance precision loss from an ever-growing frame counter. Pitch,
ratios, interaction, fold, drive, resonator controls, width and output use a
12 ms one-pole transition. Continuous Note therefore changes live without
restarting phase. Width zero is exact dual-mono; nonzero width retains the
bounded resonator decorrelation and equal-power movement.

Storage is fixed for eight pitched voices plus one independent continuous
voice. The authored default is four. A new note uses a free slot within the
authored limit, otherwise deterministically steals the oldest. Release matches
full `NoteIdentity`, not pitch. Voice state is cleared on stealing, so old tails
cannot resurrect under a new owner.

Pitched voices use full ADSR. Release begins at the actual note-off level. The
continuous voice has a separate smooth activation ramp, a bounded 30 ms
authored-disable fade, and never owns a pitched note. PANIC/reset remains
immediate, clears every voice and latches continuous generation off; transient
modulation cannot clear that latch. The musician must cycle the authored
Continuous control off then on to resume it.

All processor storage is prepared or embedded before activation. Processing
per frame is bounded by nine voices and performs no allocation, lock, file I/O,
logging or owning-resource destruction.
