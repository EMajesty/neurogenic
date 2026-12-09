# Unified device architecture specification

The Task 103 granular library is a DSP consumer of the common lifecycle rather
than a new device category. Immutable sample owners remain prepared resources;
the kernel receives bounded numeric source views and internal grain scheduling
does not create another host scheduler.

SDK 0.1 exposes these existing device-layer contracts directly. External source
is compiled into the host and invoked by an explicit generated registrar list;
there is no second registry, processor interface or parameter authority. A
loadable binary boundary remains future work.

Task 101C parameter and generic-interaction details are specified in
[`DEVICE_PARAMETERS.md`](DEVICE_PARAMETERS.md) and
[`GENERIC_DEVICE_INTERACTION.md`](GENERIC_DEVICE_INTERACTION.md).

Task 101C3 adds mixed legacy-source/generic-effect processing, acknowledged
generic history and stable automation/modulation destination resolution.
Task 101D registers the four production native effects as common source
factories and adds stable track/group/aux/master routing identities. See
[`NATIVE_EFFECT_MIGRATION.md`](NATIVE_EFFECT_MIGRATION.md).
Task 101E adds compatible exclusive runtime ownership transfer and registers
the production subtractive synth as a functional factory. See
[`DEVICE_RUNTIME_TRANSFER.md`](DEVICE_RUNTIME_TRANSFER.md) and
[`NATIVE_SYNTH_MIGRATION.md`](NATIVE_SYNTH_MIGRATION.md).
Task 101C2 persists the authored generic graph in project format 6 and admits
structural edits through acknowledged prepared transactions. Runtime resources
remain separate from authored configuration. Native-effect compatibility
migration and independent synth migration are implemented; shared/per-voice
synth compatibility remains explicit. Task 101F registers `sample.main` through
a host-rendered lifecycle adapter and adds bounded immutable asset access while
retaining the proven shared sampler voice/version authority.

Status: Task 100 design specification with Tasks 101A/101B foundations
implemented. Stable registry metadata, coordinated prepared publication, an
internal source factory, prepared graph lifecycle, bounded block/event boundary,
and versioned state envelope now exist. Generic proof devices and migrated
native effects/synth traverse ordinary engine audio. Eligible sampler tracks
now participate in the graph through the host-rendered adapter. This is not a
public ABI. The original status sentence predates completed 105C-R1–105F CLAP
integration: explicitly trusted CLAP descriptors now use this graph and its
generic parameter/state boundary, while VST3 and native plugin GUI support
remain future work.

## Current source inventory

The current engine has useful boundaries, but not yet one device model.
`Instrument` is a C++ virtual note/audio interface; the engine owns a fixed
array of `SubtractiveSynth` instances while sample playback remains an
engine-native voice path backed by immutable `Sample` versions. `AudioProcessor`
and `Effect` are separate interfaces. `NativeEffectRack` dispatches the fixed
`EffectProcessorType` enum (gain, stereo delay, low-pass and saturation), with
32 instances, four effects per chain and four stored parameters per instance.

Tracks persist `instrument_id` plus an instance ID. Effects persist enum types
and numeric parameter IDs. Application `ParameterDescriptor`, effect
descriptors, modulation destinations, locks, automation, macros, presets and
controller discovery already provide much of the metadata needed by a common
model, but currently translate through device-specific tables. The fixed
capacities are intentional real-time admission limits; enum dispatch and the
four-parameter representation are unnecessary extensibility restrictions.

## Host-facing model

The initial signal path is bounded and deliberately simple:

`track note/events -> one instrument or source -> ordered audio effects ->
mixer/group/aux/master`.

External MIDI is a note-event sink/source device category and external audio is
an audio source or routed effect endpoint. Future note processors may sit
between track events and an instrument, but Task 101 must not create a second
sequencer, scheduler or arbitrary graph. Existing mixer routing remains the
audio graph authority.

Device categories are `instrument`, `audio-effect`, `audio-source`,
`note-endpoint`, and reserved `note-processor`. Capability flags, not category
alone, declare audio ports, event types, parameters, latency, tail, assets and
state support.

## Registry and stable identities

A control-thread `DeviceRegistry` now provides deterministic explicit
registration, bounded revisioned inventory snapshots, compatibility aliases
and a provisional factory-boundary classification. Each entry contains:

- stable reverse-DNS-style device type ID;
- display metadata, vendor, category and capabilities;
- implementation version and versioned state format;
- architecture/backend (`native`, future `clap`, future `vst3`);
- port and parameter descriptors;
- factory plus state migration callbacks.

Identity domains remain distinct:

- device type ID identifies an implementation family;
- project-scoped device instance ID identifies one allocation;
- stable parameter ID identifies automation/modulation/lock/controller targets;
- asset ID identifies immutable project sample or resource ownership;
- routing ID identifies project-local connections;
- implementation and state-format versions describe compatibility, not identity.

Collection order, mutable names and enum ordinals are never persistent
identity. Existing stable IDs require migration aliases so old projects retain
audible behaviour.

## Lifecycle and real-time boundary

Lifecycle is: discover/register on the control thread; instantiate; validate
and allocate resources; prepare for 48 kHz and declared maximum block/ports;
activate; process bounded blocks/events; reset; deactivate; capture/restore
state off-thread; retire; destroy off the audio thread.

The process call receives preallocated audio spans, a bounded event span and a
read-only transport view. It must not allocate, lock application state, discover
devices, load code, serialize, access files, log or destroy resources. Variable
block sizes up to the admitted maximum are required. Immutable prepared device
graphs use the existing publication/acknowledgement/retirement pattern; active
voices retain old sample/resource versions until non-audio reclamation.

Task 101B realizes this provisionally as `DeviceProcessor`,
`PreparedDeviceGraph`, `DeviceProcessContext`, and `DeviceEvent`. A graph is
bounded to one source/instrument followed by ordered stereo effects, sixteen
instances, and 256 staged events. Four graph slots are admitted through the
coordinated transaction. These are explicit runtime admission bounds, not a
frozen SDK ABI.

Third-party code cannot be assumed to honor native real-time guarantees.
Adapters must report risk and may require process isolation in a later task;
Task 101 only defines the host boundary.

## Parameters and events

The common descriptor supports stable ID, name/short label, unit, default and
range; continuous, discrete, boolean and enumerated kinds; linear, logarithmic
or explicitly named mapping; display formatting; automation, modulation and
per-note modulation capabilities; groups; preferred eight-encoder pages; and
optional visualization metadata. Descriptor inventories are bounded at device
admission, but are not hardcoded to four parameters.

Ordinary devices receive a bounded block-event representation carrying
sample-offset note-on/off with stable ownership, automation, modulation,
transport information and supported expression. Unsupported event kinds are
filtered by capability with diagnostics. Scheduler events are translated once;
the device layer is not another musical clock or sequencer.

Parameter values used by audio are immutable prepared blocks or bounded
commands. Stable parameter IDs survive project serialization and are resolved
to runtime indices during preparation. Locks, automation, modulation, macros,
scenes, controller assignments and feedback all use the same descriptors.

## State, presets and assets

Each project instance stores type/instance identity, implementation/state
versions, validated host-visible parameters, port/routing configuration,
referenced asset IDs and a bounded versioned opaque state blob where needed.
Presets use the same state contract without owning project routing. Migration is
explicit and deterministic.

Missing devices produce placeholders that preserve identity, descriptors known
to the project, routing and opaque state. Missing instruments are silent;
missing effects bypass while preserving latency metadata where possible. A
malformed device fails locally and must not make the project unreadable.
Referenced samples remain immutable versioned assets owned by the project/sample
service, never raw pointers in serialized device state.

## Generic UI and controller interaction

Every admitted device has a usable generic interface generated from descriptors:
browser selection, instrument replacement, effect insertion/removal/reordering,
eight-encoder pages, formatted values, contextual actions, automation,
modulation, locks, macro assignment and RGB feedback. Inventory changes
invalidate discovery caches by revision. Partial final pages and stable focus
follow the existing contextual resolver.

The Sound and FX Slint pages and Reference Controller consume the same copied
descriptor snapshot. No firmware or core Slint edit is required for ordinary
new parameters. Optional native panels/visualizations are extensions; they may
not be prerequisites for basic operation. Both 1920x1200 and 1024x600 remain
mandatory generic-layout targets.

## External adapters

CLAP is the first proposed external adapter because its event/parameter/state
model maps cleanly to this host boundary. VST3 follows through the same model.
Adapters must cover Linux-native x86_64/AArch64 binary compatibility, scanning
outside the real-time process, parameter and port discovery, note/automation
events, state blobs, latency/tail reporting and audio-port negotiation.

Scanning needs a cache plus crash/time-out quarantine. Processing failures need
bounded bypass/silence recovery. Desktop plug-in editors are optional and may
not work under direct LinuxKMS; the generic Slint interface is normative for the
appliance. Arbitrary third-party compatibility or real-time safety is not
promised. Plugin discovery and dynamic loading never occur on the audio thread.

## Native migration gates

1. Introduce registry/descriptor/state types with adapters around current code;
   no audible change and old project fixtures remain byte/behaviour compatible.
2. Migrate gain, low-pass, saturation and stereo delay one by one. Each gate
   requires descriptor equivalence, preset/state round-trip, exact parameter
   automation/modulation, chain ordering and PCM comparison.
3. Adapt the subtractive synth while retaining instance polyphony, stable note
   ownership, voice modulation, panic and deterministic PCM/MIDI tests.
4. Adapt the sampler last because it additionally owns immutable samples,
   slices, choke/playback modes, analysis/editing/recording handoff and version
   retirement. Those richer services remain application authorities referenced
   by the device; they are not reduced to an opaque plug-in blob.
5. Retire legacy/global processor paths only after project migration, controller
   discovery, presets, automation, locks, macros and both frontends pass.

No working DSP algorithm is rewritten merely to adopt the interface.

## Shared granular family (future)

A future source-level SDK consumer should provide a common bounded granular
kernel: deterministic grain scheduler, fixed grain/voice pools, interpolation,
windowing, seeded tests and prepared source views. Device wrappers separately
own polyphonic sample-instrument semantics, insert-effect input history, and a
rolling live buffer. Allocation, source capture and retirement remain outside
the callback. Task 100 does not implement this kernel.

Other candidates include drum, FM and wavetable synthesizers; resonator;
distortion/waveshaping; dub/tape delay; reverb; dynamics; degradation; and
spectral devices. They are evaluation candidates, not delivery commitments.

A dedicated drone synthesizer is a high-priority Task 104 candidate rather
than a subtractive-synth preset. Candidate capabilities include interacting
oscillators, FM/phase modulation, wavefolding, beating, resonators/feedback,
slow internal modulation, noise textures, stereo movement and macro morphing.
Continuous-generation devices require explicit activation plus defined
transport independence, mute/solo, PANIC and bounded-feedback semantics.
