# TEST-002 validation

## Harness-hardening gate

The first logical TEST-002 change hardens TEST-001 before adding virtual
peripherals. It validates fixture dimensions and advancement, makes generated
temporary roots process-unique, preserves caller-owned roots, rejects invalid
controller construction, accounts for callback frames consumed during project
open, corrects PCM energy and mono/stereo WAV handling, and emits structured
failure records with JSON control-character escaping.

`neurogenic_scenario_harness_tests` deliberately creates a failure artifact
using irregular callback partitions and unusual strings. It also covers zero
partitions, invalid time, bounded advancement, finite PCM comparison, channel
lengths and energy semantics.

The project-open path still needs a short callback pump while the synchronous
production command awaits prepared activation. Those frames are now observable
as synchronization frames. A dedicated production callback-consumption barrier
would remove the remaining worker scheduling dependency.

## Validation record

- Dependency-enabled development build: completed.
- Development CTest: 62/62 passed.
- Focused scenario/harness tests: 2/2 passed.
- ASan/UBSan: 62/62 passed with `ASAN_OPTIONS=detect_leaks=0`. The unrestricted
  run could not execute LeakSanitizer because the managed environment runs
  processes under ptrace; this is an environment limitation, not a passing
  leak check.
- `nix build path:. --no-link --print-build-logs`: daemon access succeeded but
  produced no output before the bounded 180-second timeout.
- `nix flake check path:. --no-build --print-build-logs`: likewise produced no
  output before its bounded 120-second timeout. Neither check is reported as
  passing.
- Development headless device enumeration: passed with explicit Null audio and
  ALSA raw-MIDI discovery (no physical endpoints in the test environment).
- Installed package and final CI results: pending at this intermediate gate.
- CI run 146: Slint and native AArch64 jobs passed; the x86/Nix job remained in
  progress when inspected.

## Peripheral gate

The production-protocol Reference Controller V2 and MIDI adapters, fault
injection, LED observations and scenarios A–L are not claimed by this
intermediate hardening record.
