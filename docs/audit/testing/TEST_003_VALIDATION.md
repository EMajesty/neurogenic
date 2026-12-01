# TEST-003 validation

TEST-003 adds a bounded `neurogenic.workflow.v1` JSON schema, typed operation
registry, directory discovery/validation CLI and executable workflow library.
It reuses the TEST-001 fixture and TEST-002 peripherals; no production
sequencer, controller action implementation, MIDI router or audio engine is
duplicated.

## Peripheral correction gate

The application and virtual MIDI endpoint now share `MidiApplicationInput`.
It queues each message once through the production MIDI router, resolves the
selected track, uses ordinary sampler/instrument actions, retains source
port/channel/note ownership, releases one endpoint on disconnect, and avoids
local rendering for external-MIDI tracks. Equal pitches from separate endpoints
remain independently owned on the native synth path. Generic-device live-note
ownership remains keyed below this source-aware boundary and is not promoted to
multi-endpoint acceptance.

Controller feedback and delivered-byte traces have configurable bounded
retention with overflow counters. Fault plans validate before transport state
changes, and one rejected decoded frame no longer prevents subsequent bytes
from reaching the production decoder.

Correction commit validation:

- Development CTest: 64/64 passed.
- ASan/UBSan CTest (`detect_leaks=0`, managed ptrace limitation): 64/64 passed.
- Focused TSan peripheral/scenario tests: 2/2 passed.
- Explicit headless device enumeration: passed.
- Nix default build: bounded 180-second diagnostic timed out without output.
- Nix flake evaluation: bounded 120-second diagnostic timed out without output.

## Executable coverage

The commit group contains ten declarative workflows covering project
history/persistence, protocol 1.3 navigation/modifier ownership, protocol 1.4
contextual parameter input, independent MIDI endpoint ownership with PCM,
sequenced synth PCM, deterministic sample import, track mute/solo/arm/PANIC,
native-effect persistence, and granular missing-asset silence/PANIC. The commit
group executes 105 operations and 19 assertions. Extended workflows record blockers without
mislabeling them as accepted features.

Known blockers remain explicit:

- generic device asset binding has no stable application authoring action;
- selected non-default synth controller notes are not retired by protocol
  disconnect; the extended workflow records this demonstrated ownership gap;
- complete live recording/overdub, automation/lock editing and native-effect
  workflows still rely on focused C++ acceptance tests;
- ALSA serial/MIDI transport, generated Slint interaction and physical hardware
  are outside this workflow boundary.

## Final validation

- Development CTest: 66/66 passed in 24.51 seconds.
- ASan/UBSan CTest (`detect_leaks=0`): 66/66 passed in 42.94 seconds.
- Focused TSan scenario/peripheral/declarative tests: 4/4 passed in 6.40
  seconds. GCC emitted the existing libremidi `atomic_thread_fence` support
  warnings while compiling with TSan; the selected tests reported no races.
- Separate Slint CTest: 70/70 passed in 14.90 seconds, including both rendered
  resolutions and the declarative commit group.
- Production CTest: 70/70 passed in 11.79 seconds.
- Installed production tree and explicit headless device enumeration: passed.
- Declarative commit group: 10/10 workflows, 105 operations and 19 assertions
  passed in 0.15 seconds in the development matrix.
- Nix default package build: the managed sandbox could not access the daemon;
  the approved out-of-sandbox retry reached the 180-second bound without
  producing build output and was terminated.
- Nix flake evaluation (`--no-build`): the approved retry likewise reached its
  120-second bound without output and was terminated. No Nix or AArch64 result
  is claimed for the declarative-workflow revision; the preceding correction
  revision's native AArch64 CI job did pass.

Physical acceptance was not run.

GitHub Actions runs 147 (`46660619195`, harness hardening) and 148
(`46667679700`, TEST-002 peripherals) completed successfully. The workflow for
the separate TEST-003 peripheral correction commit (`46675027744`) remains in
progress: its Slint and native AArch64 jobs completed successfully, while the
x86-64 Nix job was building the sanitizer configuration when last observed.
The run is therefore not reported as successful yet.
