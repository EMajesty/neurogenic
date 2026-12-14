# Composition model

## Track ownership and patterns

**APPROVED:** Each normal track owns its patterns and automation and exactly
one source slot. Patterns address that source and chain; source replacement is
explicit. Groups, aux and master are processing owners. Cross-track copying
creates independently owned compatible material.

Patterns have independent named/numbered slots, integer lengths and musical
resolutions, shared project clock, precise timing/microtiming, polyphony and
free-running loops by default. Selection, playing and queued state are distinct;
selection/editing never implicitly launches. Phase reset/synchronization is
playback context, not pattern content.

**APPROVED:** Pattern sets reference patterns without owning note data and give
each track Launch/Stop/Continue instructions. Synchronous launch is the
default, with optional pattern-end behavior. **OPEN:** configuration hierarchy,
edge cases and synchronized pattern-end rules. Desired launch quantization
includes immediate, musical subdivisions, beats, bars, multiple bars and
pattern-end boundaries; quantization and phase are launcher concerns.

## Arrangement and hybrid playback

**APPROVED:** Arrangement contains independently positioned track-owned blocks;
duration, looping/one-shot behavior and playback phase are block/context
properties. One pattern plays per track. Overlaps are resolved explicitly.
Pattern-set placement is linked by default; Unlink/Expand creates editable
arrangement material without duplicating underlying patterns. Continue
expansion rules are **OPEN**. A block may repeat its source for an independent
duration, and source offsets are a proposed block property.

Freely launched playback and authored song playback coexist. Manual launch can
persistently override one track while others follow the arrangement; Return to
Song is per-track and global. Overrides are visible and do not edit arrangement
unless recording is active. Seek/transport/reset details are **OPEN**.

## Audio and sampling

Audio is a dedicated source type whose tracks own project-asset clips. Clips
coexist with instrument blocks and support placement, trim, fades, gain,
looping and correct mid-clip start position. Recorded assets can later feed
sample-based instruments. Long recording, disk streaming, tempo sync and time
stretching require investigation; no production support is claimed without
evidence.

Sampler provides pitched chromatic single/multisample mapping. Sample rack
provides independently addressable whole-sample or slice-region slots without
duplicating PCM. Slicing is authored in SAMPLE and mapping in DEVICE; no
dedicated slice-sampler device is required. Rack capacity and slot/reference
details are **OPEN**.

## Automation

Separate event locks, pattern automation, arrangement automation and
modulation. Lanes contain independently timed points with hold and linear
interpolation desired. Precedence, lowest to highest, is stored value, pattern
automation, arrangement automation, parameter lock, then modulation on the
resolved base. Overrides do not overwrite lower layers. Manual control can
temporarily override; recording writes to the configured scope. Exact manual
priority, lock lifetime/polyphony and modulation scaling are **OPEN**.

Manual automation changes have an explicit restore-automation operation.
