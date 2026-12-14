# Interaction model

## Shared shell

**APPROVED:** Every workspace uses a persistent eight-position workspace strip,
an eight-position contextual F-button strip, and a fixed two-column by
four-row parameter matrix. Slots show names, values, units and relevant
indicators; unavailable slots and disabled buttons remain in place. Contextual
pages have names and position indicators. PAGE −/+ navigate contextual pages,
leaving all eight F-buttons available to the page. SHIFT previews alternate
workspace destinations, and selecting one leaves it active after release.
Touch and physical controls operate on the same application state.

**PROVISIONAL:** SHIFT plus encoder adjustment is finer adjustment of the same
parameter, not an unrelated hidden bank.

## Modes and dialogs

**APPROVED:** MUTE, SOLO, ARM, TRACK, BANK and PAD use momentary/latched
behavior where applicable: press enters, hold/release restores, tap latches,
the same mode or BACK exits, and another mode switches directly. A target pad
while holding establishes momentary use immediately. Releases must not create
secondary actions, and the previous context is restored. Modes use
differentiated full-screen content and retain the destination strip.

Modal dialogs dim/desaturate, capture relevant input and restore context;
global transport and emergency PANIC are not unnecessarily blocked.
Nonmodal notifications do not interrupt editing or performance.

## Pads, banks and MOD

**APPROVED:** Pad roles belong to workspaces. Each workspace has a default;
PAD selects relevant alternatives; workspace changes restore the destination
default; contextual pages normally preserve the role; temporary modes restore
it. There is no permanently independent global musical pad mode.

**APPROVED:** Banks are context-specific collections. Tracks, pattern slots,
sequencer steps, sample slots and performance assignments have separate
namespaces and remembered selections. BANK chooses the active context's
collection; track mode entered from PERF uses track banks. Track, bank, page and
pad-role selection remain distinct.

**APPROVED:** MOD is destination-first modulation assignment without requiring
the MOD workspace. **PROVISIONAL:** tap inspects the focused parameter; hold
MOD plus encoder or parameter touch selects a destination without changing its
value, then an assignment view selects/creates a source and route before
returning. Shift + MOD remains open.

## Implementation boundary

The copied-state and service ownership described by [ARCHITECTURE](../ARCHITECTURE.md)
remain authoritative. The current shell and resolver are recorded as evidence
in [WORKSPACE_FUNCTIONALITY](../control-mapping/WORKSPACE_FUNCTIONALITY.md),
not as proof that every approved gesture exists.
