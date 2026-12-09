# Task 107C validation

## Scope

107C promotes the existing `device.ngd` sidecar and prepared-device graph into
the normal preset application path. Native instruments, native effects and
explicitly trusted CLAP devices can capture stable device identity, authored
parameter values, bounded opaque state and asset references. Application
preparation validates the candidate before publication; an unavailable device,
invalid parameter, missing asset or failed graph preparation leaves the active
graph unchanged. The version-2 sidecar remains readable alongside version 1.

The browser's existing preset detail now includes the generic device identity
when present. No top-level page, native plugin GUI, physical-layout change or
new realtime path was introduced.

## Deterministic evidence

Commands run from the repository root, using the existing dependency-enabled
development build directory and at most four compilation jobs:

```sh
cmake --build build/105d-dev --parallel 4
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
  -R 'neurogenic_(preset|clap_workflow)_tests'
```

Results on 2026-12-09:

- Incremental integrated build: PASS; engine, Slint adapter and application
  targets linked.
- Focused preset/CLAP tests: 2/2 PASS (`neurogenic_preset_tests`,
  `neurogenic_clap_workflow_tests`). The CLAP fixture test covers discovery,
  explicit authorization, instrument/effect admission, trusted CLAP preset
  capture/application, sequenced nonzero rendering, project reopen, opaque
  state and missing-plugin identity preservation.
- Full serial CTest: PASS, 75/75 tests, 17.96 seconds.

The native preset test covers generic drone capture/application, stable state
round-trip, invalid graph publication rollback, legacy preset compatibility and
bounded activation failure. The CLAP test covers trusted capture/application;
untrusted and unavailable identities are rejected or retained without
substitution. Factory drone preset files remain backward-compatible version-1
sidecars and are accepted by the generic parameter-mapping path.

## Drone factory material

Generate the eight factory presets and a metadata manifest locally:

```sh
python3 tools/generate-drone-presets.py \
  "$HOME/.local/share/neurogenic/presets" \
  --manifest /tmp/neurogenic-drone-presets-107c.json
```

The existing offline fixture renderer and numerical analysis remain available
and were run for this revision:

```sh
mkdir -p artifacts/drone-listening
tools/render-drone-listening-fixtures.sh \
  build/105d-dev/neurogenic-scenario-runner artifacts/drone-listening
python3 tools/analyze-drone-wavs.py artifacts/drone-listening
```

The 107C run generated eight 48 kHz, 96,000-frame WAVs. Peak/RMS/DC/stereo
RMS-difference ranges were 0.07023–0.10617, 0.03140–0.04114,
0.00076–0.00797 and 0.00506–0.04080; all samples were finite. The WAV output
is intentionally local/ignored. These deterministic fixture renders are useful
for level and finite-sample checks but are not subjective listening acceptance.
The current renderer exercises the drone graph directly; generic preset
application is covered by `neurogenic_preset_tests`. The eight generated
factory sidecars are version-1 compatible and can be selected through the
normal library path.

## Interactive walkthrough

Launch with the existing development environment (the audio name is
workstation-dependent):

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105d-dev/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

Use BROWSE to select an instrument or FX preset. The detail line reports the
preset category, generic device identity and compatibility/missing-asset state.
Capture the selected track/device with the existing SOUND/PRESET save action;
apply it through the same preset action path. For a CLAP device, scan in
SETUP and authorize it explicitly before instantiation or preset application.

## Required checks and limitations

The following remain separate acceptance gates: physical controller and audio
hardware, subjective listening, installed third-party CLAP plugins, and full
multi-device preset authoring. `nix build path:. --no-link` was unavailable
because the sandbox denied access to `/nix/var/nix/daemon-socket/socket`.
`nix flake check path:.` was interrupted after it did not complete promptly,
and the existing sanitizer build did not finish its incremental target within
the session; sanitizer validation is therefore NOT RUN to completion. The
explicit headless smoke command above passed. No system configuration or
third-party installation was performed.
