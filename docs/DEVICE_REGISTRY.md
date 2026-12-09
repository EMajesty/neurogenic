# Device registry foundations

The production `synth.granular.v1` descriptor exposes two stable prepared-asset
requirements (`cloud-a-source` and `cloud-b-source`) and 69 identity-owned
parameters. The original stereo-width identities remain source-image controls;
the appended pan-variation and scale selectors are independent controls, so old
projects retain their meaning and positional compatibility.

Task 101C extends entries with the descriptors in
[`DEVICE_PARAMETERS.md`](DEVICE_PARAMETERS.md). Parameter identity is stable;
vector order is only the prepared runtime-index mapping.

Task 101A implemented a deterministic control-thread `DeviceRegistry`. Task
101B adds a provisional internal source factory for prepared native devices.
It remains neither a public ABI nor a dynamic loader.

## Current status (107B reconciliation)

The CLAP wording in the original design is historical. 105C-R1 through 105F
now register and admit explicitly trusted CLAP instrument/effect descriptors
through the ordinary bounded graph, with generic parameters, state persistence
and fixture-level application coverage. The scanner still does not install or
authorize plugins, and VST3 remains reserved. See
[`IMPLEMENTATION_INVENTORY.md`](IMPLEMENTATION_INVENTORY.md) and
[`DEVELOPMENT_GAPS.md`](DEVELOPMENT_GAPS.md) for the current audit.

## Identity domains

Distinct C++ types represent device type, project-local instance, stable
parameter, asset, and routing identities. Implementation version and state
format version are separate value types. Device type IDs are stable namespaced
strings; neither enum ordinal, display name, nor registration order is an
identity. Existing persisted IDs remain canonical where possible, and explicit
aliases resolve earlier compatibility names.

The initial categories are instrument, audio effect, audio source and note
endpoint, with note processor reserved. Category and capabilities are separate.
Backends are native, with VST3 reserved. Task 105A added an opt-in CLAP scanner
and isolated prepared adapter; later 105C-R1–105F work registers external
descriptors in the ordinary graph. No loadable plugin ABI is frozen and
authorization remains explicit.

## Descriptors and bounds

A descriptor contains stable type ID, presentation metadata, category,
backend, implementation/state versions, audio/note ports, capabilities,
parameter identity inventory, asset requirements, state support, latency/tail
declarations and a provisional factory boundary. Bounds are 128 device types,
256 aliases, 512 parameter identities per device and 32 asset-requirement
entries. Invalid descriptors, duplicate types, alias collisions and over-limit
registration are rejected without changing inventory. Snapshots are copied,
revisioned and sorted by stable type ID.

Registration is explicit and control-thread-only, avoiding static initialization
order and callback discovery. The provisional factory value distinguishes
descriptor-only synthetic entries, adapters over current processing, and a
source factory whose callback must be present consistently with the descriptor.
Factories return independently owned `DeviceProcessor` instances and run only
during graph preparation. A descriptor may expose an explicit state-format
migration callback; preparation requires the candidate to reach the registered
version and pass validation again. The production inventory includes the
functional `synth.granular.v1` dual-cloud prepared-asset factory; the Task 103
granular reference remains a separate SDK development fixture. No C++
shared-library ABI is frozen.

Granular implementation 1.1 preserves the original 50 descriptor indices and
appends 17 stable identities for decay/sustain/velocity, per-cloud seeds and
variation, pitch modes and host-tempo scheduling. Its NDS2 state remains
identity-owned, so older projects receive descriptor defaults without ordinal
remapping.

## Native inventory

The built-in entry point registers sample instrument (`sample.main`),
subtractive synthesizer (`synth.subtractive.v1`), dual-cloud granular
synthesizer (`synth.granular.v1`), gain, stereo delay, low-pass
filter and saturation using their existing persisted IDs and existing effect
parameter inventories. Task 101D promotes the four effects to functional source
factories while preserving their canonical IDs. External MIDI/audio routes
are not registered as generic device instances in 101A: their current routing
authorities do not yet satisfy the instance lifecycle contract.

Task 101B proves prepared instance lifecycle and graph ownership with internal
deterministic instrument/effect fixtures while preserving these IDs. The
sampler and subtractive synth remain legacy adapters. A migrated effect chain
is removed from the compatibility rack and is not processed through both paths.
Task 101C completes common parameter descriptors and the
generic UI/controller interface. The legacy enum/four-value decoder remains for
ambiguous shared chains, routing Scenes and old presets.

Descriptors may additionally expose up to 32 semantic performance slots. Each
slot carries stable slot, parameter-context and parameter-prefix metadata. This
is presentation and input-routing metadata, not a physical controller layout or
a new scheduling authority.
`fx.granular.v1` is the production stereo live-history granular effect. Its
source factory exposes 54 common descriptors, two shared-budget clouds, zero
fixed latency and a nonzero tail. It uses no legacy effect enum or dispatch.

`synth.drone.v1` is the production native drone/texture instrument. Its source
factory exposes 40 identity-owned descriptors, a fixed eight-note pitched pool
plus an independent continuous voice, and no assets or legacy dispatch branch.

`synth.drums.v1` is the production native multi-engine percussion instrument.
Its source factory exposes 224 identity-owned descriptors across 16 stable
slots, a fixed 32-voice pool and eight synthesis engines. It has no asset
requirements, legacy instrument enum or device-specific scheduling branch.
Its sixteen semantic performance slots provide identity-stable Overview/Setup
contexts while preserving all 224 original parameter IDs.
