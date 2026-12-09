# Task 107E validation

## Scope and implementation

The production `synth.granular.v1` device and its existing prepared-asset,
parameter, modulation, macro and preset authorities were retained. 107E adds
application-level evidence and no replacement DSP or UI page:

- A granular track is created through the normal instrument action, then Cloud
  A and Cloud B receive independent audio sample slots.
- Sequenced notes render each cloud independently and together. Cloud balance,
  density and duration use stable generic parameter actions.
- A performance macro is assigned to `device.700.cloud-balance` and adjusted
  through the existing macro path.
- Generic granular preset capture and transactional application preserve the
  stable device identity, both asset references and parameter values.
- Project save/reopen restores both cloud bindings and renders again. An
  invalid asset assignment is rejected without replacing the active graph, and
  deleting a referenced file leaves the project unresolved rather than silently
  substituting another sample.

The existing Slint Sources view already exposes the two descriptor-owned asset
slots, loaded sample entries and retained-region entries. No physical layout,
owner-authored asset or top-level page was changed.

## Supported Cloud A/B workflows

Persistent assets use the existing `device.asset-assign.v1` action with
`cloud-a.sample` and `cloud-b.sample` and stable SampleManager slot identities.
Recorded/resampled material from 107D can be committed to a sample slot and
assigned through the same path. Retained rolling regions can be assigned with
`device.capture-region-assign.v1`, but those bindings are volatile and must be
committed to the library before project save. Missing or unloaded assets are
rejected for assignment or reported during project restoration; no alternate
asset is selected automatically.

The existing device exposes separate generic banks for overview, Cloud A/B
source and grain controls, voice envelope, and Cloud A/B texture. Stable
identities include `cloud-balance`, source position/scan/freeze, density,
duration, pitch and variation, windows, interpolation, boundary, stereo width,
pan variation, filtering/resonance, scheduling, density/traversal sync and
pitch-scale modes.

## Commands and results

Commands run from the repository root with the existing development build and
at most four compilation jobs:

```sh
cmake --build build/105d-dev --parallel 4 \
  --target neurogenic_workflows neurogenic_slint_adapter
build/105d-dev/neurogenic_workflows granular-dual-cloud
build/105d-dev/neurogenic_workflows all
cmake --build build/105d-dev --parallel 4 --target neurogenic-scenario-runner
tools/render-granular-listening-fixtures.sh \
  build/105d-dev/neurogenic-scenario-runner artifacts/granular-listening-107e
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
  -R 'neurogenic_(granular|live_capture_application|preset|device_registry|device_parameter|device_lifecycle|prepared_transaction|workflows|slint_adapter)'
cmake --build build/105d-dev --parallel 4
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
cmake --build build/105d-sanitize --parallel 4 --target neurogenic_workflows
ASAN_OPTIONS=detect_leaks=0 LSAN_OPTIONS=detect_leaks=0 \
  build/105d-sanitize/neurogenic_workflows granular-dual-cloud
env -u LD_LIBRARY_PATH build/105d-dev/neurogenic --headless --list-devices
```

Results on 2026-12-09:

- Integrated workflow and Slint adapter build: PASS.
- `granular-dual-cloud` application scenario: PASS.
- All seven workflow scenarios: PASS.
- Granular listening workflow renderer: PASS, 47 operations.
- Focused granular/asset/preset/lifecycle selection: PASS, 12/12.
- Full serial development CTest: PASS, 75/75, 18.14 seconds.
- Headless device enumeration: PASS; explicit Null audio and ALSA raw MIDI
  backends were reported with no physical endpoints.
- Sanitizer granular workflow: PASS with leak detection disabled because the
  workstation sandbox causes LeakSanitizer startup failure; ASan/UBSan runtime
  completed the dual-cloud scenario without a diagnostic.

The local ignored demonstration output is:

```text
artifacts/granular-listening-107e/
```

`MANIFEST.json` in that directory links eight generated WAVs to the actual
listening workflow, source slots, device instance and parameter changes. The
files are 48 kHz deterministic fixture renders and are not committed to Git.
Numerical finite/level checks are host evidence only; subjective sound quality
has not been assessed.

## Interactive walkthrough

Launch with the existing development environment:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105d-dev/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

1. In BROWSE/SETUP create or select a track and choose the generic
   `synth.granular.v1` instrument.
2. In SOUND, open Sources, select Cloud A, choose a loaded sample or a
   committed recording, and assign it. Select Cloud B and assign a different
   source; wait for both status entries to become audio-active.
3. Use the existing source/grain banks to adjust position, density, duration,
   pitch, window, stereo and sync controls. Use the contextual encoders and
   parameter banking; no mouse-only plugin UI is required.
4. Add a note or short pattern in the Sequencer and play it. Adjust Cloud
   Balance while running, or assign it to an existing macro and move the macro.
5. Capture/apply a preset through SOUND/PRESET, then save and reopen the
   project. Confirm both Cloud A/B identities remain present before playing.

## Remaining limitations

Direct mutable live-history binding is intentionally not supported; retained
regions must be committed to a persistent sample before save. The current
generic presentation has no dedicated dual-waveform/activity visualization,
and arbitrary older retained-region versions are not catalogued beyond the
bounded active slots. Asset-bearing generic presets retain stable project
sample-slot references; self-contained portable copying of those generic asset
references is not yet a separate browser workflow. Physical controller,
physical audio/MIDI and subjective listening acceptance are NOT RUN.

`nix build path:. --no-link` was unavailable because the sandbox denied access
to `/nix/var/nix/daemon-socket/socket`. `nix flake check path:.` did not
complete promptly in the same environment and was interrupted. These checks
are not replaced by subjective audio claims.
