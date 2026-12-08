# Task 105E — End-to-end CLAP workflow and practical acceptance

## Implementation

The existing generic device authority remains the only graph/UI path. 105E
adds explicit application actions for CLAP scan and authorization and exposes
their copied inventory in the existing Setup page as a CLAP subview. Results
show plugin name, vendor, stable type ID, availability, trust status and scan
or initialization diagnostics. Scanning is explicitly authorized and invokes
the existing isolated scanner; authorization is a separate explicit action.
No plugin is downloaded, installed, loaded during project restore, or given a
native GUI window.

After authorization, existing Sound and MIX/FX pages insert the registered
generic instrument/effect. Existing parameter snapshots, eight contextual
encoders, stable-ID banking, bounded event admission, project serialization,
missing-device placeholders and quiescent graph reclamation remain shared.

## Deterministic fixture workflow

Added `neurogenic_clap_workflow_tests`. It scans isolated copies of the gain
fixture and fixture instrument through the application CLAP actions, rejects
an unauthorized scan and unknown authorization, authorizes both identities,
checks trusted type/category inventory, inserts the instrument and track
effect through generic device actions, publishes the graph, edits the effect
parameter through the bounded device event path, and admits note-on/note-off
through the normal instrument actions. Exact fixture DSP routing and
sample-offset behavior remain covered by `neurogenic_clap_tests`.

## Commands and results

Development CLAP build, reusing pinned dependency sources already present in
the workstation cache:

```text
cmake -S . -B build/105d-dev -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DNEUROGENIC_FETCH_DEPENDENCIES=ON \
  -DNEUROGENIC_BUILD_TESTS=ON -DNEUROGENIC_ENABLE_CLAP=ON \
  -DFETCHCONTENT_SOURCE_DIR_MINIAUDIO=/home/emaj/git/neurogenic/build/dev/_deps/miniaudio-src \
  -DFETCHCONTENT_SOURCE_DIR_LUA=/home/emaj/git/neurogenic/build/dev/_deps/lua-src \
  -DFETCHCONTENT_SOURCE_DIR_SOL2=/home/emaj/git/neurogenic/build/dev/_deps/sol2-src \
  -DFETCHCONTENT_SOURCE_DIR_LIBREMIDI=/home/emaj/git/neurogenic/build/dev/_deps/libremidi-src
cmake --build build/105d-dev --parallel 4
```

The development build completed successfully after the new workflow target
was configured. The focused serial command was:

```text
ctest --test-dir build/105d-dev --output-on-failure -R '^neurogenic_clap_workflow_tests$'
```

Result: **PASS, 1/1**. The final focused CLAP/lifecycle/controller command
also passed **7/7** serially. The final development CTest command was:

```text
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
```

Result: **PASS, 75/75**. A preliminary four-job run was 74/75 because the
timing-sensitive CLAP scanner test aborted under parallel contention; the
required serial rerun passed.

The explicit headless smoke test was:

```text
env -u LD_LIBRARY_PATH build/105d-dev/neurogenic --headless --list-devices
```

Result: **PASS**. Null audio was selected explicitly; no physical MIDI
endpoints were discovered.

CLAP-disabled validation used `build/105d-native-off` with the same cached
dependency source overrides. Build completed and serial CTest passed
**73/73**. Its preliminary four-job run was 72/73 because the existing preset
test exceeded its timeout under parallel contention; the serial rerun passed.

The sanitizer focused command was:

```text
ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build/105d-sanitize \
  --output-on-failure -R \
  '^(neurogenic_clap_tests|neurogenic_clap_workflow_tests|neurogenic_device_lifecycle_tests|neurogenic_device_parameter_tests)$' \
  --parallel 1
```

Result: **PASS, 4/4**. Leak detection was disabled because the existing CLAP
test-local replacement allocator conflicts with LeakSanitizer, as documented
in the 105D validation report.

Slint compile validation used a separate `build/105e-slint` directory with
cached Slint and Corrosion sources and the same CLAP/dependency settings. The
first attempt correctly stopped when Corrosion was not overridden and network
access was unavailable. With
`-DFETCHCONTENT_SOURCE_DIR_CORROSION=/home/emaj/git/neurogenic/build/slint/_deps/corrosion-src`
the Slint frontend and generated Setup model compiled successfully (warnings
were upstream Slint anonymous-struct and local aggregate-initializer
warnings).

The following checks are owner/environment gates and were not claimed here:

- `nix build` and `nix flake check`: not run for 105E per the request to avoid
  full Nix builds; previous 105D workstation attempts were blocked by the Nix
  daemon socket permission;
- installed third-party CLAP inspection/authorization: no plugin was
  explicitly authorized on this workstation;
- physical audio/MIDI hardware and subjective listening: **NOT RUN**.

## Manual acceptance

1. Build with the CLAP-enabled development preset and place the scanner beside
   the executable. Open Setup → CLAP and press “Scan standard locations”.
2. Select a result and verify name, vendor, stable `clap.<descriptor-id>` type,
   availability, untrusted status and diagnostics. Authorize only a plugin the
   owner has reviewed; verify it changes to trusted/authorized.
3. In SOUND/PRESET, select the authorized instrument for a track. Enter notes
   in the normal sequencer, trigger the track, and confirm audio through the
   selected output. Turn all eight contextual encoders and page/bank through
   parameters beyond the first page; verify names, values, steps and feedback.
4. In MIX/FX, insert the authorized effect on the track, edit its parameters,
   and confirm the effect changes the routed audio.
5. Save, close and reopen the project. Verify plugin identity, type, parameter
   values and opaque state. Do not substitute a similarly named plugin.
6. Temporarily remove or make the plugin unavailable and reopen the project.
   Verify the missing instance and preserved state are visible and the native
   project remains usable. Restore the plugin and verify explicit reauthorization
   is required before instantiation.

Do not treat a successful host test as physical audio acceptance; record the
actual device, plugin version, authorization decision and listening result
separately.
