# Drone and texture synthesizer

The production native instrument is registered as `synth.drone.v1`,
implementation 1.0/state format 1. It uses ordinary device selection, note
scheduling, generic Sound pages, automation, modulation, locks, macros, project
state and effects routing.

## Performance model

The first descriptor page is the eight-control Overview expected by the
reference controller's right-side P1-P8 encoders:

| Control | Stable identity | Musical contribution |
|---|---|---|
| P1 | `pitch` | global semitone offset |
| P2 | `structure` | resonator interval inharmonicity |
| P3 | `interaction` | phase/ring interaction contribution |
| P4 | `fold` | wavefold depth |
| P5 | `resonance` | resonator damping contribution |
| P6 | `motion` | internal evolution depth |
| P7 | `space` | stereo movement contribution |
| P8 | `intensity` | fold/output excitation contribution |

These are independent authored contributions; they do not overwrite detailed
values. Detailed pages cover Voice, Oscillators, Interaction, Shaping,
Resonators, Modulation and Stereo/Output. Every descriptor has a processing
path. Stable identities and page order are part of the 1.0 project contract.

Continuous is explicit and persisted. When enabled it uses Continuous Note as
its base pitch and needs neither transport nor a held note. PANIC intentionally
does not restart it; cycle Continuous to resume. Pitched pads, MIDI and sequence
events can play concurrently and retain source-aware ownership. Default
polyphony is four, maximum eight, plus the independent continuous voice.

ADSR ranges are Attack/Decay 2 ms–20 s, Sustain 0–100%, Release 5 ms–30 s.
Ratios cover 1/16–8x (C) and 1/8–8x (B), B detune ±100 cent, feedback 0–85%,
drive 0–30 dB and output 0–1.5x. The maximums are sound-design limits, not an
equal-loudness promise.

## Starting points and listening

The portable workflow supplies Subterranean, Monolith, Rust, Black Static,
Breathing Machine, Orbital, Pressure Vessel and Pulse Engine. They are
parameter-only and require no copyrighted assets.

```sh
tools/render-drone-listening-fixtures.sh \
  ./build/dev/neurogenic-scenario-runner /tmp/neurogenic-drone-listening
```

Generated WAVs are not committed. Deterministic PCM does not replace owner
listening or physical appliance acceptance.

## Known limitations

Version 1.0 has no oversampled quality mode, user-routable internal modulation
matrix, custom visualization, per-note glide or embedded delay/reverb. Factory
starting points are executable workflows because the current catalogue does
not install built-in preset packages. G10/N150 performance and subjective sound
acceptance remain unmeasured.

