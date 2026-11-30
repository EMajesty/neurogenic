# Task 100 remaining backlog

| ID | Finding | Severity | Dependency / source | Proposed resolution and acceptance | Class |
|---|---|---:|---|---|---|
| T100-001 | **Resolved in Task 101A:** mixer, modulation and timeline preparation now has one bounded admission and acknowledged callback activation unit | Resolved | `AudioEngine::publish_prepared_transaction`; `neurogenic_prepared_transaction_tests`; `TASK_101A_VALIDATION.md` | Preserve the transaction boundary when Task 101B adds prepared device graphs; scheduled musical activation remains deliberately distinct | Software |
| T100-002 | **Partially addressed in Task 101C2:** generic graphs use stable identity-owned project persistence and fresh-engine PCM; production native effects retain enum/four-value legacy persistence | High | `EffectProcessorType`, `EffectInstanceConfiguration`, `NativeEffectRack`, `devices.ngd` | Migrate native effects in 101D with old-project and equivalent-PCM fixtures | Software, Task 101D blocker |
| T100-003 | **Partially addressed in Task 101B:** a prepared common lifecycle, block/event boundary and graph retirement path is proven by generic factory devices; sampler, synth and native effects remain legacy-owned | High | `DeviceProcessor`, `PreparedDeviceGraph`, engine synth/sample/effect paths | Migrate native effects (101D), synth (101E) and sampler/assets (101F) with equivalent PCM and no callback allocation/destruction | Software, Task 101 blocker |
| T100-004 | **Resolved for generic graphs in Task 101C2:** project format 6 preserves bounded opaque state and missing-device configuration; production-device migration remains under T100-002/003 | Resolved | `DeviceInstanceState`, `MissingDevice`, `devices.ngd`, device parameter/lifecycle tests | Preserve this behavior through native migrations | Software |
| T100-009 | **Substantially resolved in Task 101C3:** graph-resource Undo/Redo and stable generic automation/lock/macro destinations use acknowledged existing authorities; new audible Scene-specific evidence and seamless structural tail preservation remain | Medium | `ApplicationService::prepare_history_restore`, `device.<instance>.<parameter>` resolution, `TASK_101C3_VALIDATION.md` | Preserve this path through native migration; add Scene and tail-continuity gates per migrated device | Software, Task 101D quality gate |
| T100-005 | Simultaneous live erase and event recording is mutually exclusive | Medium | live erase/recording transaction ownership | One session edit-group ordering model or retain explicit rejection with musical acceptance | Software |
| T100-006 | Automation-lane timing transforms and triplet swing grids unavailable | Medium | timing model/prepared scheduler | Define semantics, preserve original timing and prove exact scheduler frames/history | Software |
| T100-007 | Physical controller/audio/MIDI/display/appliance workflows unverified | High | hardware availability | Execute published hardware procedures and retain logs/measurements; never infer from simulation | Physical hardware |
| T100-008 | External plugin risk/isolation policy unimplemented | Medium | unified device model first | CLAP scanner quarantine, bounded adapter, latency/state tests; VST3 only after CLAP evidence | Software, post-Task 102 |

Task 101A resolves T100-001 and establishes registry identity metadata. Task
101B hardens its lifetime contract and establishes the prepared lifecycle/state
foundation. T100-002 and T100-003 remain open until generic descriptors,
project persistence and existing native DSP migrations land. A public binary ABI,
granular DSP and plugin hosting remain out of scope until those gates pass.
