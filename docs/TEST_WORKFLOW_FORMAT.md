# Declarative workflow format

TEST-003 defines `neurogenic.workflow.v1`, a bounded JSON format interpreted by
the TEST-001 scenario runner. It is test-only: production appliance targets do
not parse workflow files. Operations delegate to `ApplicationFixture`,
`VirtualReferenceController`, `VirtualMidiEndpoint`, `ApplicationService` and
the real audio engine; the format does not implement a project model,
sequencer, controller action layer or MIDI router.

## Bounds and validation

The runner uses a small schema-owned, test-only JSON reader rather than adding
a second runtime dependency or exposing a general-purpose parser API. It
validates a complete file before constructing an application. A
file is limited to 256 KiB, 16 JSON nesting levels and 1,024 ordered steps.
The reader rejects duplicate keys, malformed escapes and numbers, integer and
floating overflow, unpaired UTF-16 surrogates, and unescaped controls; valid
surrogate pairs are decoded to UTF-8. One advance or PCM capture is limited to
ten minutes at 48 kHz; generated fixtures are limited to one minute. Aggregate
budgets additionally cap processed frames, generated assets, retained PCM,
control/synchronization work, traces, artifacts and wall-clock execution.
Sample rate, block size, callback
partitions, MIDI ports, scalar arguments and stable step IDs are checked.
Unknown schema versions, operations and structural fields fail with a filename,
step index and field path. JSON cannot execute shell commands, load scripts or
evaluate expressions.

Workflow paths used by persistence are resolved below the fixture's private
temporary root. Production commands retain their own descriptor validation.
Expected missing capabilities must be named in `expected_unsupported` and
executed with an `unsupported` step; they are evidence of a blocker, not a
passing implementation claim.

## Document shape

```json
{
  "schema": "neurogenic.workflow.v1",
  "id": "example.synth-note",
  "name": "One MIDI synth note",
  "description": "Production MIDI message to actual PCM",
  "group": "declarative-commit",
  "seed": 42,
  "fixture": {
    "sample_rate": 48000,
    "engine_block_size": 64,
    "callback_partitions": [31, 7, 64]
  },
  "peripherals": {
    "midi": [{"id": "keys", "port": 1}]
  },
  "steps": [
    {"id":"new", "op":"application.command",
     "action":"project.new.v1", "name":"Example"},
    {"id":"connect", "op":"midi.connect", "endpoint":"keys"},
    {"id":"note", "op":"midi.note_on", "endpoint":"keys",
     "channel":0, "note":60, "velocity":100}
  ]
}
```

`application.command` passes scalar arguments to the production action
registry. The trace labels it `application_command`; it is never counted as
controller or MIDI transport evidence.

## Typed operations

- Fixture/control: `control.cycle`, bounded `control.cycles`,
  `publication.cycle`, bounded `publication.cycles`, and `wait.idle`.
- Time/audio: `audio.advance_frames`, `audio.advance_ms`,
  `audio.advance_ticks`, `audio.advance_beats`, `audio.advance_bars`, and
  `audio.capture`.
- Assets/persistence: `asset.generate`, `asset.import`, `project.save`,
  `project.open`, and fresh-application `project.reopen_fresh`.
- Reference Controller V2: `controller.connect`, `disconnect`, `reconnect`,
  `reset`, `press`, `release`, `tap`, `hold`, `rotate`, optional encoder
  `push`, `sync`, and bounded deterministic heartbeat fault delivery.
  Personalities are
  `baseline-1.3`, `push-1.4`, `rgb-1.4`, and `push-rgb-1.4`.
- MIDI messages: endpoint connect/disconnect, `note_on`, `note_off`, `cc`,
  `pitch_bend`, `clock`, `start`, `continue`, and `stop`.
- Assertions: `assert.state`, `assert.audio`, and `assert.midi_output`.

State assertions currently cover stable project/history/track and controller
connection observations plus stable generic-device asset bindings. PCM assertions cover finite output, silence,
non-silence, exact frame count and an explicit RMS range. TEST-004 will add
managed reference audio and spectral evidence.

Controller identities resolve through the same generated Reference Controller
V2 inventory used by TEST-002. The locked layout is eight page buttons above,
F1–F8 below, P1–P8 at right in two columns/four rows, DATA/navigation at left,
editing lower-left, transport lower-right and two rows of eight pads.

`project.open` uses the active fixture's production project-open path;
`project.reopen_fresh` destroys the active fixture, constructs a new
application/engine with the declared configuration, and opens the persisted
project through the same authority. Peripheral adapters are reconstructed but
remain disconnected until an explicit connect step.

## CLI and reproduction

```sh
neurogenic-scenario-runner --workflow tests/scenarios/musical/midi-overlap.json
neurogenic-scenario-runner --workflow-directory tests/scenarios --list-workflows
neurogenic-scenario-runner --workflow-directory tests/scenarios --validate-workflows
neurogenic-scenario-runner --workflow-directory tests/scenarios \
  --group declarative-commit --seed 42 --partitions 31,7,64 \
  --output /tmp/neurogenic-workflows
```

Failures return nonzero and write `neurogenic.workflow-failure.v1` with source
file, stable identity, seed, actual callback partitions and failed operation.
The rerun command is the original `--workflow` invocation plus the recorded
seed and partitions. Peripheral traces remain bounded by TEST-002 retention
limits. TEST-006 may minimize this same typed operation stream; TEST-007 may
record and replay it without creating another execution engine.

## Evidence boundary

Named `audio.capture` steps retain actual engine PCM under the workflow memory
budget. TEST-004 adds windowed metric, onset, FFT, stereo and PCM-comparison
assertions described in `TEST_AUDIO_ANALYSIS.md`. Assertions carry explicit
thresholds and tolerances; the declarative layer performs no implicit time
alignment and does not replace subjective or physical audio acceptance.

JSON MIDI operations exercise production message parsing and selected-track
routing but not ALSA or physical DIN/USB transport. Controller operations
exercise production framing, negotiation, inventory, session and action
dispatch but not physical firmware/electrical behavior. Slint and touch steps
remain TEST-005. Physical acceptance remains TEST-008.
### Successful capture export

`audio.export` writes a named capture as a WAV beneath the selected runner
output directory. `capture` names an earlier `audio.capture`; `path` must be one
relative filename. This is intended for reviewed listening fixtures. It cannot
write an absolute path or traverse directories, and references are never
updated automatically.
