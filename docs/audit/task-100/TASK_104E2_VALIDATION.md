# Task 104E2 validation

Date: 2026-12-03

## Delivered

The DSP correction applies one post-engine ownership gain to every engine.
Gate release is idempotent and lasts 10 ms; choke lasts 5 ms; PANIC is
immediate. Focused PCM tests cover all eight engines and every cross-engine
choke pairing, including bounded endpoint discontinuity.

The interaction milestone adds a reusable semantic performance-slot descriptor
and production actions for selection, source-owned trigger/release, parameter
editing, initialization, copy and paste. The drum descriptor exposes sixteen
slots and stable Overview/Setup contexts without changing its 224 parameter
identities. SHIFT+pad selects silently, normal pads trigger slots independently
of MIDI mapping, and P1–P8 address Tune, Decay, Body, Tone, Transient, Texture,
Pan and Level. Copy/paste changes destination values, never destination IDs;
MIDI mapping is excluded by default.

## Evidence

The focused drum test validates all engines, exact partition invariance,
semantic triggering after MIDI remapping, contextual page identity, gate and
choke timing, and audible consequences for formerly inert controls. The
production workflow `audio.drum-kit-interaction` passes 34 operations and four
assertions using protocol 1.4 controller input and actual engine PCM.

The final dependency-enabled development build passed 73/73 CTest tests in
5.02 s. ASan/UBSan passed 73/73 serial tests in 51.97 s; running serially
avoided confusing instrumentation overhead with deadlock timeouts. The
separate Slint and production configurations each passed 77/77 tests in 4.33 s
and 4.30 s respectively. The focused declarative workflow passed 34 operations
and four assertions. A clean CMake-installed production tree passed explicit
headless device enumeration with Null audio and ALSA raw-MIDI discovery.

Focused ThreadSanitizer was not run because this repository has no TSan preset
or configured target. The bounded local `nix build path:.#default` and
`nix flake check path:. --no-build` attempts produced no diagnostics before
their 300 s and 180 s limits. The same locked flake, package, installed smoke
and native AArch64 paths passed in the correction revision's CI run.
The separate DSP correction revision passed all three GitHub Actions jobs:
locked x86-64 flake/package plus ASan/UBSan, production Slint plus installed
smoke, and native AArch64 flake/package plus headless smoke. Physical hardware
and subjective listening remain NOT RUN.

The processor object occupies 6,584 bytes. The local mixed-engine benchmark
reported zero deadline overruns in all fifteen tested configurations. At a
256-frame callback its representative medians were 97.242 us for one active
voice, 256.780 us for four, 397.773 us for eight, 372.045 us for sixteen and
325.288 us for the rapid-roll 32-hit admission case. The corresponding peaks
were 114.524, 361.696, 548.394, 513.058 and 589.290 us. Admitted hits are not
equivalent to simultaneously active voices, and these desktop results are not
G10 or N150 guarantees.

## Remaining acceptance

The six listening renders remain executable starting points rather than
installed native kit presets. Complete live recording, overdub, note repeat,
live erase, independent same-position lock PCM, and exhaustive per-engine
TEST-004 spectral workflows remain follow-up acceptance. Stereo kit output
remains the supported routing contract; individual outputs require a general
device multi-output milestone.
