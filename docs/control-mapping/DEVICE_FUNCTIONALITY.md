# Device-specific functionality inventory

Stable device identities and parameter descriptors are authoritative in
`src/device/registry.cpp`, the device factories and generic device state. The
generic adjustment routes are `device.parameter-adjust.v1`,
`device.parameter-set.v1`, `device.parameter-reset.v1` and
`device.parameter-page-select.v1`; they must not be replaced by page-specific
IDs.

| Device | Identity/topology | Parameter and discrete operations | UI/controller/persistence evidence | Status |
|---|---|---|---|---|
| Sampler | `sample.instrument.v1`; immutable sample slots, regions/slices, pitch/gain/start/end, playback modes | ordinary sample parameters plus preview, slot select, trim/loop/slice/pad assignment | `src/device/registry.cpp::native_sampler_adapter_factory`, `src/device/lifecycle.cpp`, `sample_page.slint`, `controller_protocol.cpp` sample/slice banks, project/sample tests | Implemented; some legacy/generic presentation boundaries remain |
| Subtractive | `synth.subtractive.v1`; fixed native voices, waveform, ADSR, filter, pulse width | stable `synth.*` descriptors; reset, preset and modulation operations | `src/instrument/subtractive_synth.cpp`, `src/device/lifecycle.cpp::native_subtractive_synth_device_factory`, generic Sound page, device parameter tests | Implemented and tested; factory-library coverage partial |
| Granular | `synth.granular.v1`; dual immutable Cloud A/B assets, bounded grains, 67 descriptors | cloud asset assignment/clear, source position/scan, density/size/pitch/variation/window/filter/stereo controls | `src/dsp/granular.cpp`, `src/device/registry.cpp`, `sound_page.slint`, 108B presentation, granular workflow tests | Implemented; no actual grain-activity telemetry |
| Drone | `synth.drone.v1`; eight pitched plus continuous voice, nonlinear oscillator/resonator/motion path | stable 40-parameter descriptor set, preset capture/apply, transport/mute/solo/PANIC | `src/device/lifecycle.cpp::native_drone_synth_device_factory`, `src/device/registry.cpp`, `tests/drone_tests.cpp`, 107A presets | Implemented; subjective listening open |
| Drums | `synth.drums.v1`; 16 slots, 8 engines, 32-voice pool, choke groups, 224 stable destinations | select slot, engine/tuning/envelope/timbre/transient/gain/pan/choke parameters; pad audition | `src/device/lifecycle.cpp::native_drum_synth_device_factory`, `src/device/registry.cpp`, `sound_page.slint`, `tests/drum_tests.cpp`, 108C presentation | Implemented; kit-library/physical acceptance partial |
| Gain | `native.gain.v1`; bounded stereo gain | gain/wet parameters, generic FX bypass | native factory and lifecycle/effect tests | Implemented and tested |
| Stereo delay | `native.stereo-delay.v1`; bounded delay/tail | time/feedback/mix/wet, generic reorder/bypass | native factory and routing tests | Implemented and tested |
| Low-pass | `native.low-pass.v1`; cutoff/resonance/wet filter | parameter adjustment, bypass, routing | native factory and effect tests | Implemented and tested |
| Saturation | `native.saturation.v1`; bounded nonlinear drive/mix/wet | parameter adjustment, bypass, routing | native factory and effect tests | Implemented and tested |
| Granular effect | `fx.granular.v1`; live-history bounded dual-cloud processor | history/freeze/grain/cloud/feedback/tone parameters, capture/history operations | `src/dsp/granular_history.cpp`, `src/device/lifecycle.cpp::native_granular_effect_device_factory`, history/lifecycle tests | Implemented; broader workflow partial |
| Trusted CLAP | discovered stable external identity; instrument/effect admission and generic descriptors | stable parameter IDs, state capture/apply, authorization and missing identity preservation | `src/device/clap.cpp`, CLAP workflow tests, Setup/browser | Implemented; installed plugin acceptance owner-gated |

Application actions requiring contextual buttons rather than ordinary encoder
adjustment include `device.asset-assign.v1`, `device.performance-slot-*`,
`device.effect-insert.v1`, effect reorder/bypass, preset capture/apply, sample
preview/slicing and drum-slot/cloud selection. `resolve_controller_context`
is the current assignment authority for these page actions; it intentionally
does not imply a final owner mapping.

## Parameter-bank evidence

`src/application/controller_protocol.cpp::resolve_controller_context` maps
legacy banks such as `sample`, `slice`, `sound`, `mixer` and `fx`, while generic
device pages use `DeviceParameterService` page descriptors. The 109A shared P1–P8
matrix displays those copied assignments. `DeviceParameterService` owns stable
IDs, formatting, normalized values and read-only state; the UI is not allowed
to invent a parallel parameter list.
