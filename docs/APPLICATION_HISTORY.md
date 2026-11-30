# Application history and content transactions

Sampler migration does not copy PCM into history. Sample assignment, slice and
recording edits retain stable asset/version references; prepared runtime
resources never enter an undo snapshot.

Generic graph publication adopts project state only after engine
acknowledgement. Task 101C3 adds value-owned structural and parameter history;
Undo/Redo republishes the graph through that same acknowledged path.

A completed non-empty musical event-recording session produces one timeline
history entry. Copying, arming, empty takes, cancellation, and failed/overflowed
captures produce no musical history operation. Clipboard contents remain
independent of recording Undo/Redo.

Continuous multi-pass recording uses the same rule. Intermediate prepared
publications share a captured baseline; normal completion records one
baseline-to-final entry, while explicit cancellation republishes the baseline
without a take entry.

Clipboard capture and clear are non-musical transient operations and create no
history. A successful paste or independent-pattern paste is one unified musical
history entry; rejected candidates create none. Undo/Redo changes project
content but deliberately leaves the clipboard payload unchanged.

## Task 097D cancellation evidence

Held-step updates remain private to the existing `TimelineTransaction` edit
group until `edit.group-commit.v1`. `edit.group-cancel.v1` drops that transaction
and produces no history entry. Production controller tests now assert original
event restoration, unchanged Undo depth, no stale tap on release, one entry for
multiple committed increments, and ordinary Undo/Redo of the final gesture.

## Performance authoring versus appliance mapping

Task 097B keeps the established boundary: creating, replacing or clearing a
project Performance assignment is persistent musical authoring and uses the
unified application history. Editing a controller profile is appliance
configuration and uses candidate cancellation, atomic replacement and known
valid profile recovery instead of project Undo/Redo. The shared target picker
does not alter that ownership distinction.
Performance bank definition edits (create, rename, duplicate, delete and
assignment create/replace/clear) use the existing timeline transaction and
single chronological history. Active-bank selection and live parameter/macro
movement are transient presentation/performance state and do not create
entries. Future temporary checkpoints may capture target values, but bank
definitions remain ordinary project authoring rather than checkpoint state.

Task 096D is the first production consumer of the physical gesture
begin/update/end/cancel contract. Held-step property and lock deltas update one
existing `TimelineTransaction`; release commits one history entry and
modal/context/disconnect cancellation discards it. Multi-step edits share that
transaction. Individual input events are not history entries.

The V2 UNDO and SHIFT+UNDO controls submit `edit.undo.v1` and `edit.redo.v1` to
this single authority. Controller input retains no private history stack;
stable event erasure is an ordinary timeline transaction.

## Authority

`ApplicationService` owns the single user-facing chronological Undo/Redo
sequence. `TimelineService` retains its bounded timeline snapshots as the
timeline transaction implementation, but Slint, SDL and controller clients use
`edit.undo.v1` / `edit.redo.v1` and the application sequence. There is no
frontend, preset, modulation or macro history stack.

An application history entry contains only the affected bounded configuration:
an optional `Timeline` before/after pair and/or mixer, modulation, macro and
synth-instance configuration. Preset entries also contain `SliceProject`
metadata and paths. They do not retain PCM: restoration prepares immutable
samples again from their authoritative assets. The application sequence is
bounded to 32 entries; the oldest entry is evicted and any new committed edit
clears Redo. Opening, creating or closing a project clears both directions.

## Commit and acknowledgement

Timeline-only edits enter history after validation and successful prepared
timeline publication. Modulation, macro and acknowledged preset restorations
use `PresetActivationRequest` as the existing atomic audio handoff. Their
history state moves between Undo and Redo only after the audio callback reports
the matching activation sequence. A failed preparation, rejected publication,
cancelled activation or invalid restoration does not consume the entry or add a
successful edit. While a restore is pending, both directions are unavailable;
the copied application state exposes `history_pending`, depth and operation
labels.

Implemented reversible authoring includes timeline/step/pattern/arrangement
transactions, modulation source and route authoring, macro assignments and
scene authoring, synth/track-sound presets, and track FX-chain preset
activation. Sample-instrument preset activation is reversible when its before
and after configurations use the same stable sample-slot set. An activation
that changes that set remains valid but is deliberately not advertised as
undoable because the current engine activation contract has no atomic slot
removal operation.

High-rate macro value performance gestures and scene recall are not recorded as
authoring edits. Existing grouped timeline edits provide coalescing for step and
arrangement gestures. A future presentation-neutral gesture contract should
capture a stable target at begin, replace the pending after-value while moving,
and commit one entry at end; cancellation restores the before-value. Task 094
does not implement Reference Controller V2 gesture arbitration.

## Dependency recovery

`relink_project_assets` builds and validates a complete candidate project. Exact
replacement and old-prefix/new-prefix mappings use stable expected paths;
filename-only substitution is not performed. Every WAV is decoded and checked
at the fixed engine rate before the candidate is committed. The semantic
`project.relink-prefix.v1` additionally validates slice/region bounds, prepares
all sample versions and pad mappings, and publishes one bounded activation.
Only its matching acknowledgement replaces project references and marks the
project dirty. A failed proposal leaves every project reference unchanged.

`PresetLibrary::repair_assets` applies the same full validation to one preset
copy and persists it using the library's generation-atomic save. The
`preset.repair-asset.v1` and `preset.repair-prefix.v1` semantic actions never
rewrite unrelated entries. The previous valid generation remains selected if
validation or persistence fails.

## Browser bounds and consistency

Filesystem browsing no longer has an 8192-entry invisibility ceiling. The
worker counts matching entries while retaining a fixed 1024-entry window (eight
128-row pages), then sorts that window and publishes only the requested page.
Memory and queued requests remain bounded, request generations reject stale
results, and a newly requested location supersedes older publication.

Ordering is deterministic inside an unchanged enumeration window. It is not a
claim of globally sorted cursor pagination: provider order and concurrent
directory mutation can move entries between windows, so refresh starts a new
listing generation. The single `jthread` owns no application references and is
joined safely. Stop checks bound cancellation between directory iterator
increments and preset records; standard C++ cannot interrupt an arbitrary
uninterruptible kernel or network-filesystem operation, so a strict shutdown
latency bound is not claimed for such providers.

## Temporary performance-state restoration

Reference Controller V2's temporary restore is a single bounded
checkpoint owned by `ApplicationService`, not another chronological stack. The
implemented scope contains stable active/queued pattern identities, track mute
and transient solo, macro values plus assignment signatures, and selected Scene
identity. It excludes PCM, content, recording buffers, controller profiles and
project persistence metadata. Capture and clear do not dirty the project.
Restore is a validated transient prepared adoption and creates no chronological
entry; project-owned mute/macro value changes do mark the project dirty. Saving
does not serialize the slot, project replacement invalidates it, and failed
restoration keeps both checkpoint and active state unchanged. See
`PERFORMANCE_CHECKPOINTS.md` for compatibility and recording exclusions.

Track solo, recording arm, and panic are transient performance/safety
operations and do not enter musical Undo/Redo. Actual recorded content remains
an ordinary authoritative musical edit under the existing recording workflow.
# Task 098C live-erase history

A continuous live-erase gesture owns one uncommitted `TimelineTransaction`.
Matching encountered event IDs are removed from that candidate and the normal
prepared commit occurs once on release, yielding one application Undo/Redo
entry. Cancellation before publication drops the candidate; no second history
stack exists.

# Generic device graph history

Task 101C3 extends unified authoring history with value-owned
`DeviceGraphConfiguration` snapshots. Instrument assignment/replacement,
effect insertion/removal/reordering, bypass and parameter changes create one
entry only after successful admission; structural entries become visible only
after audio activation acknowledgement. Undo and Redo prepare and activate the
target graph through the same transaction path. Failed, cancelled, browser,
focus and page-selection operations do not create entries.

Timeline state and graph state restore coherently for instrument identity while
unrelated musical content is preserved. Pending graph-history activation
rejects conflicting authoring operations rather than speculatively changing
visible state.

Task 101D native effects use this same value-owned graph history after legacy
project migration. Runtime delay buffers are never placed in history. Undo or
Redo prepares authored device state and routing through acknowledged graph
publication; structural restoration currently constructs replacement
processors and therefore resets their tails.
