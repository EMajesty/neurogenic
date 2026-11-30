# Unified device parameters

SDK descriptors use this validator, mapping, formatting and page resolver.
Descriptor capabilities automatically feed generic presentation and discovery.

Task 101C2 makes page identity independent of display labels through stable
`group_id`/`page_id` metadata. Discrete parameters move in declared integral
steps, and non-finite values are rejected at the application boundary. The same
quantizer is used by defaults, reset, normalization, direct setting, controller
adjustment and NDS2 restoration.

Task 101C introduces the host-facing parameter contract used by registered
devices. `DeviceParameterDescriptor` owns a stable namespaced identity, runtime
ordering, labels, unit, kind, range, default, step, linear or logarithmic
mapping, enumeration labels, capabilities, grouping and preferred page
metadata. Registration rejects duplicate identities, invalid logarithmic
domains, malformed enumerations and non-finite or out-of-range defaults.

Project/control state is identity-owned. `DeviceInstanceState::parameter_values`
stores `(DeviceParameterId, value)` pairs; preparation resolves these to bounded
numeric indices. Descriptor reordering therefore cannot redirect a persisted
value. NDS2 serializes identities and values. NDS1 positional state remains
readable and migrates deterministically in descriptor order; new parameters
receive defaults.

## Mapping and ownership

Normalization is `[0,1]`. Linear values interpolate in the declared domain;
logarithmic values interpolate in log space and require a positive domain.
Continuous authored values are clamped but are not destructively snapped to
the encoder adjustment increment. Integer, Boolean and enumeration values are
quantized. A symmetric bipolar
range maps zero to `0.5`.

The application owns authored base values. Automation, locks and modulation
are effective-value inputs delivered as bounded timed events. Modulation does
not overwrite the stored base. A visible base value is adopted only after
event-queue admission succeeds. Processors receive numeric indices only; the
callback performs no registry or string lookup.

`DeviceParameterService` provides selection, domain and normalized setting,
logarithmically correct adjustment, reset, capability-filtered automation and
modulation, and copied revisioned snapshots for all presentation clients.

## Pages and real-time limits

`resolve_device_parameter_pages()` uses descriptor group/page/order metadata
and deterministically paginates at eight controls. Partial pages are valid.
Clients use the same normalization for graphical controls and perceptual RGB
magnitude. Firmware remains responsible for calibration, gamma and electrical
limits.

The registry admits 512 parameters per device and a prepared block admits 256
device events. Mapping, formatting, discovery and serialization are
control-thread work. The callback performs bounded numeric dispatch without
allocation, locks, formatting or destruction.

## Stable musical destinations

Authored automation and event locks address generic parameters as
`device.<instance-id>.<stable-parameter-id>`. Timeline preparation resolves
that value to the active graph's bounded runtime index. Macro/modulation
compilation uses the same resolver and normalized descriptor mapping. Runtime
indices are never the sole persisted identity, descriptor reordering cannot
retarget an event, and deleting a referenced device is rejected until its
automation, locks and macro assignments are removed.

Base values remain application-owned. Automation, locks and modulation are
effective timed inputs and do not overwrite the authored base value.
