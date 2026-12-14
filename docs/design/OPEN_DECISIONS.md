# Open decisions and implementation gaps

## OPEN — owner-led design work

The following remain unresolved and are intentionally not decided here:

- Detailed screens, contextual page inventories, F1–F8 and encoder assignments.
- Workspace navigation, shifted destinations, legends, placement and LED policy.
- PAD role-selection UI and MOD assignment UI.
- Editing conflict dialogs, pattern-set expansion, SONG chain/section model,
  launch scheduling and hybrid-playback edge cases.
- Audio recording/streaming architecture and sample-rack capacity/reference
  semantics.
- Automation edge cases, recording compatibility and project migration.

For TRACKS, remaining decisions are listed in
[the detailed workspace design](workspaces/TRACKS.md). The next owner-led
workspace discussion is DEVICE; this task does not begin that design.

The next owner discussion starts with TRACKS, then DEVICE, SAMPLE, SEQ,
TRACKER, SONG, MIX, ROUTING, MOD, PERF CONFIG, PERF, PROJECT and SETUP.

## IMPLEMENTATION GAP — factual reconciliation

The approved direction is broader or different from current verified evidence.
At minimum:

- The current source/profile still exposes historical primary/secondary
  destinations and transport names; the approved allocation and PAD/MOD
  inventory are not a source/protocol change.
- Current 109A shell/resolver coverage does not verify every approved gesture,
  contextual page, full-screen mode, role restoration or destination-first MOD
  workflow.
- Visual, physical-controller, physical audio/MIDI and subjective acceptance
  remain owner gates; host adapter tests do not prove them.
- Recording, arrangement/audio clips, sampling, routing, devices, browser and
  performance services are recorded as partial or owner-gated in the inventory;
  those statuses are not upgraded by this baseline.
- VST3 remains planned only, and installed-plugin/physical backend acceptance
  remains unverified.

For source-backed detail, consult [IMPLEMENTATION_INVENTORY](../IMPLEMENTATION_INVENTORY.md),
[CURRENT_ASSIGNMENTS](../control-mapping/CURRENT_ASSIGNMENTS.md),
[WORKSPACE_FUNCTIONALITY](../control-mapping/WORKSPACE_FUNCTIONALITY.md), and
the [audit index](../audit/README.md). Historical validation records are
retained and remain evidence of what was tested at their dates.

## Supersession rule

Conflicting earlier normative *proposals* for workspace allocation, dedicated
FILL/REPEAT controls, a general BROWSE workspace, separate SOUND/FX top-level
editing, or independent global pad mode are superseded for future design by
this baseline. Observed mappings, protocol IDs, hardware facts and validation
claims are not superseded and must not be rewritten as desired behavior.
