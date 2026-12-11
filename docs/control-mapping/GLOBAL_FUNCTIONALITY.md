# Global functionality inventory

This is an inventory of implemented semantic actions, not a proposed control
map. The authoritative registry is `src/application/control.cpp::ActionRegistry`
(`442` registered `ActionDescriptor` entries at 109B). Actions below are
grouped by user-facing function; the complete registry remains the source of
truth. “Reachable” means a verified semantic route exists, not that every
action has a dedicated physical button.

| Function group and representative IDs | Context/selection | Playback | Gesture/safety | Current exposure |
|---|---|---|---|---|
| Transport: `transport.play.v1`, `stop`, `restart`, `panic`, `metronome-toggle`, `tap-tempo`, `count-in-configure`, `loop-toggle` | global transport | yes, with stop/panic exceptions | play/stop edge; panic immediate; count-in/configure may overlay | physical transport; desktop Space/Shift-Space and related keys |
| Track focus: `track.select`, `next`, `previous`, `mute-toggle`, `solo-toggle`, `solo-clear`, `record-arm-toggle`, `record-arm-clear` | selected track | mostly yes | press; mute/solo are reversible | edit cluster, pads/context, desktop A/S/D/F/G |
| Project: `project.new`, `open`, `close`, `save`, `save-as`, `save-request` | project/session | normally guarded while active | destructive/open/close require modal or text path | browser/setup/navigation; Shift+Enter save request; no dedicated final map |
| History/grouping: `edit.undo`, `edit.redo`, `edit.group-begin`, `group-commit`, `group-cancel` | edit history | generally yes outside conflicting modal | edge actions; group is press/confirm | edit undo/Shift redo, contextual sequencer pages, desktop G/Shift+J |
| Clipboard: `clipboard.copy-selection`, `copy-pattern`, `copy-pattern-track`, `paste`, `paste-pattern-new`, `clear` | selection/pattern/track | yes where services permit | paste/destructive clear may require confirmation | edit copy/desktop L and contextual pages; paste is shifted/overlay-only in places |
| Navigation: `navigation.focus-next/previous`, `first`, `last`, `page-next/previous`, `confirm`, `cancel`, `root`, `adjust` | active page/overlay focus | yes | press/repeat for focus; confirm/cancel edge | navigation cluster and desktop arrows/PageUp/PageDown/Enter/Escape |
| Modifiers: `modifier.shift`, `modifier.select` | held modifier/focus | yes | press/release; focus loss must clear | edit Shift/Select and desktop Shift/adapter cleanup |
| Device admission: `device.browser-open`, `device.instrument-set`, `device.effect-insert`, `device.instance-select/remove`, `device.parameter-page-select`, `clap.scan`, `clap.authorize` | selected track/effect slot | preparation is control-thread | failure preserves prior state; trust explicit | BROWSE/SETUP/SOUND/MIX; generic semantic routes |
| Recording/capture: `recording.*` services, `event-recording.*`, `live-loop.*`, `capture.*`, `performance.capture-*` | source/destination/session | arm/start/stop coordinated with transport | cancel/commit and capacity failures explicit | services and partial contextual routes; no final dedicated mapping |
| Performance safety: `performance.note-repeat-*`, `performance.fill-*`, checkpoint capture/restore/clear | pads/banks/checkpoint | yes | held repeat/fill, restore is explicit | transport/pads/PERF and desktop punctuation/apostrophe |
| Feedback/overlay | `navigation.confirm/cancel`, text-entry and application interaction state | modal-dependent | modal captures underlying input; PANIC remains semantic | Slint overlay contract; physical/desktop equivalence tested at adapter level |

## Current dedicated assignments

The current Reference Controller V2 profile in
`src/application/reference_controller.cpp` assigns play, stop, panic, click,
tap, quantization, fill, repeat, loop and record-related behavior to the
transport cluster; undo/redo/copy and Shift/Select to the edit cluster; and
navigation/focus/page/confirm/cancel to the navigation cluster. The desktop
defaults are recorded in `docs/DESKTOP_CONTROLLER.md`, not duplicated as a new
authority.

## Important unexposed or context-limited actions

The registry contains many service-level actions that do not currently have a
physical or desktop contextual route in every workspace: project file dialog
operations, full arrangement/audio-clip editing, recording source/destination
configuration, some mixer/group/aux operations, device asset operations and
macro/scene assignment proposals. `resolve_controller_context` deliberately
marks argument-requiring actions unavailable until stable arguments are
available. These are inventory findings, not assignment proposals.

## Assignment status vocabulary

- **Implemented route:** action registry, semantic route and a current UI or
  controller binding are evidenced.
- **Contextual only:** available through a workspace/page resolver, without a
  dedicated control.
- **Service exposed/UI partial:** application action exists but the normal
  workflow cannot reach all arguments or failure states.
- **Owner acceptance required:** host tests do not prove physical operation,
  LED behavior, audio/MIDI hardware or subjective usability.
