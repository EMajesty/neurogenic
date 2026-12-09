# UI interaction contract

This document records the shared shell contract introduced by 109A. It is a
presentation and routing contract; stable semantic actions, device parameter
descriptors and the application interaction/modal services remain authoritative.

## Owner-established physical arrangement

The current `neurogenic-control` specification describes eight workspace/mode
buttons above the display, eight contextual buttons F1–F8 below it, and eight
contextual parameter encoders P1–P8 to the right in two columns of four. DATA,
navigation, editing, transport and sixteen performance pads are separate
controls. DATA is the ninth rotary encoder. There are no eight encoders above
the display.

## Draft interaction principles

- The top strip always has eight destination positions: PERF, SEQ, SAMPL,
  SOUND, MIX, MOD, MACRO and BROWSE.
- While Shift is held, those same positions preview XY, SONG, SLICE, PRESET,
  FX, ROUTE, SCENE and SETUP. Selecting one changes the semantic destination;
  releasing Shift does not undo that selection. The status area continues to
  identify the actual active destination when the primary labels are visible.
- The bottom strip always has eight fixed F1–F8 positions. An unavailable
  assignment is shown disabled as `Unavailable`; positions never collapse.
  F7/F8 are provisionally available for contextual pagination where a page
  provides it, but existing workspace-specific actions remain authoritative.
- The right-hand matrix is the eight contextual parameter assignments in the
  physical P1–P8 order, two columns by four rows. Empty, read-only and
  unavailable assignments retain their cells. Shift makes the same assignment
  fine-adjustable; it is not an implicit second parameter authority.
- Contextual pages publish a name and one-based position/count. Generic device
  pages are selected through the descriptor-owned parameter-page service;
  legacy contexts retain their existing semantic bank behavior.
- Modal overlays own navigation, confirmation, cancellation and contextual
  input. The underlying workspace and strips are dimmed and must not receive
  accidental actions. Closing restores the previous focus and selection.
  PANIC and safety-critical transport actions remain reachable through their
  existing semantic routes.

## Provisional implementation defaults

The shared Slint shell now owns the fixed regions and presentation dimensions,
while `SlintFrontendAdapter`, `resolve_controller_context`,
`DeviceParameterService` and `ApplicationService` own values and mutations.
The existing granular and drum presentations are hosted inside the same shell;
no new top-level page or device parameter authority was added.

## Unresolved design decisions

The exact global and workspace-by-workspace shifted F1–F8 action inventory,
page naming language, LED feedback policy and controller focus choreography
are not owner-approved. The next control-surface mapping exercise is an
explicit design gate before these provisional labels or assignments are
treated as final. Existing dedicated DATA, navigation, edit, transport and
pad controls must be included in that exercise.

Host adapter tests prove semantic equivalence and deterministic state routing;
they do not establish desktop interactive, physical controller or visual
acceptance.
