# Prepared publication transactions

Task 101A added one bounded engine admission unit for coordinated timeline,
mixer and modulation changes. It supersedes the checkpoint restore sequence
that independently queued mixer and modulation and then attempted an unchecked
compensating publication when timeline admission failed.

## Contract

The control thread validates and prepares all three domains before admission:
the timeline is compiled into an owned playback-plan slot, mixer routing and FX
state are validated and topologically prepared, and the modulation graph is
compiled. One transaction identity and project generation cover the candidate.
The fixed pool and SPSC admission queue each have capacity four; exhaustion is
reported and no domain changes.

At a callback boundary the engine either observes a cancelled transaction and
retires its plan, or activates mixer and modulation together and installs its
prepared timeline. A zero timeline activation frame activates immediately. A
future frame deliberately leaves only the timeline pending: immediate mixer and
modulation restoration is not delayed by launch quantization. Installing a
future plan neither seeks nor restarts transport.

Task 101B hardens the internal ownership states to distinguish free,
control-thread preparation, queued admission, cancellation requested, callback
activation, callback-consumed cancellation, and activated acknowledgement.
Admission queue entries carry both slot and transaction sequence, so an old
entry cannot alias a reused slot. A cancelled slot is not reusable until the
callback consumes its entry. An activated slot is retained until its owner
explicitly consumes or abandons the acknowledgement. The callback copies the
sequence before its terminal release-store and never reads payload afterward.

`queued`, `activated`, and `cancelled` remain the public observable states. The
control thread reclaims consumed cancellation records; timeline plan
retirement remains callback-marked and control-thread-destroyed. PANIC cancels
transactions that have not crossed the callback activation boundary. No
allocation, destruction, string resolution, serialization, file access, or
application locking occurs in callback activation.

## Guarantees and limits

A rejected preparation or admission cannot partially change audible mixer,
modulation, or timeline state. After admission, callback activation of the
immediate domains is a single non-failing bounded operation. Scheduled timeline
activation is intentionally later and is not described as simultaneous with
the immediate domains. A later ordinary timeline request may supersede that
pending musical launch under the existing scheduler policy.

The transaction now optionally owns one prepared device graph slot. Graph
validation completes before admission; activation replaces the active graph in
the same callback-owned transaction boundary. Old graphs are only marked
retired in the callback and are destroyed by control-thread reclamation. Four
transaction slots and four graph slots bound outstanding work.

Project generation is checked before admission and again at callback ownership
claim. Project replacement requests cancellation of older queued transactions;
an already-active old graph is deactivated at the next callback boundary. The
generation load immediately after the callback claims `activating` is the
activation linearization point.

Ordinary mixer/modulation publications already queued for a callback are
drained first; a coordinated transaction admitted for that same boundary is the
final state. Ordinary publications arriving after activation wait until the
next callback and then supersede it. This is a documented boundary policy, not
a claim of global ordering across every engine queue. Preset activation keeps
its existing independent prepared authority.
## Checkpoints

Performance checkpoint restore uses this transaction as the custom
`TimelineService` publisher. TimelineService exposes the desired transient
candidate while mixer, macro, solo, Scene identity, history rebasing, and dirty
state remain pending. Those application values are adopted only after callback
acknowledgement. Cancellation restores the previous desired timeline without
publishing an unchecked engine compensation. Clearing during the callback
activation boundary waits for acknowledgement, adopts the audible result, and
then leaves the reusable checkpoint slot empty.
Historical performance rebasing now copies active/queued pattern identities
only into snapshots that already contain those stable patterns, preventing a
transient restore from making older authoring history structurally invalid.
