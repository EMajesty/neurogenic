# Multi-engine drum synthesizer

The production native instrument is `synth.drums.v1`, implementation 1.0 and
state format 1. It is an additional synthesized kit and does not replace
`sample.main` or sample-based drum workflows.

## Kit architecture

Sixteen identity-owned slots map by default to MIDI notes 36–51 and expose 14
stable destinations each (224 total): Engine, MIDI Note, Tune, Decay, Body,
Tone, Transient, Texture, Pan, Level, Mute, Choke Group, Velocity and Gate.
Each slot has its own generic descriptor page. Automation, parameter locks,
modulation and macros therefore target `slot-NN-parameter`, never a mutable
"selected slot" alias. Engine-specific meanings are documented in
[`DRUM_DSP.md`](DRUM_DSP.md); every displayed destination has processing
semantics.

The reference controller's sixteen performance pads naturally address the
default 16-note map. P1–P8 remain the right-side two-column/four-row contextual
encoders and F1–F8 remain below the display. The current generic UI presents
stable slot pages and ordinary device editing. A dedicated selected-slot kit
overview, pad highlighting, and copy/initialize-slot actions remain a follow-up;
selection must use existing modifier ownership and must never manufacture a
note-on.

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
triggering, parameter authoring, stereo PCM, persistence and PANIC. Dedicated
slot-browser interaction, controller pad-selection feedback, live-recording
kit demonstrations, and complete per-engine TEST-004 spectral fixtures remain
explicit acceptance backlog rather than claimed coverage.
