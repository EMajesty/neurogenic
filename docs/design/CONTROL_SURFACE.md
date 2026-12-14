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

**APPROVED — navigation working mapping:** BACK, ITEM −, ENTER, PAGE −, ITEM +,
PAGE +. PAGE −/+ replace the earlier directional Left/Right responsibility.

**PROVISIONAL:** Exact navigation semantics, shifted functions and printed
legends. Logical inventories do not establish physical placement, protocol IDs
or PCB changes.

## Reconciliation

The historical current profile still lists `page`, `fill`, `repeat` and
directional names in [CURRENT_ASSIGNMENTS](../control-mapping/CURRENT_ASSIGNMENTS.md)
and [PHYSICAL_CONTROLS](../control-mapping/PHYSICAL_CONTROLS.md). Those are
preserved implementation/protocol evidence, not silently rewritten by this
baseline. The owner-approved PAD/MOD inventory is a future design direction.
