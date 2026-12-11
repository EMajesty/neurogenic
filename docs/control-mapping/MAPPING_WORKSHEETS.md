# Editable mapping worksheets

These are deliberately blank in the decision columns. “Current route” records
source-verified behavior only; it is not a proposed final assignment.

## Global control worksheet

| Physical control | Normal current semantic/action | Shifted current semantic/action | Dedicated-control reference | Playback | Owner decision |
|---|---|---|---|---|---|
| Page 1–8 | `reference-page` → PERF/SEQ/SAMPL/SOUND/MIX/MOD/MACRO/BROWSE | `reference-page` → XY/SONG/SLICE/PRESET/FX/ROUTE/SCENE/SETUP | `page.1`…`page.8` | yes | TBD |
| F1–F8 | `context-button` / resolver array | resolver-specific; not uniform | `function.1`…`function.8` | contextual | TBD |
| P1–P8 | `context-encoder` / stable parameter ID | same ID, fine adjustment | `parameter.1`…`parameter.8` | yes | TBD |
| DATA | `focus-data` | `focus-data` plus modifier behavior | `data` | yes | TBD |
| Navigation | focus/confirm/cancel/page routes | page/first/last/root where bound | `navigation.*` | yes | TBD |
| Edit | mute/solo/arm/track/page/erase/undo/copy | redo and modifier routes where bound | `edit.*` | contextual | TBD |
| Transport | click/tap/quant/fill/repeat/loop/record/stop/play | count-in/swing/restart/panic where bound | `transport.*` | yes | TBD |
| Pads | context-specific trigger/select/launch | select/alternate context where supported | `pad.1`…`pad.16` | yes | TBD |

## Contextual page template

Use one row per page and keep positions fixed even when unassigned.

| Page/context | F1 | F2 | F3 | F4 | F5 | F6 | F7 (previous/page) | F8 (next/page) |
|---|---|---|---|---|---|---|---|---|
| `<workspace>:<page>` current |  |  |  |  |  |  |  |  |
| `<workspace>:<page>` shifted current |  |  |  |  |  |  |  |  |
| Final owner assignment |  |  |  |  |  |  |  |  |

| Page/context | P1 | P2 | P3 | P4 | P5 | P6 | P7 | P8 | Page name/count |
|---|---|---|---|---|---|---|---|---|---|
| `<workspace>:<page>` current |  |  |  |  |  |  |  |  |  |
| Final owner assignment |  |  |  |  |  |  |  |  |  |

## Workspace worksheets

The following sixteen templates correspond to the current destinations. Fill
current fields from `resolve_controller_context` and the page implementation;
leave owner assignment fields blank until the mapping exercise.

### PERF / XY

| Context | Current actions and selection | Current F1–F8 evidence | Current P1–P8 evidence | Final owner mapping |
|---|---|---|---|---|
| PERF | bank, pad, slot, quantization, checkpoint, live-loop, assignment editor | resolver performance bank/loop arrays | bank parameters or macro values | TBD |
| XY | XY assignment and axis state where configured | performance/modulation services | assigned destination parameters | TBD |

### SEQ / SONG

| Context | Current actions and selection | Current F1–F8 evidence | Current P1–P8 evidence | Final owner mapping |
|---|---|---|---|---|
| SEQ | track/pattern/step selection, edit, locks, timing, follow | step page, reset, mute, undo/redo, pattern previous/next | step/note/lock/timing parameters | TBD |
| SONG | arrangement mode, clips, loop/range, seek, record | clip create/duplicate, pattern, zoom | arrangement/timeline values | TBD |

### SAMPL / SLICE

| Context | Current actions and selection | Current F1–F8 evidence | Current P1–P8 evidence | Final owner mapping |
|---|---|---|---|---|
| SAMPL | slot, browse, preview, process, regions | preview/select/process and bank navigation | pitch/gain/pan/start/end and sample banks | TBD |
| SLICE | slice select/preview/create/delete/detect | preview/stop/add/remove/equal/transient and bank | slice/start/end/mode/zoom | TBD |

### SOUND / PRESET

| Context | Current actions and selection | Current F1–F8 evidence | Current P1–P8 evidence | Final owner mapping |
|---|---|---|---|---|
| SOUND | device/asset/cloud/drum-slot/parameter bank | device slot actions or instrument/voice/mod/preset/reset/save | descriptor-owned device page or legacy sound bank | TBD |
| PRESET | query/capture/apply/inspect/rename/delete | resolver preset array | device/preset parameters where selected | TBD |

### MIX / FX

| Context | Current actions and selection | Current F1–F8 evidence | Current P1–P8 evidence | Final owner mapping |
|---|---|---|---|---|
| MIX | channel/group/aux/master/fx owner | tracks/groups/aux/master/routing/sends; some disabled | selected mixer gain/pan and bank values | TBD |
| FX | effect chain, selected effect, bypass, reorder | add/remove/move/bypass/preset/inspect | selected effect descriptor bank | TBD |

### MOD / ROUTE

| Context | Current actions and selection | Current F1–F8 evidence | Current P1–P8 evidence | Final owner mapping |
|---|---|---|---|---|
| MOD | source/modulator select/configure/reset and graph | new/reset/route actions, argument-dependent | source/modulator parameters | TBD |
| ROUTE | route select/create/delete/depth/enable | depth-/depth+/enable or route bank | route source/destination/depth | TBD |

### MACRO / SCENE

| Context | Current actions and selection | Current F1–F8 evidence | Current P1–P8 evidence | Final owner mapping |
|---|---|---|---|---|
| MACRO | macro select/value/create/rename/delete/assignment | new/assign/range/remove/rename/reset/bank | macro values and assignment values | TBD |
| SCENE | scene capture/recall/update/duplicate/rename/delete/morph | capture/recall/update/duplicate/rename/delete | scene/morph parameters | TBD |

### BROWSE / SETUP

| Context | Current actions and selection | Current F1–F8 evidence | Current P1–P8 evidence | Final owner mapping |
|---|---|---|---|---|
| BROWSE | category, filter, sort, location, entry activation/relink | previous/next/parent/open/back/confirm/page | filter/page values where available | TBD |
| SETUP | audio/MIDI/controller/profile/storage/display/system/diagnostics | subview confirmation/apply actions | setup values and device selection | TBD |

## Unassigned functionality worksheet

| Function/service | Stable action or identity | Current reachability | Required context/arguments | Owner decision |
|---|---|---|---|---|
| Project file dialog and relink | `project.*`, browser relink | partial | path/text overlay |  |
| Recording source/destination | `event-recording.*`, `capture.*` | partial | source, destination, capacity |  |
| Full arrangement/audio automation | `arrangement.*` | service/UI partial | clip/range/track selection |  |
| Device asset/performance slot operations | `device.asset-*`, `device.performance-slot-*` | contextual/conditional | instance/slot/asset |  |
| Macro assignment proposal | `macro.assignment-*` | argument-dependent | destination/range/curve |  |
| Optional encoder push | `parameter.*.push` | unassigned in baseline | protocol 1.4 capability |  |

## Open design decision log

Record decision, owner, date, evidence and affected worksheet rows here during
the future mapping session. No entries are pre-approved by this inventory.
