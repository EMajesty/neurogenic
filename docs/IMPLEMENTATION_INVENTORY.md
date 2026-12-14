# Neurogenic implementation inventory

The owner-approved Task 110A design baseline is indexed at
[`design/README.md`](design/README.md). It must not be used to promote the
statuses below: this inventory remains the source of implementation evidence.

## Scope and evidence

This is the 109A update of the 107B audit. It adds the 108A browser, 108B
granular presentation and 108C drum presentation evidence while retaining the source-based inventory and
its explicit acceptance boundaries.
Source and current `neurogenic-control` specifications take precedence over
older plans. “Tested” means deterministic host/fixture evidence exists; it does
not mean physical hardware or subjective listening acceptance.

| Label | Meaning |
|---|---|
| IMPLEMENTED AND TESTED | The relevant host path and deterministic tests exist. |
| IMPLEMENTED BUT PARTIALLY TESTED | The implementation is real, but integration, failure, or acceptance coverage is incomplete. |
| PARTIAL IMPLEMENTATION | Important pieces exist but the normal user workflow is incomplete. |
| PLANNED ONLY | Described by architecture/roadmap, with no production path. |
| NOT IMPLEMENTED | No supported implementation was found. |
| OWNER ACCEPTANCE REQUIRED | Host evidence cannot replace physical or subjective acceptance. |

## Registered native devices

Registration is in `src/device/registry.cpp::register_builtin_devices`; factory
contracts are in `include/neurogenic/device/lifecycle.hpp`. Descriptors use
stable identity-owned parameter IDs, bounded preparation and the generic
automation/modulation/lock model unless noted otherwise.

| Device and identity | DSP and limits | Application, persistence and evidence | Status and limits |
|---|---|---|---|
| Sample instrument, `sample.instrument.v1` (legacy `sample.main`) | Host-rendered sampler adapter; immutable samples, pitch/gain/start/end, slices and playback modes through `SampleManager`, `SliceProject` and `src/audio/slicing.cpp`. | Sample references, boundaries and slices serialize; sampler/sample/live-capture/scenario tests use deterministic WAV fixtures. | IMPLEMENTED BUT PARTIALLY TESTED. Rich authoring is outside the four-parameter generic descriptor; recording/resampling and complete error UX need broader end-to-end coverage. |
| Subtractive instrument, `synth.subtractive.v1` (legacy `native.subtractive.v1`) | Fixed native voices with waveform, ADSR, filter, pulse width, velocity, gain and pitch. | `native_subtractive_synth_device_factory`, subtractive/workflow/project tests, legacy and generic presentation. | IMPLEMENTED AND TESTED for host workflows. Factory-preset packaging and physical acceptance remain incomplete. |
| Granular instrument, `synth.granular.v1` | Dual-cloud engine (`src/dsp/granular.cpp`, `granular_history.cpp`), prepared Cloud A/B assets, bounded grain scheduling and 67 production descriptors. | Generic Sound Sources assigns independent sample or retained assets; 108B SOUND presentation shows independent source identity/readiness, actual bounded waveform peaks for loaded immutable samples, source position/scan values, selected cloud and active descriptor bank. | IMPLEMENTED BUT PARTIALLY TESTED. The engine has no published grain-activity telemetry, so the presentation labels that limitation; arbitrary historical retained-version catalogues and physical/subjective acceptance remain open. |
| Drone, `synth.drone.v1` | Eight pitched voices plus one continuous voice; oscillator interaction, fold/feedback and voice-local moving resonators; 40 stable parameters. | `src/device/drone.cpp`, `tests/drone_tests.cpp`, generic preset capture/application, eight generated directions from `tools/generate-drone-presets.py`, 107A offline analysis. | IMPLEMENTED BUT PARTIALLY TESTED. Deterministic DSP and generic preset round trips are covered; subjective sound acceptance remains open. |
| Drums, `synth.drums.v1` | Sixteen stable slots, eight engines, deterministic noise/chokes and fixed 32-voice pool; 224 parameters. | `src/device/drums.cpp`, `tests/drum_tests.cpp`, performance-slot metadata and project serialization. 108C SOUND presentation exposes all slots, engine/mute/choke state, selected-slot banking and filters editing to the selected slot's stable destinations. | IMPLEMENTED BUT PARTIALLY TESTED. Core DSP and host presentation are covered; installed kit/preset workflow, visual acceptance and general multi-output routing remain limited. |
| Gain, `native.gain.v1` | Bounded stereo gain with wet control. | `native_gain_device_factory`, effect/lifecycle tests and generic FX page. | IMPLEMENTED AND TESTED. |
| Stereo delay, `native.stereo-delay.v1` | Bounded stereo delay with time, feedback, mix, wet and tail semantics. | `native_delay_device_factory`, effect/lifecycle tests and project graph persistence. | IMPLEMENTED AND TESTED. |
| Low-pass, `native.low-pass.v1` | Cutoff/resonance/wet filter processor. | `native_low_pass_device_factory`, generic routing and deterministic effect tests. | IMPLEMENTED AND TESTED. |
| Saturation, `native.saturation.v1` | Drive/mix/wet nonlinear processor. | `native_saturation_device_factory`, generic routing and deterministic effect tests. | IMPLEMENTED AND TESTED. |
| Granular effect, `fx.granular.v1` | Stereo live-history dual-cloud processor with freeze/history/grain/cloud/feedback/tone controls and 54 descriptors. | `native_granular_effect_device_factory`, granular-effect/history/lifecycle tests and generic FX routing. | IMPLEMENTED BUT PARTIALLY TESTED. Bounded history and DSP are covered; capture-to-effect application and physical acceptance are not. |

`DeviceParameterService` and `src/application/control.cpp` provide generic
parameter banking, normalized/plain values, automation, modulation and locks.
That does not mean every device has a dedicated page or a complete factory
preset browser. `SoundPreset` gained a generic `device.ngd` sidecar in 107A,
but application capture/apply paths still contain legacy
subtractive/sample-specific branches.

## Groovebox and integration inventory

| Capability | Evidence and actual boundary | Classification |
|---|---|---|
| Pattern sequencing and note editing | Timeline model/edit services, integer musical ticks, step selection/toggle/erase, note properties, clipboard/history; workflow and 106B tests. | IMPLEMENTED AND TESTED |
| Arrangement, clips and follow actions | Timeline arrangement recording, chains, clips, loop/follow/record actions and arrangement tests. | IMPLEMENTED BUT PARTIALLY TESTED |
| Sampling, slicing and non-destructive playback | `SliceProject`, immutable sample publication, waveform/slice editing and sampler workflow tests. | IMPLEMENTED BUT PARTIALLY TESTED |
| Recording, looping, overdub and resampling | `RecordingService`, `RecordingWorkflowCoordinator`, `LiveLoopService`, audio clips and arrangement recording provide external/physical-input, track, group, aux, master and external-FX taps. The 107D application workflow records, publishes, slices, sequences, exports, saves and reopens a sample while preserving immutable versions. Live event recording remains bounded to one destination and has no aftertouch/automation-CC capture. | IMPLEMENTED BUT PARTIALLY TESTED; physical input and subjective acceptance remain owner gates. |
| Audio I/O and external effects loop | Narrow backend adapters, device selection, external route/configuration and null backend exist; physical backend/loop acceptance is unrun. | IMPLEMENTED BUT PARTIALLY TESTED / OWNER ACCEPTANCE REQUIRED |
| Mixer, groups, aux and sends | Track/group/aux/master identities, fixed bounded routing and effects are implemented. Group feedback and group-to-external-device routing are intentionally absent (`docs/GROUP_BUSES.md`). | IMPLEMENTED BUT PARTIALLY TESTED |
| Modulation, automation and parameter locks | `src/dsp/modulation.*`, timeline automation, locks and semantic action routes use stable destinations. | IMPLEMENTED AND TESTED |
| Macros, scenes and XY | `PerformanceMacroService`, scene/morph services and PERF/XY/MACRO/SCENE actions; 106D deterministic coverage. | IMPLEMENTED BUT PARTIALLY TESTED |
| Performance banks and quantized launch | `PerformanceLauncher`, banks/slots/checkpoints, queue/play/stop state and 106D tests. | IMPLEMENTED BUT PARTIALLY TESTED |
| Browser, library and project management | Project migration, preset library, asset relinking, CLAP Setup discovery and generic native/CLAP preset capture/application exist. 108A adds BROWSE registry-backed device, instrument, effect and loaded-asset categories with display names, backend/trust/status, destination compatibility and semantic browser-open routing. 108B adds dedicated dual-cloud source presentation inside SOUND. | IMPLEMENTED BUT PARTIALLY TESTED; interactive display-size, physical-controller and installed-plugin acceptance remain owner gates. |
| CLAP | Scanner isolation, explicit trust, ordinary instrument/effect admission, stable parameters/events, state and missing-plugin preservation; 105C-R1–105F fixture workflows. | IMPLEMENTED BUT PARTIALLY TESTED; OWNER ACCEPTANCE REQUIRED for installed plugins |
| VST3 | Reserved architecture/backend only; no adapter or supported workflow. | PLANNED ONLY |
| Controller protocol and hardware integration | Semantic actions, protocol tests and current 58-button/9-encoder inventory; current hardware docs are authoritative. | IMPLEMENTED BUT PARTIALLY TESTED; OWNER ACCEPTANCE REQUIRED |
| Desktop controller emulation | `src/ui/slint_adapter.cpp` maps pages, contextual controls, 16 pads, navigation, DATA/parameter encoders, shift, transport and focus cleanup; `DESKTOP_CONTROLLER.md` and 106A tests. | IMPLEMENTED AND TESTED at host translation level; interactive acceptance required |
| Slint frontend and device presentation | Slint shell/pages, generic Sound/FX presentation and legacy dedicated views compile and have adapter tests. 108B adds granular-specific and 108C drum-specific SOUND presentations. 109A adds fixed eight-position destination/context strips, the two-column/four-row parameter matrix, contextual page metadata and shared modal presentation without new pages or control authorities. | IMPLEMENTED BUT PARTIALLY TESTED; visual and physical acceptance remain owner gates |
| Export and offline rendering | WAV writer, scenario/offline renderers and numerical checks exist; they are validation tools, not subjective audio proof. | IMPLEMENTED AND TESTED for deterministic host rendering |

## Evidence index

Core registry/lifecycle: `include/neurogenic/device/{registry,lifecycle}.hpp`,
`src/device/{registry,lifecycle}.cpp`, `tests/device_registry_tests.cpp`,
`tests/device_lifecycle_tests.cpp`, `tests/prepared_transaction_tests.cpp`.
Generic control: `include/neurogenic/application/device_parameters.hpp`,
`src/application/control.cpp`, `tests/device_parameter_tests.cpp`.
Project/presets: `src/project/{project,preset}.cpp`, `tests/project_tests.cpp`,
`tests/preset_tests.cpp`. Workflow evidence is concentrated in
`tests/scenario_runner.cpp`, `tests/clap_workflow_tests.cpp`,
`tests/workflows_*`, recording/arrangement tests and
`TASK_105D_VALIDATION.md` through `TASK_107A_VALIDATION.md`.

Physical controller behavior, physical audio/MIDI and subjective listening are
not inferred from these tests: all remain OWNER ACCEPTANCE REQUIRED.
