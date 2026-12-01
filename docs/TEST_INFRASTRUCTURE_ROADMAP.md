# Testing infrastructure roadmap

The harness will exercise production `ApplicationService`, controller, MIDI,
engine, persistence and generated Slint paths. It must not replace them with a
parallel test-only application. Existing deterministic timeline, device graph,
controller-session, project round-trip, PCM, software-rendered Slint and
process-level appliance fixtures are the starting point.

- **TEST-001 — deterministic scenario runner (implemented).** A virtual clock, reusable
  application/engine projects, bounded event pumping, explicit acknowledgements
  and deterministic teardown.
- **TEST-002 — virtual peripherals (implemented foundation).** Reference Controller V2 and MIDI devices
  drive production input adapters. The finalized controller has P1–P8 at the
  right in two columns/four rows and F1–F8 below the display.
- **TEST-003 — declarative musical workflows (implemented foundation).** A
  bounded versioned JSON schema maps typed steps onto the TEST-001/TEST-002
  production paths. Commit workflows cover project/history, controller,
  MIDI, sequencing, sample import, source-owned disconnect retirement and
  transactional granular asset binding; richer
  recording, automation, effect and frontend workflows remain explicit gaps.
- **TEST-004 — PCM evidence (implemented foundation).** Bounded time-domain,
  FFT, stereo, onset and PCM-difference analysis; capture provenance;
  declarative assertions; reviewed versioned reference descriptions; and a
  short production sampler/synth regression group. Comprehensive effect,
  sequencer and granular reference matrices remain explicit follow-up work.
- **TEST-005 — rendered Slint interaction.** Real generated callbacks,
  software-rendered 1920×1200 and 1024×600 layouts, and reviewed screenshot
  regression artifacts.
- **TEST-006 — seeded fuzzing.** Reproducible action/event sequences, invariant
  checks, failing-seed capture and automated sequence minimization.
- **TEST-007 — interactive virtual controller.** A development controller UI
  plus session recording/replay using the same semantic inputs as hardware.
- **TEST-008 — hardware in the loop.** Owner-operated G10, display, touch,
  audio, MIDI and controller fixtures with explicit physical evidence.
- **TEST-009 — performance, endurance and recovery.** Callback distributions,
  resource pressure, long playback/recording, restart and fault recovery.

Short deterministic scenarios run for every commit. Extended matrices run in
CI; longer fuzz/endurance suites run separately; physical acceptance runs only
on owner hardware. TEST-001 through TEST-004 are the recommended foundation
before Task 104A3 expands the granular instrument.

TEST-001 through TEST-004 are documented in `TEST_HARNESS.md`,
`TEST_VIRTUAL_PERIPHERALS.md` and `TEST_WORKFLOW_FORMAT.md`. Their remaining
former generic device-asset slot blocker is closed for identity-owned sample
requirements. A custom asset browser remains UI follow-up. TEST-004 evidence
and limitations are defined in `TEST_AUDIO_ANALYSIS.md`.
