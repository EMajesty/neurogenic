# Deterministic test harness

TEST-001 provides a test-only C++ support library and
`neurogenic-scenario-runner`. It owns real `AudioEngine`, `SampleManager`,
`TimelineService`, `ApplicationService` and `ControllerSession` instances. It
does not implement alternative project, scheduling, controller-action or DSP
logic. CMake builds it only when tests are enabled, so appliance binaries gain
no dependency on the harness.

TEST-002 hardening validates sample rates, block sizes, callback partitions and
time advances. Generated temporary roots include the process ID and a local
sequence; caller-owned roots are never removed. Project-open callback frames
are counted in audio time and separately exposed as synchronization frames.

## Ownership and isolation

`ApplicationFixture` constructs services in production dependency order and
destroys the controller and sample worker before removing its private temporary
root. Each fixture has independent engine, project, queues, clock state and
filesystem path; multiple fixtures can coexist in one process. Generated WAVs
are imported through `sample.load.v1` and `SampleManager` acknowledgement.

The audit found repeated construction and pumping in `workflow_scenarios`,
timing, controller, navigation, device lifecycle and persistence tests. It also
found repeated temporary WAV writers, callback loops, project-open pump
threads, bounded sample activation loops and PCM energy checks. The new support
library centralizes these without forcing existing focused tests to migrate at
once. Existing offline renderer and process-level appliance fixtures remain
specialized consumers rather than competing harnesses.

## Time semantics

- `advance_frames` is exact audio sample time and accepts regular or irregular
  callback partitions.
- duration conversion floors the accumulated exact rational result and carries
  the fractional frame remainder across calls.
- ticks use the application's published tempo and `ticks_per_quarter`; beats
  and bars delegate to that conversion and the published time signature.
- advancing audio while stopped does not advance musical transport.
- interaction time is derived monotonically from processed audio frames.
- control and publication cycles are explicit and do not advance audio time.

The fixture uses the real engine scheduler. It does not own another musical
clock. A tempo change affects subsequent tick conversion.

## Synchronization

Commands return their production `CommandResult`. `pump_until` alternates a
bounded control cycle, one engine block and a copied application snapshot. Its
timeout includes the condition, revision, pending-history flag and project
error. `wait_for_idle` covers project/history completion. Sample workers use
their existing completion barrier; project open uses a bounded-lived audio
pump because prepared activation still requires callback consumption.

No arbitrary sleep is part of scenario correctness. Future worker APIs should
add explicit barriers rather than increasing scenario timeouts.

## PCM evidence

`PcmCapture` retains actual mono or stereo output and supports exact frame
counts, finite checks, peak, RMS, channel energy, first onset, equality with an
explicit tolerance, and optional IEEE-float WAV export. TEST-004 will add
reference-fixture management and spectral/failure analysis.

Channel energy is sum-of-squares; absolute amplitude sum is separate. Equality
rejects invalid tolerances, non-finite samples and mismatched channel lengths.
WAV export validates sizes and preserves the actual channel count.

## Scenario API and CLI

A scenario is a stable name, group and C++ function receiving
`ScenarioContext`. Structured steps record stable IDs, input boundaries,
arguments, audio/interaction timestamps, transport position, results and
bounded observations. Assertions retain expected and observed values. The
seed, real callback layout and escaped trace form the versioned failure JSON.

```cpp
registry.add({"my-workflow", "commit", [](ScenarioContext &scenario) {
    ApplicationFixture fixture({.seed = scenario.seed});
    scenario.step("create project");
    const auto result = fixture.command("project.new.v1",
        {{"name", std::string("Example")}});
    scenario.require(result.accepted, "new project", "accepted", result.error);
    const auto pcm = fixture.advance_frames(256);
    scenario.require(pcm.finite(), "finite PCM");
}});
```

```sh
neurogenic-scenario-runner --list
neurogenic-scenario-runner --scenario sequencer-timing --seed 42 \
  --output /tmp/neurogenic-scenarios
neurogenic-scenario-runner --group commit --seed 104001
neurogenic-scenario-runner --workflow-directory tests/scenarios \
  --group declarative-commit --seed 42
```

The default output is newline-delimited `neurogenic.scenario-result.v1` JSON.
Failures return nonzero and write compact `neurogenic.scenario-failure.v1`
JSON. WAV output is opt-in. Complete projects and long audio are not copied by
default.

TEST-003 adds bounded `neurogenic.workflow.v1` JSON over this same fixture and
typed operation stream; see `TEST_WORKFLOW_FORMAT.md`. Declarative steps retain
their real application, protocol, MIDI, audio or assertion boundary. Expected
unsupported capabilities are executable blocker records, not passing musical
acceptance claims.

## Input and observation boundaries

Scenarios label direct commands as application-semantic evidence. Controller
navigation uses actual `ControllerSession` gesture/action dispatch, but is not
yet protocol-transport or physical hardware evidence. TEST-002 now adds a
production-framed virtual controller and MIDI platform-message endpoints; see
`TEST_VIRTUAL_PERIPHERALS.md`. Snapshots expose page/focus, modal/modifiers,
selection, transport/recording, authored state, transaction/history state,
parameters, dirty state and controller state; PCM comes only from the engine.

TEST-003A adds `device.asset-assign.v1` and `device.asset-clear.v1` as stable
ApplicationService actions. They resolve a descriptor-owned slot identity,
validate an active project sample, prepare immutable assets, publish the graph,
and enter ordinary history only after activation. Declarative coverage assigns
both granular clouds independently and verifies audible endpoint ownership and
fresh-application restoration. A custom asset browser remains outside the
harness and is not implied by this application-authoring acceptance.

## Extension contracts

TEST-002 adds Reference Controller V2/MIDI transports using the locked layout:
eight page buttons above, F1–F8 below, P1–P8 at right in two columns/four rows,
DATA/navigation at left, editing lower-left, transport lower-right and two rows
of eight pads. TEST-003 parses YAML/JSON into these same scenario steps.
TEST-004 extends `PcmCapture` with rate/frame provenance and bounded analysis;
see `TEST_AUDIO_ANALYSIS.md`. TEST-005 adds rendered Slint drivers; TEST-006
adds seeded generation/minimization; TEST-007 records/replays the same trace;
TEST-008 adds owner-hardware adapters; TEST-009 adds endurance and recovery.
