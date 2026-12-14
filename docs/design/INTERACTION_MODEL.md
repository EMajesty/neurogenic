# Interaction model

## Shared shell

**APPROVED:** Every workspace uses a persistent eight-position workspace strip
and eight-position contextual F-button strip. Two standard layouts are
available: full-width content with no matrix when it has no meaningful purpose,
and parameter layout with the matrix on the right. The parameter matrix is two
columns by four rows; when present, unavailable slots retain their positions.
Full-width is suitable for structural editing, browsing, navigation and
overview; encoders may be inactive. Do not invent assignments to fill them.
Exact transitions are workspace-specific.

Contextual pages have names and position indicators. SHIFT + LEFT/RIGHT
navigates contextual pages while preserving all eight F-buttons for page
actions. SHIFT previews alternate workspace destinations, and selecting one
leaves it active after release. Touch and physical controls operate on the same
application state.

**PROVISIONAL:** SHIFT plus encoder adjustment is finer adjustment of the same
parameter, not an unrelated hidden bank.

**APPROVED working navigation:** UP/DOWN navigate vertically, LEFT/RIGHT
horizontally, ENTER activates/confirms, BACK returns/cancels, and DATA provides
contextual scrolling/navigation/value adjustment. SHIFT + UP/DOWN for
first/last item is **PROVISIONAL**. This supersedes the earlier ITEM/PAGE
mapping.

## Modes and dialogs

**APPROVED:** MUTE, SOLO, ARM, TRACK, BANK and PAD use momentary/latched
behavior where applicable: press enters, hold/release restores, tap latches,
the same mode or BACK exits, and another mode switches directly. A target pad
while holding establishes momentary use immediately. Releases must not create
secondary actions, and the previous context is restored. Modes use
differentiated full-screen content and retain the destination strip.

Pressing a workspace button exits an active control mode and navigates directly.

## Reusable browser confirmation

**APPROVED where meaningful:** browsers use F6 for Cancel, F7 for the ordinary
confirmation and F8 for confirmation plus edit, with context labels such as
Add/Add & Edit or Replace/Replace & Edit. BACK is Cancel and ENTER is the
ordinary confirmation, never Confirm & Edit. This convention is not forced into
browsers where the distinction has no meaning.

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

Exiting SELECT mode preserves the selected objects.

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
