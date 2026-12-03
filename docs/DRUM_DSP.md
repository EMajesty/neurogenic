# Native drum DSP

`synth.drums.v1` is a bounded stereo percussion processor with 16 stable slots
and 32 preallocated voices. Each slot selects one of eight engines: kick,
snare, hi-hat, clap, tom, metal/FM, noise or impulse. Engines share a
deterministic xorshift noise source, exponential percussion envelopes, a
topology-preserving-transform state-variable filter and bounded `tanh`
nonlinearity. No voice allocation, ownership destruction, file access or lock
occurs while processing.

## Algorithms

- Kick combines a swept sine, a short noise click and bounded drive.
- Snare combines two inharmonic sine bodies with filtered noise and snap.
- Hi-hat multiplies three inharmonic bipolar oscillators, blends noise and
  applies high-pass shaping. Its discontinuous oscillators are not alias-free.
- Clap sums two to six deterministic noise bursts and an exponential tail.
- Tom uses a swept sine plus a bounded noise transient.
- Metal/FM phase-modulates one oscillator from an inharmonic partner and adds
  bounded shaping.
- Noise uses the TPT filter in band- or high-pass mode followed by drive.
- Impulse emits a bounded 0.2–8.2 ms tonal or noise-polarity excitation and
  retires immediately afterward.

## Contextual control meanings

Tune transposes tonal components for every engine; for clap it changes burst
spacing and filter frequency, and for noise it tunes the filter. Decay is the
common complete-tail envelope. Body selects fundamental/noise balance,
resonance, tail weight or impulse duration according to the engine. Tone
controls kick waveform shape, snare/hat/clap/noise filtering, tom harmonics,
metal ring contribution and impulse frequency. Transient controls pitch sweep,
snap, initial hat energy, clap burst count, nonlinear metal/noise excitation or
impulse contour. Texture controls drive, resonance, metallic ratios, burst
spacing, filter mode or deterministic noise polarity. Pan and Level always act
after the complete engine signal.

All pitch increments clamp below Nyquist. This is a conservative anti-overrun
measure, not oversampling or alias-free synthesis. Filter coefficients depend
on the prepared sample rate.

## Voice and choke semantics

A note-on snapshots its slot's effective parameters, so an active percussion
tail is stable while later authored or modulated values affect subsequent
hits. Multiple slots mapped to the same MIDI note layer deterministically.
Repeated hits overlap until the 32-voice pool is full; the oldest voice is then
replaced. Gate-enabled voices release only for their exact `NoteIdentity`.
One-shot voices intentionally ignore note-off.

Choke groups 1–8 are independent of note ownership. A new hit fades voices in
the same group but another slot over 5 ms. Gate note-off applies one idempotent
10 ms fade to its exact owner. These ownership fades multiply the complete
engine output after its engine-specific natural tail, including clicks, noise
bursts and impulses. PANIC and reset retire every voice immediately. Muting a
slot prevents new hits and does not cut an existing tail.

Automation, modulation and parameter-lock events update effective slot state
at their sample offset. Note-on snapshots that state; later changes affect
subsequent hits rather than rewriting an existing tail.

Per-slot output uses equal-power pan. A slot has level and velocity-depth
controls; the initial production device emits one stereo kit output. Individual
drum output ports require a future general multi-output routing contract.
