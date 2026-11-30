# Prepared device lifecycle

The supported source SDK aliases this lifecycle without wrapping it. Control
thread and callback ownership rules therefore apply identically to built-in and
source-linked devices.

Task 101B introduces a provisional, internal source-level lifecycle for devices.
It is not a public binary ABI and it does not load shared libraries.

## Ownership states

A `DeviceDescriptor` describes a stable device type and may expose a control-
thread factory. A `DeviceInstanceState` is a project-local value identified by
an independent `DeviceInstanceId`. `PreparedDeviceGraph::prepare` resolves all
stable type identities, invokes factories, validates ports and state, allocates
buffers, and prepares processors before engine admission. The prepared graph is
then owned by one of four fixed engine graph slots.

The lifecycle is:

1. register and discover on the control thread;
2. instantiate, validate, allocate, and `prepare` on the control thread;
3. admit the prepared graph as part of a prepared publication transaction;
4. perform bounded, non-failing `activate` on the callback;
5. call `process` once per device per block;
6. `reset` on PANIC and `deactivate` on replacement/project retirement;
7. mark the old graph retired on the callback;
8. reclaim and destroy retired processors on the control thread.

There are four graph slots and at most sixteen instances per graph. Graph
preparation receives 48 kHz by default, an admitted maximum block size, stereo
port requirements, and an event capacity of 256. Multiple instances of one
type are separate factory products and retain separate state.

## Current proof and migration boundary

Two internal proof types exercise the factory path: a deterministic note-driven
instrument and a deterministic gain effect. Both enter ordinary `AudioEngine`
master processing through registry factories and the prepared graph; neither
has an `EffectProcessorType` value or a type-specific engine dispatch branch.
They are architectural fixtures, not polished user devices.

Task 101D moves gain, low-pass, saturation and stereo delay to common prepared
factories. Task 101E adds exclusive compatible-runtime transfer and a functional
production subtractive-synth factory. Delay storage and synth voices are
prepared off-thread; exact fixtures prove tails and voices survive unrelated
compatible edits. Shared/per-voice-modulated synth configurations and the
sampler retain their proven legacy owners. See `DEVICE_RUNTIME_TRANSFER.md`.

Task 101F precomputes compatible transfer plans on the control thread. Callback
activation validates only the expected source graph generation, bounded source
entry index and numeric instance identity. `sample.main` uses a host-rendered
adapter: the existing AudioEngine voice/version service renders once into the
track buffer, then the prepared chain consumes that buffer.

## Missing implementations

Missing device configuration retains stable type/instance identity and bounded
state outside the runtime processor. A missing instrument prepares a silent
placeholder; a missing audio effect prepares a bypass placeholder. Category is
captured explicitly rather than inferred from a display name. No similar type
is substituted. Supplying the original implementation and preparing a
replacement graph restores normal factory resolution.

All callback operations are allocation-, lock-, I/O-, discovery-, and
destruction-free. Third-party plugin adapters will require a separate trust and
isolation policy; this native contract does not imply their real-time safety.
