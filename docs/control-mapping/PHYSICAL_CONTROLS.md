# Physical control inventory

The owner-approved future control-surface direction is recorded in
[`../design/CONTROL_SURFACE.md`](../design/CONTROL_SURFACE.md). This document
continues to preserve manufactured and protocol facts and observed current
identities; it is not rewritten by that design baseline.

## Evidence and revision

This inventory uses `neurogenic-control` commit
`6f13cb0c07ce023ca4e135d0618a757fb80734a0` on `main`, inspected 2026-12-11.
The repository worktree had unrelated generated Gerber/submodule changes; no
hardware files were changed. The normative sources are its
`hardware/manifest.json`, `docs/PROTOCOL_BASELINE_AUDIT.md`,
`docs/HARDWARE_REVISION.md`, `docs/REFERENCE_CANDIDATE_MAPPING.md`,
`protocol/upstream/controller_v2_wire.h` and
`firmware/generated/hardware_manifest.hpp`.

## Totals

| Count | Meaning | Status |
|---:|---|---|
| 67 | Protocol 1.3 logical controls: 58 buttons + 9 relative encoders | Mandatory baseline |
| 58 | Physical buttons: 42 non-pad + 16 pad switches | Manufactured inventory |
| 9 | Rotary encoders: P1–P8 plus DATA | Mandatory baseline |
| 8 | P1–P8 encoder push switches | Optional/revision-dependent; not in baseline protocol |
| 8 | Encoder RGB destinations | Optional output namespace; not baseline input inventory |
| 58 | Addressable button RGB destinations | Hardware output inventory |

The 58 buttons are 8 workspace + 8 contextual + 10 edit + 10 transport + 6
navigation + 16 pads. The DATA shaft push is the existing navigation Enter
source and must not be counted a second time.

## Baseline controls

| Physical group | Position/order | Protocol identity | Wire IDs | Events/feedback | Current semantic route |
|---|---|---|---|---|---|
| Workspace/mode | Above display, left-to-right 1–8 | `page.1`…`page.8` | `0x0110`…`0x0117` | press/release, RGB | `reference-page`; primary/shifted destinations in `reference_controller.cpp` |
| Contextual | Below display F1–F8, left-to-right | `function.1`…`function.8` | `0x0118`…`0x011f` | press/release, RGB | `context-button`; page resolver supplies action |
| Parameter encoders | Right of display, two columns of four, P1–P8 | `parameter.1`…`parameter.8` | `0x0120`…`0x0127` | signed relative delta, parameter feedback | `context-encoder`; Shift is fine adjustment |
| DATA | Separate rotary/navigation control | `data` | `0x0128` | signed relative delta; shaft push is Enter | `focus-data`; no competing parameter authority |
| Navigation | Separate cluster: Back, Up, Enter, Left, Down, Right | `navigation.back/up/enter/left/down/right` | `0x0130`…`0x0135` | press/release, RGB | focus, page, confirm/cancel/root |
| Editing | Separate 2×5 module, current candidate SW1–SW10 | `edit.mute/solo/arm/track/page/erase/undo/copy/shift/select` | `0x0140`…`0x0149` | press/release, RGB | dedicated edit/modifier routes |
| Transport | Separate 2×5 module, current candidate SW1–SW10 | `transport.click/tap/quant/record-mode/fill/repeat/loop/record/stop/play` | `0x0150`…`0x0159` | press/release, RGB | transport/performance routes |
| Pads | Sixteen performance pads, B1–B16 | `pad.1`…`pad.16` | `0x0100`…`0x010f` | held press/release, RGB is separately wired | performance, steps, samples, slices or device slots by context |

The protocol wire IDs and names are stable. Board scan bits, RGB pixel order,
module port assignment and pad LED pairing remain hardware bring-up evidence,
not host semantic identities.

## Optional controls and capabilities

The manufactured design includes `parameter.1.push`…`parameter.8.push` as
possible independent inputs (`0x0160`…`0x0167` proposed/negotiated in protocol
1.4) and eight encoder RGB destinations. They have no default semantic action
in the current profile. Protocol 1.3 suppresses them. The Reference Controller
V2 host must not alias them to rotation or existing buttons.

LED output supports RGB, brightness and off/steady/dim/blink/pulse modes. The
current host computes semantic colors and the controller applies electrical
calibration. Final LED policy is an owner mapping decision.

## Current profile evidence

`src/application/reference_controller.cpp::reference_controller_v2_descriptor`
declares the host descriptor and `reference_controller_v2_profile` binds the
baseline controls to semantic actions. `include/neurogenic/controller_v2_wire.h`
is the host-side copy of the stable wire identities. The candidate cable map
in the hardware repository is explicitly not an approved physical assignment;
no mapping decision is made here.
