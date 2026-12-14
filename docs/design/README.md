# Owner-approved design baseline

This directory records the owner-approved control-surface, interaction,
workspace, composition, recording and editing direction. It is a design
baseline, not a claim that the corresponding product behavior is implemented.
Task 110B adds the detailed [TRACKS workspace design](workspaces/TRACKS.md)
and the global amendments recorded in the shared documents below.

Status labels are deliberate:

- **APPROVED** — owner-approved direction.
- **PROVISIONAL** — a useful working proposal not explicitly finalized.
- **OPEN** — requires owner discussion.
- **IMPLEMENTATION GAP** — approved direction not currently implemented or
  not verified by the repository evidence.

The baseline supersedes conflicting earlier *design proposals* only. It does
not supersede hardware facts, protocol identities, implementation evidence or
historical validation records.

## Documents

- [Control surface](CONTROL_SURFACE.md)
- [Interaction model](INTERACTION_MODEL.md)
- [Workspace architecture](WORKSPACE_ARCHITECTURE.md)
- [Composition model](COMPOSITION_MODEL.md)
- [Recording model](RECORDING_MODEL.md)
- [Editing model](EDITING_MODEL.md)
- [Open decisions](OPEN_DECISIONS.md)

Detailed workspace designs live in [`workspaces/`](workspaces/). The first is
[TRACKS](workspaces/TRACKS.md); subsequent workspace documents should use this
directory and retain the same status distinctions.

## Evidence and reconciliation

- [Implementation inventory](../IMPLEMENTATION_INVENTORY.md) remains the
  source of current implementation status.
- [Physical control inventory](../control-mapping/PHYSICAL_CONTROLS.md)
  remains the source of manufactured/protocol facts.
- [Workspace functionality inventory](../control-mapping/WORKSPACE_FUNCTIONALITY.md)
  and [current assignments](../control-mapping/CURRENT_ASSIGNMENTS.md)
  describe observed 109A behavior, not this approved future direction.
- [Open mapping questions](../control-mapping/OPEN_QUESTIONS.md) remains
  historical mapping evidence; unresolved items are consolidated in
  [Open decisions](OPEN_DECISIONS.md).
- [Architecture](../ARCHITECTURE.md) remains authoritative for service,
  engine and real-time ownership.

No document here changes `neurogenic-control`, source code, serialization,
protocols or hardware.
