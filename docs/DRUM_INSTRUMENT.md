# Multi-engine drum synthesizer

The production native instrument is `synth.drums.v1`, implementation 1.0 and
state format 1. It is an additional synthesized kit and does not replace
`sample.main` or sample-based drum workflows.

## Kit architecture

Sixteen identity-owned slots map by default to MIDI notes 36–51 and expose 14
stable destinations each (224 total): Engine, MIDI Note, Tune, Decay, Body,
Tone, Transient, Texture, Pan, Level, Mute, Choke Group, Velocity and Gate.
Each slot has a contextual Overview and Setup page. Automation, parameter locks,
modulation and macros therefore target `slot-NN-parameter`, never a mutable
"selected slot" alias. Engine-specific meanings are documented in
[`DRUM_DSP.md`](DRUM_DSP.md); every Overview destination has processing
semantics for every engine.

The reference controller's sixteen performance pads naturally address the
sixteen semantic slots. P1–P8 remain the right-side two-column/four-row
contextual encoders and F1–F8 remain below the display. SHIFT+pad selects a slot
without sound and opens Tune, Decay, Body, Tone, Transient, Texture, Pan and
Level. Normal pad press/release auditions that slot through source-aware
ownership. This semantic pad address is independent of `slot-NN-note`;
external MIDI continues to use the authored mapping and duplicate mappings
layer deterministically. Selected, active and muted states use ordinary bounded
feedback. F1–F3 initialize, copy and paste the selected slot. Paste preserves
destination identities and excludes MIDI mapping unless explicitly requested.

The reusable actions are `device.performance-slot-select.v1`, `-on.v1`,
`-off.v1`, `-parameter-set.v1`, `-initialize.v1`, `-copy.v1` and `-paste.v1`.
Selection, audition and copy do not dirty the project.

The device uses a 32-voice pool. One-shot engines permit overlapping tails;
Gate opts a slot into exact-owner note-off. Choke groups are separate from
source ownership. Stereo per-slot gain and pan feed ordinary track routing and
effects. Multi-output kits are not advertised.

## Starting points and listening

The deterministic workflow demonstrates Analog, Trip-hop, Industrial,
Minimal, Broken Machine and Dub parameter starting points. Render them with:

```sh
tools/render-drum-listening-fixtures.sh \
  ./build/dev/neurogenic-scenario-runner /tmp/neurogenic-drum-listening
```

WAV files are generated into the requested directory and are not committed.
These are executable starting points rather than installed factory preset
packages. Subjective listening and physical G10/N150 acceptance remain open.

## Current limits

The common registry permits 512 parameters, so all 224 kit destinations remain
ordinary identity-owned state. The older 64-value legacy preset array is not
the authority for this device. The initial workflow proves insertion, MIDI
triggering, parameter authoring, stereo PCM, persistence and PANIC. The kit
interaction workflow additionally proves silent SHIFT selection, contextual
editing, semantic audition and identity-preserving copy/paste. Complete
live-recording/overdub demonstrations, installed preset packages and the
exhaustive per-engine TEST-004 spectral matrix remain explicit backlog.
