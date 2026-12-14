# Workspace architecture

## Destination strip

| Button | Primary | Shifted |
|---:|---|---|
| 1 | PERF | PERF CONFIG |
| 2 | SEQ | TRACKER |
| 3 | TRACKS | SONG |
| 4 | DEVICE | Unassigned |
| 5 | SAMPLE | Unassigned |
| 6 | MIX | ROUTING |
| 7 | MOD | Unassigned |
| 8 | PROJECT | SETUP |

**APPROVED:** Do not invent behavior for unassigned alternates.
**PROVISIONAL:** SONG behind SHIFT + TRACKS.

## Workspace responsibilities

The detailed working design for TRACKS is [in the workspace directory](workspaces/TRACKS.md).
TRACKS uses the full-width layout for its main overview; the parameter matrix
is optional globally and appears only where it serves a meaningful purpose.

**APPROVED:** TRACKS constructs chains: a normal track has exactly one source
block followed by effects; groups, aux/FX loops and master are processing
owners without instrument source slots. DEVICE is a unified instrument/effect,
plugin and audio-source editor with chain navigation, per-track last-device
selection, presets, visualization and destination-first modulation. SAMPLE
owns audio browsing, capture/resampling, waveform, regions, slices, processing,
assets and export; playback mapping is separate.

TRACKS also supports track creation, naming, duplication, deletion and chain
management; an empty source and a terminal plus block are explicit selection
points. Selecting an existing block opens its DEVICE editor. DEVICE remembers
the last selected device per track, initially selects the source where
applicable, falls back after removal, and keeps preset management inside the
relevant editor. SAMPLE includes audition and asset management; SLICE and
sample browsing are contextual SAMPLE functions, not top-level destinations.

SEQ and TRACKER are two views of the same track-owned pattern data: SEQ offers
step grid/piano roll and note-first editing; TRACKER is event-oriented, supports
polyphony without fixed note columns, and supports step-first editing. SONG is
an arrangement editor; MIX is the same processing-owner set as TRACKS in mixer
form; ROUTING is audio signal routing, distinct from modulation; MOD is
source-first project modulation; PERF is assignable performance control; PERF
CONFIG authors it; PROJECT is project-scoped management; SETUP is system-scoped
management. SEQ defaults pads to STEPS and allows manual visualization choice.
TRACKER uses compact grouped cells, expandable simultaneous events, row/event
navigation and the eight encoders for event properties; pads default to NOTES
or SLOTS by source. Neither view creates a tracker-specific composition format
or arbitrary instrument columns.

SONG primarily offers a linear timeline, with a desired compact section/chain
view over the same arrangement model. Its pads select patterns without
implicitly inserting or launching; explicit insertion happens at the cursor.
Touch moves/resizes blocks and DATA plus contextual encoders are proposed
physical workflows. MIX provides columns, ordering/identity/colors, volume,
pan, meters, mute, solo and sends; touch mute/solo remains useful. ROUTING
shows track outputs, groups, aux, external effects and physical I/O, with a
signal-flow view and proposed matrix while respecting supported topology.

PERF has sixteen assignable pads, eight assignable encoders, independent
performance banks and event/action/device-parameter/macro/scene destinations;
bank changes affect assignments rather than musical parameter state. It
supports momentary, toggle, trigger and quantized behavior, including fill and
repeat. PERF CONFIG consolidates bank, pad/encoder, macro, scene, XY, label and
feedback authoring. PROJECT covers project library, metadata, assets,
dependencies, recovery, export/backup/packaging and project defaults. SETUP
covers audio, MIDI, controller, display, storage, plugin discovery/
authorization, diagnostics and global preferences.

**APPROVED:** BROWSE is not retained as a general-purpose top-level workspace.
Context-aware browsers live in SAMPLE, TRACKS, DEVICE and PROJECT.

**APPROVED for TRACKS:** F1–F4 category selection as detailed in
[TRACKS](workspaces/TRACKS.md). **PROVISIONAL for MIX:** corresponding category
selection and ordering, plus remembered last parameter page per device,
linear/section SONG visualization, DATA cursor and contextual block-encoder
workflows, and exact device-specific layouts.

The detailed workspace design sequence begins with TRACKS and continues with
DEVICE, SAMPLE, SEQ, TRACKER, SONG, MIX, ROUTING, MOD, PERF CONFIG, PERF,
PROJECT and SETUP. It is not designed further in this task.

## Current evidence

The older sixteen-destination implementation inventory in
[WORKSPACE_FUNCTIONALITY](../control-mapping/WORKSPACE_FUNCTIONALITY.md) is
preserved as observed behavior. It contains historical SOUND/FX/MACRO/SCENE/
BROWSE destinations that this baseline consolidates or retires as design
direction; it is not rewritten as though the new allocation were implemented.
