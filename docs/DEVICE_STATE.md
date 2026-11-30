# Versioned device state foundations

SDK 0.1 uses NDS2 identity-owned values and the existing migration callback.
It does not define another preset or project format.

Project format 6 adds bounded `devices.ngd` graph configuration using the NDS2
identity-owned state envelope. Missing implementations preserve configuration
and opaque state; instruments are silent and effects bypass until the exact
stable type becomes available. Runtime pointers, voices and graph slots are
never serialized.

Task 101C adds NDS2 identity-owned parameter values. NDS1 positional fixtures
remain readable and migrate against validated descriptor order.

`DeviceInstanceState` is the bounded value-owned foundation for project device
state. It contains stable type and instance IDs, implementation and state-format
versions, validated ports, host-visible parameter values, asset references,
bypass state, and optional opaque bytes. It never contains pointers, runtime
handles, voices, callback addresses, or controller ownership.

Current bounds are 512 parameter values, 32 asset references, 64 KiB opaque
state, two input channels, and two output channels. Type identity is bounded to
255 bytes. Invalid floating-point values, zero instance/state-format IDs,
invalid ports, malformed boolean values, truncation, trailing bytes, and
capacity overflow are rejected locally.

The binary fixture envelope is deterministic little-endian and begins with
`NDS1` (`0x3153444e` as a little-endian integer), followed by length-prefixed
type identity, instance ID, semantic implementation version, state-format
version, IEEE-754 parameter bits, asset IDs, opaque state, ports, and bypass.
Deserialization builds a candidate and adopts it only after complete validation.
Known implementations must match their registered state-format version or
provide an explicit deterministic migration callback. The proof devices migrate
their format-1 fixture to format 2 and reject unrelated versions; missing
implementations preserve their opaque version unchanged for later recovery.

This envelope validates runtime round-trip, project-format-6 generic graph
persistence and placeholder recovery; it is not a frozen public ABI. Task 101D
`devices.ngd` version 2 adds stable routing scope/identity while retaining
version-1 decoding. Unambiguous old effect chains migrate to identity-owned
state; ambiguous shared-instance chains remain on the compatibility rack.
Task 101C3 history stores the same value-owned configuration and never runtime
pointers. Task 101E adds conservative identity-owned synth migration while
retaining shared/per-voice compatibility configurations. Task 101F adds stable
sampler instance and asset references for eligible projects; shared sampler
voices and retained synth paths keep T100-002/T100-003 partially open.
