# Device SDK API 0.1

Supported headers are `neurogenic/sdk/device.hpp`, `version.hpp` and
`validation.hpp`, plus their device-layer dependencies. Application,
AudioEngine, mixer, project, Slint and controller headers are internal.

- `sdk::Descriptor` and `sdk::Parameter` are authoritative registry types.
- `sdk::Processor` is the source lifecycle interface.
- `sdk::ProcessContext` carries audio, sample-offset events and transport.
- `sdk::InstanceState` is NDS2 identity-owned authored state. Effective
  modulation, voices, tails and runtime pointers are not persistent.
- `sdk::PreparedAssets` retains immutable sample owners off the callback.
- `sdk::validate` applies host descriptor and admission validation.

Persistent IDs are separate from prepared numeric indices. Linear,
logarithmic, bipolar, integer, boolean and enumeration descriptors use host
mapping and formatting. Automation, locks and modulation become discoverable
when declared and implemented by timed parameter events.

Safe capture uses host-authored values. Processor-owned opaque state may only
be captured while quiescent or with acknowledged bounded transfer.

Continuous generators are proposed, not API 0.1. Their future capability needs
explicit activation, silent project load, mixer mute/solo, automation, reset
and PANIC without synthetic held notes.

The granular kernel accepts `granular::SourceView`, a non-owning prepared PCM
view. SDK processors retain the corresponding `PreparedAsset` owner for the
complete grain lifetime; the view is not an asset-discovery or filesystem API.

A future binary boundary should be a negotiated, sized C function table with
opaque handles, fixed-width fields, pointer/count spans, explicit allocators,
ownership and error codes. C++ virtual tables, STL and exceptions will not
cross it. Rust can bind that future C ABI; CLAP/VST3 remain host adapters.
