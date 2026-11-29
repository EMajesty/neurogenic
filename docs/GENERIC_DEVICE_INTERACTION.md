# Generic device interaction

The Task 101C generic path connects registered devices to ordinary timeline,
mixer and parameter authorities without device-type dispatch branches.

A prepared instance records stable device-instance and track identities.
Ordinary compiled note events retain sample offsets and `NoteIdentity`; the
engine translates eligible events into bounded device events. Multiple generic
instruments render into existing mixer track buffers, and ordered effects on
the same track follow the instrument. Existing gain, pan, mute, solo, group and
master processing remains authoritative. Events carry the active graph
generation so queued events cannot target a replacement graph that reuses an
instance ID.

Generic parameter timeline events use that same sample-offset path. Control
clients use `DeviceParameterService`, resolving identities outside the callback
and submitting numeric indices. Bypassed effects continue consuming parameter
events while the host substitutes dry audio, so accepted changes are present
when bypass ends.

Descriptors generate stable pages of up to eight parameters for Slint and the
reference controller. The semantic registry includes browser, instance/page
selection, set, adjust and bypass operations. The descriptor-rich experimental
instrument exercises ten parameters across linear, log, bipolar, integer,
Boolean, enumeration and non-automatable cases without a custom processor
dispatch branch or parameter page.

## Migration boundary

The production sampler, subtractive synth and native effects retain legacy
persistence and dedicated screens until Tasks 101D–101F. Full project graph
authoring, polished generated-Slint browsing, and complete legacy
automation/macro/controller adapters remain explicit migration work. Arbitrary
graphs, public binary loading and external plugins remain out of scope.
