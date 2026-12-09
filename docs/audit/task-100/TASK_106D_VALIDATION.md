# Task 106D validation

## Scope

This pass audits the existing live-performance services rather than adding a
new modulation authority. Performance banks and quantized launches are backed
by the existing timeline/session services; macros and scenes are backed by the
existing bounded modulation graph and callback command queue. The Slint FX
workflow now exposes scene rename, duplicate and morph stop, and cycles the
existing linear, exponential, logarithmic, S-curve and stepped mapping curves.

The current physical controller authority remains the current
`neurogenic-control` manifest: 16 pads, eight contextual encoders and DATA.
No physical layout or owner-authored asset was changed.

## Deterministic coverage

`neurogenic_modulation_authoring_tests` covers two destinations on one macro,
range and inversion behavior, invalid-range rollback, stable assignment IDs,
scene capture/recall, scene duplicate/rename/delete, scheduled scene morph and
history/persistence. Existing `neurogenic_performance_banks_tests`,
`neurogenic_performance_launching_tests` and
`neurogenic_performance_checkpoint_tests` cover bank lifecycle, pad/session
launch, quantization, return to arrangement, mute/solo and transactional
checkpoint restore. Existing rendering assertions cover native synthesis and
modulation output; no subjective audio claim is made here.

## Commands and results

```text
cmake --build build/105d-dev --parallel 4
cmake --build build/105e-slint --parallel 4
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 -R 'neurogenic_(modulation_authoring_tests|performance_banks_tests|performance_launching_tests|performance_checkpoint_tests|slint_adapter_tests)'
```

Results: core build **passed**, integrated Slint build **passed** (generated
Slint headers emit existing pedantic anonymous-struct warnings), focused
performance/modulation/adapter tests **5/5 passed**, and the serial full CTest
suite **75/75 passed** in 17.51 seconds. Physical controller,
interactive desktop and subjective listening acceptance: **NOT RUN**.

## Interactive walkthrough

1. Launch the development application with the latest documented development
   command and select an output in SETUP → Audio.
2. In PERF, create or select a bank, assign a pattern to a pad, choose launch
   quantization and start transport. Launch another pad while transport runs;
   use Return Arrangement to hand the track back.
3. In MIX/FX → Macros, create and name a macro, select compatible destinations,
   add assignments, then use Invert Range and Curve. Adjust the macro while
   transport is running.
4. Capture a scene, rename or duplicate it, then use Morph and Stop. Check the
   displayed scene and macro feedback.
5. Capture a PERF checkpoint, make temporary mute/solo and macro changes, and
   restore it. Save and reopen the project to verify authored banks, mappings
   and scenes remain present.

Known limitations remain those documented in `docs/PERFORMANCE_MACROS.md`:
scene capture stores macro values rather than arbitrary processor state,
assignment-specific smoothing metadata is persisted but destinations use their
existing smoothing, and physical/subjective acceptance requires the owner.
