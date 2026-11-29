# Quantization, swing and microtiming

Task 098G adds one project-owned timing model to ordinary timeline events and
patterns. It uses the existing 960 PPQN integer clock, timeline transactions,
prepared playback plans and application history. No audio-callback mutation or
second scheduler is involved.

## Authoritative and effective timing

`MusicalEvent::tick` is the authored position. Quantization never overwrites
it. Event timing metadata contains an enable flag, grid, 0–100 strength and a
signed manual microtiming offset. Pattern timing metadata contains input
quantization enable/grid/strength and straight-grid swing grid/amount.

The effective playback tick is derived exactly once:

1. nearest-grid quantization of the authored tick;
2. straight-grid swing delay on odd subdivisions;
3. signed manual microtiming;
4. pattern-length wrap.

Nearest-grid ties select the later grid point. Strength uses integer
interpolation with half-up magnitude rounding. A target at the pattern end
wraps to tick zero. At 0% the authored tick is unchanged; changing strength or
grid always starts from that same authored tick. Restore disables quantization,
clears manual microtiming and leaves authored timing unchanged. Manual movement
of the authored position is a separate edit; microtiming is a bounded signed
performance offset.

Supported quantization grids are straight and triplet 1/8, 1/16 and 1/32.
Swing grids are straight only. Swing amount 0 is neutral; 100 delays odd
subdivisions by half of the selected swing grid. This single playback
transformation applies to every event's effective position, including an event
position produced by triplet quantization. A triplet swing grid is not
supported; triplet quantization and straight-grid swing are distinct choices.

## Recording and editing

Input quantization is disabled by default. Accepted live input continues to
monitor immediately. During application-thread recording publication, the
captured authored tick is retained and the destination pattern's input timing
metadata is attached. Playback on a later overdub pass uses the effective tick
without replaying or delaying the original live trigger.

Post-recording semantic operations use captured PatternId, TrackId and EventId
values. Selection, pattern-track and reusable-pattern scopes are validated
before one atomic timeline commit. Event identity, duration, velocity, locks,
conditions, ratchets and unrelated content are preserved. Timing edits are
rejected while event recording or live erase owns a transaction. Clipboard and
pattern duplication copy value-owned timing metadata and retain their existing
fresh event-identity rules.

Every committed timing operation creates one unified history entry. Opening a
timing form does not. Undo/Redo restores authored and derived timing together.
Recording cancellation republishes its captured baseline, including timing
metadata, and a multi-pass recording remains one recording history entry.

## Controller and graphical workflow

QUANT invokes `timing.quantization-open.v1`; SHIFT+QUANT invokes
`timing.swing-open.v1`. Both use shared destination, focus and cancellation
state. Descriptor-backed semantic operations configure input quantization,
apply or restore post-recording quantization, configure swing and set manual
microtiming. The generated Sequencer component exposes the same state and
operations. No optional encoder push or protocol 1.4 capability is required;
protocol 1.3 remains compatible.

## Persistence and real-time behavior

Timeline format 13 adds explicit `pattern_timing` and `event_timing` records.
Older files default to input quantization off, neutral swing, no event
quantization and zero microtiming, preserving prior playback. Malformed grids,
percentages, references and offsets are rejected. Transient focus and preview
state are not serialized.

All derivation occurs while compiling immutable prepared timeline data.
Scheduling remains bounded integer work in the audio callback. Timing changes
publish normally without resetting transport; already-dispatched events are
not caught up or duplicated.

## Current boundaries

- Independent automation-lane quantization remains outside the event payload.
- Swing is deliberately unavailable on triplet grids.
- Historical Lua `track:quantize()` remains a destructive compatibility
  operation; production semantic/UI quantization is non-destructive.
- Physical controller, audio and MIDI hardware validation is not yet run.
