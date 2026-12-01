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

The second logical change adds `VirtualReferenceController` and
`VirtualMidiEndpoint`. The controller wrapper uses production framing, decoding,
host negotiation, inventory, ControllerSession dispatch and feedback. The MIDI
wrapper injects messages through the production `MidiMapper` at the
platform-backend message boundary and observes the production output scheduler.

Focused deterministic coverage includes baseline 1.3 negotiation, independent
1.4 push/RGB capabilities, production page dispatch, LED_RENDER feedback,
fragmented stale-generation rejection, corrupt CRC rejection, two logical MIDI
sources, disconnect/reconnect, note-on velocity zero, external clock Start/Clock/
Stop and invalid message rejection.

The deterministic suite does not claim PTY serial, ALSA virtual-port or physical
USB/MIDI acceptance. NEUROGENIC's platform MIDI adapters receive messages from
libremidi rather than owning an additional byte-stream parser, so the injection
boundary is stated explicitly.

Fault injection found that `ControllerHost::receive()` returned success for an
unknown message enum. The host now rejects unsupported controller input message
types and increments its bounded dropped-input diagnostic. The regression also
covers invalid payload lengths, duplicate sequences, sequence gaps, stale
generations, reset/reconnect generation changes and bounded feedback-queue
convergence.

The peripheral CTest group contains 12 short named scenarios corresponding to
controller cases A–G and MIDI cases H–L. The two-endpoint equal-pitch scenario
uses the production `MidiMapper` note path and verifies that releasing the first
source leaves the second voice audible. The controller disconnect scenario
pumps the pending production release command and verifies eventual voice
retirement.

CI runs 145 (Task 104A2) and 146 (TEST-001) completed successfully. For the
hardening commit, the Slint and native AArch64 jobs completed successfully and
the x86/Nix job completed its locked flake, package, closure and headless-smoke
steps successfully; its sanitizer build was still running when last inspected.
The workflow as a whole was therefore still in progress and is not reported as
green.

## Final local matrix

- Dependency-enabled development CTest: **64/64 passed** (10.71 s).
- ASan/UBSan CTest: **64/64 passed** (38.62 s) with
  `ASAN_OPTIONS=detect_leaks=0`; unrestricted LeakSanitizer remains unavailable
  under the managed ptrace runner.
- Focused ThreadSanitizer peripheral scenarios and adapter tests: **2/2
  passed** (2.98 s), with no TSan diagnostic.
- Separate Slint CTest: **68/68 passed** (19.73 s), including generated
  frontend and software-rendered coverage.
- Production CTest: **68/68 passed** (11.98 s).
- The short peripheral scenario group is **12/12 passed** and takes 0.09 s in
  the development build; it requires no display, ALSA endpoint or controller.
- A CMake-installed production tree passed headless device enumeration and the
  installed protocol 1.3 simulator with `LD_LIBRARY_PATH` removed. Protocol
  1.4 is covered by the dedicated production CTest executable; diagnostics has
  no separate `--controller-v2-14-self-test` option.
- `timeout 180s nix build path:.#default --no-link
  --print-build-logs` and `timeout 120s nix flake check path:. --no-build
  --print-build-logs` both connected to the daemon but emitted no output before
  exiting 124. Local default/KMS/flake/AArch64 validation is **INCOMPLETE**, not
  passing. The preceding hardening CI revision did complete locked x86 flake,
  package and native AArch64 checks successfully.

The deterministic suite does not yet include a pseudo-terminal serial adapter,
an ALSA virtual endpoint, transport-delay scheduling, or long-running pressure
stress. Those are environment-dependent/extended groups rather than evidence
claimed by this commit.
