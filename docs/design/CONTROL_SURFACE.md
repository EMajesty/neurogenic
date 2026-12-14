# Control surface

## Status

**APPROVED:** The baseline has an 8-inch 1920 × 1200 touchscreen; eight
workspace buttons above it; eight contextual F-buttons below it; eight
continuous parameter encoders in two columns of four; a separate DATA encoder;
six navigation buttons; ten editing buttons; ten transport/utility buttons;
and sixteen pads in two rows of eight. Pads 1–8 are the bottom row and pads
9–16 the top row. Every screen representation preserves that arrangement.

**APPROVED:** Parameter encoders are not assumed to have push switches.
Independent DATA push remains a possible hardware revision, not a baseline.
Protocol and manufactured facts remain in [PHYSICAL_CONTROLS](../control-mapping/PHYSICAL_CONTROLS.md).

## Logical inventories

**APPROVED — editing:** MUTE, SOLO, ARM, TRACK, BANK, ERASE, UNDO, COPY,
SHIFT, SELECT.

**APPROVED — transport/utility:** CLICK, TAP, QUANT, REC MODE, PAD, MOD, LOOP,
REC, STOP, PLAY. PAD and MOD supersede the earlier proposed FILL and REPEAT
dedicated controls. Fill and note repeat remain accessible contextually or
through performance assignments.

**APPROVED working navigation inventory:** BACK, UP, ENTER, LEFT, DOWN, RIGHT.
UP/DOWN are vertical navigation and LEFT/RIGHT horizontal navigation. SHIFT +
LEFT/RIGHT navigate contextual pages. **PROVISIONAL:** SHIFT + UP/DOWN for
first/last item, exact legends and context exceptions. This supersedes the
earlier ITEM −/+, PAGE −/+ working mapping.

The eight physical parameter encoders are located to the right of the display.
Logical inventories do not establish physical placement, protocol IDs or PCB
changes. Exact printed legends remain **PROVISIONAL**.

## Reconciliation

The historical current profile still lists `page`, `fill`, `repeat` and
directional names in [CURRENT_ASSIGNMENTS](../control-mapping/CURRENT_ASSIGNMENTS.md)
and [PHYSICAL_CONTROLS](../control-mapping/PHYSICAL_CONTROLS.md). Those are
preserved implementation/protocol evidence, not silently rewritten by this
baseline. The owner-approved PAD/MOD inventory is a future design direction.

Pressing a workspace button exits an active control mode and navigates directly.
