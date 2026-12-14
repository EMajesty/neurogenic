# Workspace functionality inventory

The owner-approved future workspace allocation is recorded in
[`../design/WORKSPACE_ARCHITECTURE.md`](../design/WORKSPACE_ARCHITECTURE.md).
The inventory below remains observed implementation evidence, including
historical destinations that the new baseline consolidates or retires.

The sixteen destinations are the two arrays returned by
`reference_primary_destinations()` and `reference_secondary_destinations()` in
`src/application/reference_controller.cpp`. A secondary destination reuses the
underlying service/page where the source says so; it is not evidence of a new
top-level subsystem.

| Destination | Current page/context | Implemented user-facing functions | Contextual/page evidence | Known boundary |
|---|---|---|---|---|
| PERF | `performance` / `root` | launch/stop/retrigger slots, bank select/create/rename/duplicate/delete, pad/action/parameter assignment, quantization, mute/solo, checkpoints, live loops, note repeat/fill | `performance_page.slint`; performance resolver/pad banks | assignment editor and some live-loop arguments are conditional |
| XY | `performance` / `xy` | XY assignments and live axis adjustment where configured; performance state feedback | `reference_controller.cpp` secondary route; modulation/performance services | exact physical/global mapping unresolved |
| SEQ | `sequencer` / `steps` | track/pattern selection, step toggle/select/erase, note pitch/velocity/duration/probability/condition/ratchet/timing, parameter locks, page/follow, undo/redo, resolution and timing | `sequencer_page.slint`; `step.*`, `pattern.*`, `track.*` actions | several advanced edits require selection arguments |
| SONG | `sequencer` / `arrangement` | arrangement mode, clip create/delete/duplicate/update, loop/range/seek, pattern/audio clips, record start/stop/commit/discard, automation edits | `sequencer_page.slint` arrangement branch; `arrangement.*` registry | full clip editing is service-rich and context exposure is incomplete |
| SAMPL | `sample` / `sample` | slot selection, browser, audition, waveform/zoom, sample analysis/processing, region trim/loop/fades, recording capture status | `sample_page.slint`; sample resolver bank | capture source/destination and some editing actions are not all on F1–F8 |
| SLICE | `sample` / `slice` | slice preview/stop/create/delete/equal divisions/transient detect, slice select, pad assign | slice resolver bank and sample page callbacks | automatic detection quality and all pad assignment states need owner acceptance |
| SOUND | `sound` / `instrument` | instrument/device selection, generic parameter pages, performance slots, asset assignment, modulation assignments, preset capture/apply, granular cloud selection, drum-slot selection | `sound_page.slint`, generic device services, 108B/108C views | legacy device banks and generic descriptor pages coexist |
| PRESET | `sound` / `presets` | query/filter, capture, apply, inspect, rename, delete, previous/next | resolver `presets` branch; `preset.*` actions | browser/library metadata and missing-resource UI remain partial |
| MIX | `mixer` / `tracks` | channel/group selection, gain/pan/mute/solo, aux sends, group/master levels, external FX selection | `mixer_page.slint`; mixer actions | some AUX/MASTER/ROUTING contextual positions are disabled |
| FX | `fx` / `chain` | effect add/remove/move/bypass, parameter selection/adjustment, effect presets/inspect | `fx_page.slint`, `effect.*` actions | argument-bearing actions are disabled until selection provides IDs |
| MOD | `fx` / `modulation` | source create/configure/reset, modulator select/create/delete/duplicate/enable, parameter edits and graph queries | `fx_page.slint` modulation branch; `modulation.*`/`modulator.*` | not every source configuration has a complete contextual route |
| ROUTE | `fx` / `routes` | route select/create/delete, depth up/down, enable, source/destination selection | `fx_page.slint`; modulation route resolver | route ownership versus generic device pages needs mapping decision |
| MACRO | `fx` / `macros` | macro create/delete/rename/select/value set/adjust, assignment set/update/delete, range/inversion/response data where supported | `fx_page.slint` macro branch; `macro.*` actions | assignment proposal arguments can leave buttons unavailable |
| SCENE | `fx` / `scenes` | scene capture/recall/update/duplicate/rename/delete/select, morph stop | `fx_page.slint` scene branch; scene resolver arguments | discrete/continuous precedence is service-defined but mapping not final |
| BROWSE | `browser` / `root` | category/location navigation, device/preset/asset/project selection, filter/sort, activate/open/confirm, missing-asset relink | `browser_page.slint`, 108A browser adapter and `device.browser-open.v1` | filesystem/text-entry interaction and unavailable states need owner walk-through |
| SETUP | `setup` / `audio` | audio/MIDI/controller/profile/storage/display/system/diagnostics subviews, output/input selection, CLAP scan/authorize, mapping learn/apply | `setup_page.slint`; setup state/actions | physical devices and real backend acceptance unrun |

## Shared interaction model

All workspaces are hosted by the 109A Slint shell with fixed top destination,
bottom F1–F8 and P1–P8 regions. The shell model is in
`src/ui/slint_frontend.cpp`/`ui/slint/performance.slint`; values and mutations
remain in application services. `controller_protocol.cpp` returns 16 controls:
eight parameter/action slots followed by eight contextual action slots. The
current resolver is conditional and is therefore evidence of current behavior,
not a final worksheet assignment.

## Functions in services but not uniformly exposed

Recording sources, full arrangement automation, mixer group/aux configuration,
CLAP scan authorization, project file operations, generic asset assignment,
macro assignment proposals and some device performance slots have registry and
service support but are not reachable with a complete argument set from every
workspace. These are called out in the worksheets rather than presented as
missing engine functionality.
