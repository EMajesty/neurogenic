# Recording model

**APPROVED:** Recording configuration is independent of workspace. ARM chooses
recording targets, REC MODE chooses material/configuration, and REC activates.
Targets may combine notes/triggers, pattern automation, pattern or pattern-set
launches into arrangement, arrangement automation and audio capture, with
incompatible combinations prevented.

**PROVISIONAL:** Exact target/source selection and simultaneous limits.

## Transport

**APPROVED:** Stopped + REC enables recording and waits; PLAY while enabled
starts playback and recording; REC while playing starts recording; REC while
playing and recording stops recording without stopping playback; STOP stops
both; REC while stopped and already enabled disables it. Count-in applies when
appropriate. Disabled, waiting and actively recording states are distinct.
Independent sampling/resampling remains available without the sequencer.

Overdub is default; Replace and New Pattern are desired alternatives.
Sessions are undoable transactions. Multi-target recording is not to be called
implemented without verification.

PLAY starts/resumes, STOP stops, PANIC is SHIFT + STOP or double-tap STOP,
SHIFT + TAP configures tempo, SHIFT + CLICK count-in/metronome, SHIFT + QUANT
quantization, and LOOP is a proposed transport-loop toggle.

**PROVISIONAL/OPEN:** stopped STOP semantics, PLAY restart gesture, loop setup,
shifted REC behavior, compatibility matrix and audio-source details.

The existing implementation status remains in
[IMPLEMENTATION_INVENTORY](../IMPLEMENTATION_INVENTORY.md), including its
partial/owner-acceptance limits for recording, looping and resampling.
