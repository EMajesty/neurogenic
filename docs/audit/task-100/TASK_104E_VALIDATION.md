# Task 104E validation

Date: 2026-12-03

## Delivered milestone

`synth.drums.v1` registers a 16-slot, eight-engine, 32-voice native percussion
instrument. It uses the common prepared lifecycle, identity-owned parameter
state, ordinary timed events, source-aware gate release, deterministic choke
and stealing, generic presentation, project persistence and normal stereo
routing. The separate drone correction commit replaces the resonator with a
stable TPT topology, adds bounded phase accumulation, smoothing, live
continuous pitch and fade/latch corrections.

Focused deterministic evidence covers every engine, exact callback-partition
equivalence, finite output, velocity, hard pan, choke, PANIC and 224-value
state capture. `audio.drum-musical` adds ordinary application insertion,
production MIDI messages, authored parameter editing, actual PCM, fresh-engine
save/reopen and PANIC. It executes 36 operations and 10 assertions.

## Validation results

The dependency-enabled development suite passed 73/73 in 15.39 seconds. The
separate Slint and production suites each passed 77/77 in 17.56 and 14.13
seconds respectively. The production audio workflow executed 36 operations and
10 assertions. A clean installed production tree passed headless device/audio/
MIDI enumeration. The focused ASan/UBSan matrix passed 6/6 plus a direct drum
test. The full sanitizer run is not reported as passing: LeakSanitizer cannot
operate under the managed ptrace wrapper, and with leak checking disabled the
existing 10/30-second Slint/workflow CTest limits expired under instrumentation.

The bounded Nix default build (180 seconds) and evaluation-only flake check
(120 seconds) made no diagnostic progress and were interrupted by their
timeouts. At the time of review, CI run 46962553157 for the Task 104D baseline
had successful Slint and native AArch64 jobs while its sanitizer job remained
in progress; correction run 46967898027 had successful Slint and unfinished
Nix/AArch64 jobs. No in-progress workflow is claimed successful. Physical
hardware and subjective listening are not run.

The standalone desktop drum benchmark measured a 6,584-byte processor and zero
deadline overruns in all 15 configurations. Across 64/128/256-frame blocks and
1/4/8/16/32 admitted hits, medians ranged 25.4–303.6 microseconds, p95 ranged
43.3–355.4 microseconds and peaks ranged 47.4–479.1 microseconds. Tail expiry
means this short retrigger benchmark is not an equal-active-voice scaling law,
and desktop results are not G10/N150 guarantees.

## Honest remaining acceptance

The production synthesis foundation and generic editing path are complete, but
a dedicated contextual selected-slot overview, copy/initialize actions,
controller LED slot feedback, complete sequencer/live-record/overdub workflows,
installed factory preset packages, multi-output routing, and exhaustive
per-engine TEST-004 spectral assertions remain follow-up work. The listening
workflow provides reproducible evidence but is not owner listening acceptance.
