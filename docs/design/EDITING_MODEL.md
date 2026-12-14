# Editing model

## Notes and selection

**APPROVED:** SEQ and TRACKER support both step-first and note-first editing.
SEQ defaults to steps: tap empty to insert, tap occupied to remove the relevant
event, hold to inspect/edit, and hold multiple steps for multi-edit. Encoders
while held edit event properties; inspection must not delete. TRACKER defaults
to note/slot entry at the selected row. PAD supplies STEPS, NOTES and SLOTS as
relevant roles.

SELECT is momentary/latched multi-selection; focus and selection are distinct,
SHIFT + SELECT selects the current scope, and multi-object encoder edits are
relative by default with explicit absolute assignment available.

## Clipboard and erase

COPY copies selection or focus; held COPY + pad copies its represented object;
SHIFT + COPY pastes at the cursor, or held SHIFT + COPY + pad at a represented
destination. Clipboard is typed and compatibility-checked, preserves relative
positions/properties and never changes originals. Pattern-event paste defaults
to merge; arrangement overlap, complete pattern and device destinations need
explicit conflict/replacement rules.

ERASE deletes selected/focused objects or held pad targets; ERASE alone does not
immediately delete the current selection. SHIFT + ERASE exposes context clear.
Clearing contents differs from deleting identity. Local edits are immediate and
undoable; dependency-affecting structural deletion warns; permanent file/project
deletion confirms. Live erase while recording is optional contextual behavior.

## History

**APPROVED:** One project-wide undo history. UNDO reverses the latest editing
transaction; SHIFT + UNDO redoes. Continuous gestures, multi-object edits,
pastes, recordings, arrangement gestures and structural edits are coherent
transactions. Navigation and temporary performance state are not history.
Committed performance changes are edits, and feedback identifies the operation.

These are design decisions, not a claim that every gesture is present in the
current resolver. Current tested boundaries remain in the
[implementation inventory](../IMPLEMENTATION_INVENTORY.md) and historical
validation documents.
