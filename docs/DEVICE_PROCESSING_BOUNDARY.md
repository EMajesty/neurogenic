# Device processing and event boundary

SDK 0.1 exposes this block/event boundary directly and retains the 256-event
prepared ceiling. Devices consume host scheduling; they do not add schedulers.

Task 101C routes ordinary timeline note and parameter events into prepared
generic instances and renders each track chain into the existing mixer path.
Device events are graph-generation tagged.

`DeviceProcessContext` is the provisional presentation-neutral block boundary.
It contains preallocated input/output spans, frame count through the span size,
the prepared sample rate, stable runtime instance identity, a read-only
transport view, and a bounded ordered event span.

## Audio contract

The initial graph is one instrument/source followed by an ordered stereo effect
chain. Instruments receive empty input spans and write separate output spans.
Effects receive the preceding output and write a different preallocated buffer;
the host alternates two stereo buffers, so in-place processing is not required.
Bypassed effects copy input to output. Missing instruments write silence and
missing effects bypass. Output is added once to the existing master/mixer path;
legacy DSP is not duplicated.

Task 101D additionally invokes effect-only chains at stable mixer-owned track,
group, auxiliary and master boundaries. The mixer supplies the existing bus
buffers; the device graph neither discovers routes nor performs routing.

The prepared graph accepts variable block sizes up to its admitted maximum.
Latency and tail declarations remain descriptor metadata in this foundation;
latency compensation and tail scheduling are future work.

## Events

The common `DeviceEvent` representation supports note-on, note-off, stable
`NoteIdentity`, sample offsets, parameter changes, modulation changes, and a
reserved transport event. Events target a stable prepared instance or all
instances. Persistent strings and registry lookups are resolved before the
callback; parameters use prepared numeric indices.

Capacity is 256 queued events and 256 staged events per block. The host rejects
queue overflow. Offsets must be below 2,048 frames; future-block events are
carried forward with an adjusted offset. Ready events are sorted without
allocation by offset and then event kind. At equal offsets note-off precedes
note-on, followed by parameter, modulation, and transport, matching enum order.
Unsupported events are ignored by a processor without affecting other devices.
No required event is silently removed to make room.

PANIC resets the active graph and clears queued/staged events. Replacement
deactivates the old graph at the transaction boundary and retires it away from
the callback. This is a processing boundary, not another sequencer: ordinary
timeline and repeat authorities remain responsible for musical scheduling.

## Parameter boundary

The proof devices demonstrate sample-offset parameter delivery through numeric
runtime indices. Host-visible values remain in versioned instance state. This
does not create another parameter authority; Task 101C must map the existing
automation, modulation, locks, macros, controller descriptors, and formatting
onto stable device parameter descriptors.
