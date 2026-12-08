# Task 105D — Generic CLAP parameter UI and project persistence

## Implementation

105D uses the existing generic device authority and presentation path. CLAP
parameter metadata is published as `DeviceParameterDescriptor` values, with
stable IDs (`clap.param.<CLAP id>`), module-derived groups, stepped/integer and
read-only semantics, automation flags, normalized/plain conversion, and the
existing eight-control page banking. Sound and FX Slint models consume the
same generic snapshots and controller encoder actions; no native plugin GUI or
new physical layout was added.

CLAP parameter discovery is sorted by stable CLAP ID before runtime indices are
assigned. Authored values are restored on the control thread through CLAP's
bounded parameter flush path before activation. Graph state capture now calls
the prepared processor, preserving current bounded opaque state while keeping
the graph's acknowledged parameter values authoritative. Existing versioned
device envelopes and unknown-device placeholders preserve native projects and
missing plugin instances without substitution.

## Commands and results

Fresh CLAP-enabled development configuration (the first dependency-fetch
attempt could not resolve `github.com`; the existing pinned dependency source
cache was reused with fetch disabled):

```text
cmake -S . -B build/105d-dev -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DNEUROGENIC_FETCH_DEPENDENCIES=OFF \
  -DNEUROGENIC_BUILD_TESTS=ON -DNEUROGENIC_ENABLE_CLAP=ON
cmake --build build/105d-dev --parallel 4
```

Both commands **PASS**; the build completed 219/219 steps.

Focused validation:

```text
ctest --test-dir build/105d-dev --output-on-failure -R \
  'neurogenic_(clap_tests|device_lifecycle_tests|device_parameter_tests|controller_mapping_authoring_tests|interaction_navigation_tests|slint_adapter_tests)'
```

**PASS, 6/6.** The CLAP fixture also verifies stable descriptor identity,
module grouping, authored parameter restoration, instrument/effect routing,
sample-offset events, wrong-thread ownership and bounded state capture.

The generic parameter suite covers eight-encoder banking, stable identity
round-trip, stepped quantization, normalized values, failed event admission,
missing-device preservation, project round-trip, and native graph compatibility.

The first focused run exposed a lifecycle regression in the new capture path:
native processors returned their preparation snapshot and masked graph-admitted
parameter events. The graph now preserves acknowledged parameter values while
accepting processor-owned current/opaque state; the rerun was **6/6 PASS**.

With cached pinned sources enabled, the final development build and full CTest
were run as:

```text
cmake -S . -B build/105d-dev -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DNEUROGENIC_FETCH_DEPENDENCIES=ON \
  -DNEUROGENIC_BUILD_TESTS=ON -DNEUROGENIC_ENABLE_CLAP=ON \
  -DFETCHCONTENT_SOURCE_DIR_MINIAUDIO=/home/emaj/git/neurogenic/build/dev/_deps/miniaudio-src \
  -DFETCHCONTENT_SOURCE_DIR_LUA=/home/emaj/git/neurogenic/build/dev/_deps/lua-src \
  -DFETCHCONTENT_SOURCE_DIR_SOL2=/home/emaj/git/neurogenic/build/dev/_deps/sol2-src \
  -DFETCHCONTENT_SOURCE_DIR_LIBREMIDI=/home/emaj/git/neurogenic/build/dev/_deps/libremidi-src
cmake --build build/105d-dev --parallel 4
ctest --test-dir build/105d-dev --output-on-failure --parallel 4
ctest --test-dir build/105d-dev --output-on-failure -R '^neurogenic_clap_tests$'
```

Build **PASS**. The serial full CTest result is **74/74 PASS**. A concurrent
rerun made the 10-second CLAP fixture timeout under workstation contention;
the isolated rerun passed in 6.73s. This is a test scheduling timeout, not a
source failure.

The CLAP-disabled build used:

```text
cmake -S . -B build/105d-native-off -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DNEUROGENIC_FETCH_DEPENDENCIES=ON \
  -DNEUROGENIC_BUILD_TESTS=ON -DNEUROGENIC_ENABLE_CLAP=OFF \
  -DFETCHCONTENT_SOURCE_DIR_MINIAUDIO=/home/emaj/git/neurogenic/build/dev/_deps/miniaudio-src \
  -DFETCHCONTENT_SOURCE_DIR_LUA=/home/emaj/git/neurogenic/build/dev/_deps/lua-src \
  -DFETCHCONTENT_SOURCE_DIR_SOL2=/home/emaj/git/neurogenic/build/dev/_deps/sol2-src \
  -DFETCHCONTENT_SOURCE_DIR_LIBREMIDI=/home/emaj/git/neurogenic/build/dev/_deps/libremidi-src
cmake --build build/105d-native-off --parallel 4
ctest --test-dir build/105d-native-off --output-on-failure --parallel 4
```

Its full CTest result is **73/73 PASS**.

ASan/UBSan focused validation was configured with
`-DNEUROGENIC_ENABLE_SANITIZERS=ON`, built with `cmake --build
build/105d-sanitize --parallel 4 --target neurogenic_clap_tests
neurogenic_device_lifecycle_tests neurogenic_device_parameter_tests`, and
run with `ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build/105d-sanitize
--output-on-failure --parallel 3 -R
'neurogenic_(clap_tests|device_lifecycle_tests|device_parameter_tests)'`.
It uses `ASAN_OPTIONS=detect_leaks=0` for the
test-local replacement allocator and is **3/3 PASS** for CLAP, lifecycle and
parameter tests. The clean-environment smoke test
`env -u LD_LIBRARY_PATH build/105d-dev/neurogenic --headless --list-devices`
is **PASS** with explicit Null audio and no physical MIDI endpoints.

`nix build` and `nix flake check` were not run in this revision to avoid a
second workstation-wide dependency build; the cached-source CMake checks above
are the available development validation. Physical hardware, physical
audio/MIDI, and subjective listening acceptance are **NOT RUN**.
