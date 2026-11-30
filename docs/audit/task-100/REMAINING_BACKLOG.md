# Task 100 remaining backlog

Task 102 packages the proven native contracts as SDK 0.1. A stable ABI still
needs a C boundary, allocator/ownership negotiation, crash isolation, evolving
ports/latency and independently versioned migration. The 32-device/256-event
ceilings require new evidence before workstation-scale or granular claims.

| ID | Finding | Severity | Dependency / source | Proposed resolution and acceptance | Class |
|---|---|---:|---|---|---|
| T100-001 | **Resolved in Task 101A:** mixer, modulation and timeline preparation now has one bounded admission and acknowledged callback activation unit | Resolved | `AudioEngine::publish_prepared_transaction`; `neurogenic_prepared_transaction_tests`; `TASK_101A_VALIDATION.md` | Preserve the transaction boundary when Task 101B adds prepared device graphs; scheduled musical activation remains deliberately distinct | Software |
| T100-002 | **Partially addressed through Task 101E:** native-effect migration is atomic; unambiguous effects and independently owned synth instances migrate to identity-owned state. Shared synth/effect instances, voice-scoped synth modulation, routing Scene snapshots and legacy presets retain compatibility decoding | High | `migrate_native_effects`, `migrate_native_synth`, `TASK_101E_VALIDATION.md` | Complete Scene/preset/shared-instance policy and sampler (101F) persistence migration | Software |
| T100-003 | **Partially addressed through Task 101F:** transfer plans are precomputed; delay/synth state survives live parameter changes and unrelated edits. The sampler has a registered host-rendered lifecycle plus immutable prepared asset contract; its shared voice pool and shared/per-voice synth paths remain compatibility-owned | High | `prepare_processor_transfers_from`, `DEVICE_RUNTIME_TRANSFER.md`, `NATIVE_SAMPLER_MIGRATION.md` | Resolve shared-instance and voice-local modulation ownership without changing musical behavior | Software, Task 102 compatibility backlog |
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
