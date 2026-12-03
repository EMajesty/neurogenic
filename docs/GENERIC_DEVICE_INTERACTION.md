# Generic device interaction

Task 101C2 adds acknowledged authored graph operations and a shared revisioned
presentation snapshot. Sound/FX Slint pages and Reference Controller V2 P1-P8
resolve the same stable pages and normalized values. Structural changes are
prepared off the callback and adopted only after callback acknowledgement.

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
and submitting numeric indices. Bypassed effects consume parameter events
through a zero-frame control call while the host substitutes dry audio; DSP
tail state is frozen and accepted values are present when bypass ends.

Descriptors generate stable pages of up to eight parameters for Slint and the
reference controller. The semantic registry includes browser, instance/page
selection, set, adjust and bypass operations. The descriptor-rich experimental
instrument exercises ten parameters across linear, log, bipolar, integer,
Boolean, enumeration and non-automatable cases without a custom processor
dispatch branch or parameter page.

## Semantic performance slots

Multi-slot devices may describe bounded semantic performance slots with a
stable slot identity, parameter-context identity and parameter prefix. The host
uses these declarations for selected-slot pages, semantic triggering and
controller feedback without encoding a physical layout in the processor.
Selection changes presentation only: automation, locks, macros and modulation
continue to address full stable parameter identities. Semantic slot triggers
are distinct from externally mapped MIDI notes, so a drum pad continues to
address its intended slot after MIDI remapping.

## Migration boundary

The production sampler retains legacy persistence until Task 101F. Task 101D
effects and independently owned Task 101E synth instances use the registry
catalogue, common parameter pages and stable routing; shared/per-voice synth
configurations retain a compatibility path. Full project graph
authoring, polished generated-Slint browsing, and complete legacy
automation/macro/controller adapters remain explicit migration work. Arbitrary
graphs, public binary loading and external plugins remain out of scope.

## Task 101C3 ownership policy

One acknowledged structural graph edit may be pending. Parameter and further
structural edits are rejected during that interval, so callback activation can
never overwrite an accepted parameter value. Cancellation performs targeted
instrument-identity reconciliation and preserves unrelated timeline edits.
Unadmitted prepared graphs are explicitly retired.

Track processing is canonical: a generic instrument, when present, is the
source; otherwise existing sampler or subtractive-synth audio already in the
mixer track buffer is the source. Ordered generic effects then run before the
legacy native rack and the existing mixer. Instrument replacement and effect
movement operate per track even when authored configuration entries are
interleaved.

Structural and parameter edits participate in unified history. Undo/Redo uses
the same prepared, acknowledged activation path and stores value-owned graph
configuration rather than runtime pointers. Current structural edits rebuild
generic processors and therefore reset generic voices and tails; this is an
explicit limitation while native migration is staged.
## Descriptor-owned asset sources

Generic instruments with `asset_requirements` expose a Sound `Sources` view.
It copies the bounded project sample-slot inventory, shows each stable
requirement identity and current binding, and dispatches
`device.asset-assign.v1` or `device.asset-clear.v1`. Assignment remains a
prepared structural transaction with ordinary history and persistence; it is
not represented as a scalar parameter. Canceling navigation performs no
mutation. Missing or empty slots remain visible and recoverable.
