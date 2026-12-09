# Task 108A validation

## Scope

108A closes the practical device-browser gap without adding a registry, asset
authority or UI page. The existing BROWSE page now has registry-backed
`Devices`, `Instruments`, `Effects` and `Assets` categories. Native descriptors
are shown with display name, type, description, vendor and destination
compatibility. CLAP descriptors and scan results retain explicit external,
trust, availability and authorization-required status. Selecting an available
device continues through the existing `set_track_instrument` and `add_effect`
semantic routes; preparation and graph rollback remain owned by the
application service. Asset entries return to SOUND/SAMPLE so the assignment
destination is explicit.

Preset enumeration now permits filtering by stable device identity as well as
preset name and ID. Existing transactional preset validation/application,
missing-asset feedback, capture, duplicate, delete, relink and portable export
were reused unchanged. The eight 107A drone presets remain the concrete
factory-content acceptance material; their generic application is covered by
the existing preset tests and their normal browser discovery uses the
instrument-preset category.

## Exact commands and results

### 108A-R1 regression isolation — 2026-12-09

The candidate remained unchanged on `task-108a` at
`c175cdd870f15a034aabc98e4eb4dee2282772ca`. The established `build/105d-dev`
tree uses the pinned GCC 15.3.0 compiler, Debug/Ninja, dependency fetching,
CLAP and GUI enabled, and tests enabled—the same dependency-enabled
environment used by 107E.

The candidate was rebuilt and tested with:

```sh
cmake --build build/105d-dev --parallel 4
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
```

Both passed. The full serial suite passed **75/75** in 17.90 seconds,
including all seven tests that failed in the earlier `build/dev` run. The
focused browser/device set was rerun serially:

```sh
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
  -R 'neurogenic_(slint_adapter|device_registry|preset|discovery|clap_workflow|device_parameter)'
```

It passed **7/7**. The browser coverage exercises native instrument/effect
discovery, category filtering, stable identity and display metadata,
compatibility, asset listing, preset filtering, and the semantic browser-open
action in `tests/slint_adapter_tests.cpp`; transactional admission remains
covered by the existing discovery, registry, lifecycle and preset tests.

The integrated frontend was rebuilt in the prescribed Slint tree:

```sh
cmake --build build/105e-slint --target neurogenic_slint --parallel 4
```

It passed with `BUILD_RC=0` and produced `build/105e-slint/neurogenic-slint`
and `build/105e-slint/neurogenic`.

Conclusion: the earlier 68/75 result was a **stale `build/dev` build-tree
failure**, not a 108A or 108A-R1 source regression. This matches the 105C-R1
isolation record: equivalent clean/established dependency-enabled trees passed
while the stale `build/dev` tree failed. No source correction was necessary,
and `build/dev` was not used for this acceptance rerun.

Commands were run from the repository root with no more than four build jobs
and serial CTest execution:

```sh
cmake --build --preset dev -j4
ctest --preset dev -R 'neurogenic_(slint_adapter|device_registry|preset|discovery|clap_workflow|device_parameter)' --output-on-failure --parallel 1
build/dev/neurogenic_slint_adapter_tests
cmake --build --preset dev -j4
ctest --preset dev --output-on-failure --parallel 1
env -u LD_LIBRARY_PATH build/dev/neurogenic --headless --list-devices
cmake --preset sanitize
cmake --build --preset sanitize --target neurogenic_slint_adapter_tests -j4
ASAN_OPTIONS=detect_leaks=0 LSAN_OPTIONS=detect_leaks=0 build/sanitize/neurogenic_slint_adapter_tests
cmake --preset native-off
cmake --build --preset native-off --target neurogenic_device_registry_tests -j4
build/native-off/neurogenic_device_registry_tests
nix build path:. --no-link
nix flake check path:.
```

Results on 2026-12-09:

- Development build: PASS.
- Focused selection: PASS, 7/7.
- `neurogenic_slint_adapter_tests`: PASS.
- Sanitizer adapter test: PASS; LeakSanitizer was disabled as in prior
  validation because this workstation sandbox cannot start its leak runtime.
- CLAP-enabled headless enumeration: PASS; explicit Null audio and ALSA raw
  MIDI were reported, with no physical endpoints.
- CLAP-disabled/native-off device-registry validation: PASS.
- Original full serial CTest in stale `build/dev`: 68/75 passed. The seven
  failures were build-tree artifacts, not candidate regressions:
  `neurogenic_client_independence_tests` (segmentation fault),
  `neurogenic_input_gesture_tests` and `neurogenic_reference_controller_tests`
  (rolling-capture preparation failure),
  `neurogenic_controller_mapping_authoring_tests` and
  `neurogenic_interaction_navigation_tests` (invalid-pointer abort),
  `neurogenic_virtual_peripheral_tests` (stack-smashing abort), and
  `neurogenic_benchmark_schema` (rolling-capture preparation failure during
  the benchmark stream). They all passed in the rebuilt `build/105d-dev` tree
  above; no candidate failure remains.
- `nix build` and `nix flake check`: NOT RUN successfully; both were blocked
  immediately because the workstation sandbox cannot connect to
  `/nix/var/nix/daemon-socket/socket`.
- No screenshot was generated: the renderer-independent adapter coverage is
  available, but this headless validation does not constitute a 1920x1200 or
  small-window interactive acceptance.

## Browser behavior

`BROWSE/SETUP` opens the `Devices` category through the semantic
`device.browser-open.v1` action. `Instruments` and `Effects` filter the same
inventory by destination; `Assets` lists loaded sample slots and retained
captures. Filter text matches display name, stable identity, or (for presets)
device identity. Selecting an unavailable, incompatible, missing or untrusted
entry reports a visible error and never substitutes another device. Native
instrument/effect admission and preset application retain their existing
transactional lifecycle.

## Interactive walkthrough

Launch in the development environment:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105d-dev/neurogenic --frontend slint --audio "PipeWire Sound Server" \
  --no-reopen-last
```

1. Open BROWSE and choose Instruments, Effects, or Devices. Use the keyboard
   navigation and Enter to select; the detail pane reports the destination,
   backend, trust and availability state.
2. Select an instrument for the current track or an effect for the selected FX
   owner. Complete preparation through the normal application acknowledgement.
3. Use SOUND/PRESET or MIX/FX to browse and apply presets. Filter by a preset
   name or stable device identity; the eight generated drone presets are
   available in the instrument preset library when generated into the configured
   preset location.
4. Choose Assets to inspect loaded samples and retained captures, then return
   to SOUND/SAMPLE to make the destination explicit before assigning one.
5. For CLAP, scan only an explicitly authorized location in SETUP. Untrusted
   or unavailable entries are presented as status, not executed.

## Remaining limitations

Interactive desktop acceptance, physical controller/audio/MIDI acceptance,
installed third-party plugin acceptance, 1920x1200/small-window layout review,
and subjective listening remain **NOT RUN**. Asset-browser activation does not
guess a slot or cloud; it deliberately returns to SOUND/SAMPLE. Multi-device
preset authoring remains outside this focused browser pass. The unrelated
full-suite failures listed above also remain to be isolated in a separate
maintenance task.
