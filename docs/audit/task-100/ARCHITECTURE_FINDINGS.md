# Task 100 architecture findings

## Authorities preserved

ApplicationService owns semantic coordination and copied state; TimelineService
owns validated mutation, immutable preparation and musical history; AudioEngine
owns bounded real-time execution; RecordingWorkflowCoordinator owns capture
lifecycle; ControllerSession/InputGestureArbiter own physical gestures. Project
replacement invalidates generations and transient ownership. No callback-side
allocation, application locks, discovery, filesystem, toolkit or protocol work
was introduced.

## Findings

- Stable IDs are established for tracks, patterns, events, effects, parameters,
  macros and controller controls, but device type identity still depends on
  native enums/tables in several paths.
- Immutable prepared timeline/sample/mixer/modulation publications are strong
  foundations. There is no atomic admission/acknowledgement unit spanning all
  domains; checkpoint restoration currently needs compensation.
- `Instrument`, `AudioProcessor`, `Effect`, `NativeEffectRack` and parameter
  descriptors are useful but parallel interfaces. Subtractive synth instances
  and sample voices are engine-specific; effects use `EffectProcessorType` and
  a four-parameter persistence shape.
- Fixed voice, effect, event, modulation and queue capacities are necessary
  real-time admission limits. Fixed device enums, four-effect/four-parameter
  assumptions and device-specific UI discovery are extensibility restrictions.
- Missing-device opaque-state preservation, versioned factories and generic
  port/event capability negotiation do not yet exist.

The source-grounded target and migration gates are specified in
`docs/DEVICE_ARCHITECTURE.md`; the contributor workflow is in
`docs/DEVICE_SDK_ROADMAP.md`.
