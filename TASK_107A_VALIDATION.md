# Task 107A validation

## Audit and implementation

`synth.drone.v1` already provided eight bounded pitched voices plus one
continuous voice, three oscillators (sine/triangle/PolyBLEP saw), phase and
ring interaction, oscillator coupling, fold/drive, six TPT resonator states,
seeded smooth-random motion, stereo decorrelation, envelopes, live continuous
pitch, mute/solo through the graph and explicit PANIC latching. Its concrete
limitation was that the resonator bank followed the same motion clock as pitch,
so long-held notes could settle into static spectral bands.

107A keeps all 40 stable parameter IDs and adds a voice-local resonator phase.
The phase is deterministic, bounded and independent of the pitch LFO; its
small motion depth is controlled by the existing `motion` and `resonance`
controls. No callback allocation, locking, I/O or owning destruction was
introduced. The preset library now supports an optional backward-compatible
`device.ngd` sidecar containing a stable native device type and parameter IDs.

Eight factory directions are defined by `tools/generate-drone-presets.py` and
listed in [DRONE_FACTORY_PRESETS.md](docs/DRONE_FACTORY_PRESETS.md). Install
them locally with:

```sh
python3 tools/generate-drone-presets.py \
  "$HOME/.local/share/neurogenic/presets" \
  --manifest /tmp/neurogenic-drone-presets.json
```

## Commands and results

Commands run on 2026-12-09 from `task-107a`:

```sh
cmake --build build/105d-dev --parallel 4 \
  --target neurogenic_drone_tests neurogenic_preset_tests neurogenic
build/105d-dev/neurogenic_drone_tests
build/105d-dev/neurogenic_preset_tests
```

Results:

- Development targets: PASS; integrated executable and Slint adapter linked.
- `neurogenic_drone_tests`: PASS, including stable-ID inventory, continuous and
  pitched operation, PANIC/restart, partition determinism, extremes, and the
  new independent-resonator-motion regression.
- `neurogenic_preset_tests`: PASS, including generic `synth.drone.v1` sidecar
  round-trip, legacy synth/sample/effect round-trips and failed-save rollback.

The full serial CTest suite passed: 75/75 tests in 17.74 seconds with
`ctest --test-dir build/105d-dev --output-on-failure --parallel 1`. The
integrated development executable was built with `--parallel 4`. Physical
controller/audio and subjective listening acceptance are **NOT RUN**.

The available sanitizer build also passed both focused tests with
`ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1`. The default
LeakSanitizer invocation aborts before the test under this workstation's
tracing wrapper with its standard ptrace diagnostic.

## Offline demonstrations

The existing deterministic drone listening workflow remains the rendering
entry point. Render locally into the ignored output directory:

```sh
mkdir -p artifacts/drone-listening
tools/render-drone-listening-fixtures.sh \
  build/105d-dev/neurogenic-scenario-runner artifacts/drone-listening
python3 tools/analyze-drone-wavs.py artifacts/drone-listening
```

The workflow passed with 40 operations and generated eight 48 kHz, 96,000-
frame float WAVs. Peak/RMS/DC/stereo RMS-difference ranges were respectively
0.0702–0.1062, 0.0314–0.0412, 0.00076–0.00797 and 0.00505–0.0408. All
samples were finite. The generated WAVs are intentionally not committed; these
measurements do not substitute for owner listening.

Launch Neurogenic from the development environment with:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105d-dev/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

The exact audio name is workstation-dependent; selecting Null audio is useful
for headless tests but is not physical audio acceptance.

## Required environment checks

`env -u LD_LIBRARY_PATH build/105d-dev/neurogenic --headless --list-devices`
passed, selecting explicit Null audio and enumerating the ALSA raw-MIDI
backend with no physical endpoints. `nix build path:. --no-link` was **NOT
AVAILABLE** because this sandbox denied access to `/nix/var/nix/daemon-socket`.
`nix flake check path:.` was started but did not complete within the session
and was interrupted; it is therefore **NOT RUN to completion**. No full
sanitizer CTest run was performed. No system configuration or third-party
plugin installation was performed.
