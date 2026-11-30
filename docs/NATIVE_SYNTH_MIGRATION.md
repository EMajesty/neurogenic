# Production subtractive synthesizer migration

Task 101E registers `synth.subtractive.v1` as a functional native device while
retaining the existing `SubtractiveSynth` DSP implementation. The common
processor wrapper segments each block at timed note and parameter events; it
does not add another scheduler or synth voice engine.

## DSP and event semantics

The factory retains 16 voices, oscillator waveforms, pulse width, tuning,
velocity response, amplitude envelope, state-variable filter, smoothing,
deterministic oldest-voice stealing and stable `NoteIdentity` release. Note-off
sorts before note-on at an equal sample offset, matching the common event
contract. Resources and voice storage are allocated during preparation.

The canonical descriptor contains 12 identity-owned parameters in Oscillator,
Filter, Amplitude Envelope and Output groups. Runtime indices are prepared from
those stable identities. The ordinary timeline recognizes an active prepared
instrument instance before using the legacy synth pool, preventing duplicate
rendering while retaining the canonical project-visible type identity.

## Project compatibility

On load, an independently owned legacy synth instance migrates to NDS2 device
state using its existing instance ID and track routing. Instance-scoped and
track-context global synth destinations are rewritten to
`device.<instance>.<stable-parameter>`; global modulation destinations become
prepared numeric indices. Instance parameter overrides and legacy defaults are
preserved. Re-save is idempotent through the ordinary `devices.ngd` format.

Migration is deliberately all-or-nothing for the synth topology. These cases
remain on the working legacy compatibility path:

- two or more tracks explicitly share one synth instance;
- voice-scoped modulation routes require the legacy per-voice configuration;
- a stable device identity collides or the 16-instance graph budget is full.

Splitting a shared instance would change polyphony and voice stealing, and
flattening voice modulation into global parameter events would change the
music. These paths remain supported rather than silently degraded.

## Acceptance boundary

The common factory is exactly compared with the legacy synth for all four
oscillator waveforms, sample-offset note-on/off and the same parameter state.
An ordinary timeline fixture proves canonical synth events render exclusively
through the prepared instance and existing mixer. Runtime-transfer fixtures
prove a sustained voice is bit-identical to uninterrupted rendering after an
unrelated graph replacement.

Existing generic Sound presentation, descriptor pages, semantic live-note
path, controller parameter resolver and RGB projection consume this descriptor.
The legacy synth pool, preset compatibility and voice-modulation path remain
until their unsupported shared/per-voice configurations can be represented
without behavioral loss. Task 101F remains the sampler and asset migration.
