# Current assignments and conflicts

This document records observed assignments only. It is intentionally not an
approval of the final control-surface map.

## Verified current routes

| Control family | Current assignment source | Observed behavior |
|---|---|---|
| Page 1–8 | `reference_controller.cpp::reference_primary_destinations` | PERF, SEQ, SAMPL, SOUND, MIX, MOD, MACRO, BROWSE |
| Shift + Page 1–8 | `reference_secondary_destinations` | XY, SONG, SLICE, PRESET, FX, ROUTE, SCENE, SETUP; selection persists after release |
| F1–F8 | `resolve_controller_context` | page-specific arrays; fixed positions, unavailable actions are disabled |
| P1–P8 | `resolve_controller_context` + `DeviceParameterService` | eight copied parameter assignments; Shift marks fine adjustment of the same stable ID |
| DATA | `focus-data` profile binding | shared focus/data behavior; not an eighth contextual parameter bank |
| Navigation | `reference_controller_v2_profile` | focus previous/next, page previous/next under Shift, first/last, confirm/cancel/root |
| Edit | `reference_controller_v2_profile` | mute/solo/arm/track/page/erase/undo/copy/shift/select semantic family; exact page effects are contextual |
| Transport | `reference_controller_v2_profile` | click/tap/quant/record-mode/fill/repeat/loop/record/stop/play |
| Pads | `resolve_controller_pads` | performance launch, steps, patterns, sample/slice audition, device slots, notes, tracks, modulation, macros or scenes by page |
| Desktop | `docs/DESKTOP_CONTROLLER.md`, `SlintFrontendAdapter` | semantic equivalent routes; printable keys are reserved only outside text-entry overlays |

## Observed conflicts and duplicates

1. **F7/F8 are not uniform.** Default resolver arrays use pagination, but
   sample, slice, mixer, sound, preset, FX, macros, scenes, song, browser and
   setup supply page-specific actions. Sequencer uses step page and pattern
   navigation. This is a real conflict with the draft global pagination rule.
2. **There are competing page concepts.** Generic device descriptor pages,
   `navigation.page-next/previous`, step pages, bank navigation and the 109A
   contextual page metadata coexist. They must be reconciled by the owner, not
   silently collapsed.
3. **Dedicated controls duplicate context actions.** Navigation Enter/Back
   overlap F-button confirm/back in browser and setup; transport Play/Stop and
   edit Undo/Redo also appear in contextual arrays.
4. **Primary/secondary page reuse is ambiguous.** MOD/MACRO/FX/ROUTE/SCENE all
   route into `fx` service state and MIX/FX have separate owners, so page labels
   do not alone define focus or effect ownership.
5. **Current labels have historical drift.** 109A uses `SAMPL`, while older
   screenshots/docs use `SAMPLE` or `samples`; current source is authoritative.
6. **Action availability is argument-dependent.** The resolver deliberately
   disables actions such as effect create, macro assignment, preset capture and
   pattern select if required stable object arguments are absent.
7. **Shift has multiple meanings.** It selects alternate destinations, fine
   encoder adjustment, and in some resolver branches exposes undo/redo or
   step-selection actions. The final owner policy is unresolved.
8. **Physical and desktop bindings differ in presentation, not semantics.**
   Desktop F1–F8/QWERTY/arrow/punctuation bindings are host defaults; they do
   not establish new physical assignments. Text entry and focus-loss cleanup
   create additional desktop-only edge cases.
9. **Optional encoder pushes are unassigned.** They are hardware/protocol
   extension identities, not replacements for DATA or F-button actions.
10. **Some service actions have no current reachable control route.** Examples
    include complete project path workflows, some recording source changes,
    full clip/automation editing and argument-bearing device/macro operations.

## Evidence limits

Host adapter tests prove semantic routing and stable state copies. They do not
prove the manufactured harness, LED pixel association, encoder direction,
physical button feel, real audio/MIDI backend or subjective usability.
