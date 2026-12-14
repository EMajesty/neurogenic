# TRACKS workspace design baseline

## Status and purpose

This is the Task 110B owner-approved working design for TRACKS. **APPROVED**
means approved design direction, not implemented behavior or physical usability
acceptance. **PROVISIONAL** and **OPEN** details remain marked. Current evidence
is preserved in the [implementation inventory](../../IMPLEMENTATION_INVENTORY.md)
and [workspace inventory](../../control-mapping/WORKSPACE_FUNCTIONALITY.md).

TRACKS is the structural editor for processing owners and device chains. It is
not the mixer, detailed device editor or musical pattern editor. TRACKS
inspects chains, assigns/replaces sources, inserts/replaces/bypasses/reorders/
removes effects, manages track identity, opens DEVICE, and exposes relevant
routing configuration. DEVICE edits individual devices, MIX balances signals,
and ROUTING provides project-wide audio signal routing.

## Main overview

**APPROVED working design:** TRACKS uses the full-width layout with persistent
workspace and contextual strips, no parameter matrix, and exactly eight visible
track columns. The eight-column rhythm aligns with the eight workspace buttons,
eight contextual buttons and two rows of eight pads. The default viewport is a
fixed group of Tracks 01–08, 09–16, 17–24 or 25–32; it does not introduce free
horizontal scrolling or arbitrary default column densities.

Each normal track column contains a track header, one pinned source block,
vertically ordered effect blocks, a terminal plus block, and an output
destination footer. Headers, source blocks and output footers remain pinned.
Effect rows scroll together across visible columns and retain vertical
alignment. Directional navigation scrolls the focused effect into view, and
hidden effects are indicated above or below. **PROVISIONAL:** hidden-block
counts. Groups, aux/FX owners and master omit the source block and may use that
space; fewer-than-eight owners still use the same spatial columns.

A normal track always has exactly one source slot. An unassigned source is a
plus/source-selection block in the pinned source position. The terminal plus
block inserts effects where applicable.

## Headers and blocks

Headers show track number, name and color. They are outside directional block
navigation; tapping one selects the track and opens track information, as does
F8 Info. Output footers are also outside directional navigation.

Device blocks use minimal-to-moderate density: device name, optional useful
secondary text such as preset/source identification, focus, bypass, missing or
unavailable indicators. Color and position communicate category. Blocks have
uniform heights and do not contain individual parameter values, meters,
miniature editors or mixer controls. **PROVISIONAL:** colors, typography,
icons, dimensions and secondary-text rules.

## Processing-owner categories and contextual controls

F1–F4 select the working category:

| Button | Category |
|---|---|
| F1 | Tracks |
| F2 | Groups |
| F3 | Aux / FX |
| F4 | Master |

This organization does not imply unsupported engine topology. Existing owner
counts and routing limits remain the evidence source. MIX is expected to use
corresponding categories and ordering; its detailed design is separate.

The fixed main assignments are:

| Button | Function |
|---|---|
| F1 | Tracks |
| F2 | Groups |
| F3 | Aux / FX |
| F4 | Master |
| F5 | Bypass |
| F6 | Replace |
| F7 | Move |
| F8 | Info |

These remain fixed regardless of focused block. Unavailable actions stay
disabled: Bypass applies to compatible effects, Move is unavailable for a
source block, Replace needs an existing device, and Info describes the selected
processing owner. Dedicated COPY, ERASE, SELECT and UNDO actions are not
duplicated. **OPEN:** shifted F-button functions.

## Focus and navigation

**APPROVED working design:** LEFT/RIGHT move between processing-owner columns;
UP/DOWN move between source, effect and plus blocks; headers and output footers
are not targets; horizontal movement preserves vertical position where possible
and clamps to a valid block in shorter chains. Navigation is positional and
does not restore each track's previous focused block. This does not change
DEVICE's independent per-track last-device memory.

DATA provides contextual vertical block navigation. ENTER on a device opens
DEVICE; ENTER on an addition block opens the compatible browser. Touching a
device, addition block or header performs the corresponding open or information
action. Parameter encoders are inactive on the full-width overview.

**OPEN:** exact BACK behavior, scroll gestures/limits, pinned-to-scrolled
transitions, and context-specific navigation exceptions.

## Pads and banks

TRACKS pads are dedicated to processing-owner selection. No DEVICES pad role or
other alternative role is introduced at this stage. Normal track banks contain
sixteen tracks: Bank 1 addresses 01–16 and Bank 2 addresses 17–32. In each
bank, the bottom row addresses the first eight and the top row the second
eight. Selecting a track brings its fixed eight-column group into view, with
predictable pad-to-column correspondence. Pads follow the active category and
unavailable targets remain inactive. **OPEN:** category-specific LED feedback.

## Browser and insertion/replacement

TRACKS uses a reusable context-aware browser. Source destinations expose only
implemented compatible native instruments, sampler, sample rack, supported
instrument plugins, audio input/playback and other supported sources. Effect
destinations expose compatible native effects, supported effect plugins and
other compatible processors. Group, aux and master destinations offer
processors rather than instrument sources.

Working browser navigation is UP/DOWN through entries, LEFT/RIGHT through
categories/entry regions, DATA scrolling, ENTER confirmation, BACK cancel and
direct touch selection. Search, filters, sorting, favorites and recents are
**PROVISIONAL**; exact categories/layout and browser F1–F5 assignments are
**OPEN**.

For insertion, F6 Cancel, F7 Add and F8 Add & Edit. Add inserts and returns to
TRACKS focused on the new block; Add & Edit inserts and opens DEVICE; ENTER is
Add and BACK is Cancel. Replacement uses F6 Cancel, F7 Replace and F8 Replace &
Edit.

A source/effect replacement is explicit. Dependency-affecting changes show
confirmation; unrelated material is preserved. Incompatible parameter locks,
pattern/arrangement automation, modulation, macro, performance and other
stable references remain identifiable as unresolved rather than silently
deleted or redirected. **OPEN:** compatibility matching, restoration/migration
rules and arbitrary parameter remapping.

## Track information and organization

F8 or a header opens track information. **PROVISIONAL** fields include name,
color, source, output, pattern/effect counts and dependency/status details;
potential operations include rename, color, routing, duplicate, move, swap,
insert, compact and clear. Initializing an unused normal source slot creates a
track without requiring a separate Create Track operation. Distinguish an
unused slot, an initialized track with a source, and authored material with no
source. An empty source does not necessarily mean an empty track.

**APPROVED working design:** normal tracks occupy 32 fixed visible slots.
Ordinary deletion leaves an empty slot and does not shift unrelated tracks.
Move relocates into an empty slot, Swap exchanges positions, Insert explicitly
shifts tracks, Compact explicitly removes gaps in a defined range, and
Duplicate copies material into another slot. **OPEN:** dialogs, ranges,
duplication options and full-capacity behavior.

Visible slot number is not track identity. Moving/swapping preserves chains,
patterns, automation, arrangement placements, pattern-set references, routing,
modulation destinations and performance assignments. TRACKS, MIX, SONG and
track control modes follow the resulting ordering. Do not implicitly reorganize
unrelated tracks. Existing identity and serialization must be investigated in
a later implementation task; this document changes neither.

## Move, bypass and removal

F7 Move starts a temporary effect-reorder interaction: UP/DOWN or DATA changes
position, ENTER confirms, BACK cancels, and the source remains fixed. Cross-track
relocation may use compatible COPY/paste followed by explicit removal.
**OPEN:** drag gestures, cross-owner compatibility and live processing during
reorder.

F5 toggles compatible effect bypass and visibly indicates it. Bypass preserves
identity, parameters, automation and modulation and is shared by TRACKS,
DEVICE and performance assignments. Tail-preserving bypass is the default when
supported: stop new input while existing tails decay; configurable immediate
bypass is available. **OPEN:** transition, tail lifetime, latency, plugin
capabilities and resource limits. Universal tail support must not be claimed.

Erasing an effect removes its block and closes the gap; erasing a source
restores the unassigned source slot; clearing a track removes authored contents;
bypass retains the device. Source removal does not delete downstream effects,
patterns or automation. Structural dependency removal follows global
confirmation and undo. **OPEN:** source-less playback behavior.

## IMPLEMENTATION GAP — boundary and remaining decisions

The repository has device-chain, browser, routing and generic presentation
services, but relevant browser, routing, controller and frontend workflows are
classified as partial or owner-gated in the implementation inventory. Current
109A shell/mappings do not prove this full-width eight-column layout, fixed
category controls, restored directional semantics, stable movable track
identity, dependency-preserving replacement, or the approved tail policy.
This document does not upgrade implementation status; see the
[inventory](../../IMPLEMENTATION_INVENTORY.md) and [current assignments](../../control-mapping/CURRENT_ASSIGNMENTS.md).

**OPEN:** final visual/LED styling; information dialog; shifted contextual
actions; browser F1–F5/search/filtering; category empty slots and LEDs;
source-less playback; scroll indicators and limits; reorganization/duplicate
dialogs; compatibility and unresolved-reference recovery; reorder transactions;
tail-preserving bypass requirements; and final hardware usability acceptance.

The next owner-led workspace discussion is DEVICE.
