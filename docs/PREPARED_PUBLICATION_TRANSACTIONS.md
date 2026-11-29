# Prepared publication transactions

Task 101A adds one bounded engine admission unit for coordinated timeline,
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

`queued`, `activated`, and `cancelled` are observable acknowledgement states.
The control thread reclaims acknowledged transaction records; timeline plan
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

The mechanism currently coordinates three project domains. Sample versions and
preset activation retain their existing prepared pools. Task 101B should extend
the transaction payload with prepared device-graph ownership, rather than add a
parallel publication queue.
## Checkpoints

Performance checkpoint restore uses this transaction as the custom
`TimelineService` publisher. Application desired state is adopted only after
the complete candidate is admitted; acknowledgement is projected as restored,
pending, or cancelled. There is no compensating mixer/modulation rollback.
Historical performance rebasing now copies active/queued pattern identities
only into snapshots that already contain those stable patterns, preventing a
transient restore from making older authoring history structurally invalid.
