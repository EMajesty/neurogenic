# Task 109A validation

## Scope and implementation

109A establishes the shared Slint shell contract without finalizing the
owner's workspace mapping. The shell now has:

- eight destination cells for the primary/Shift alternate sets;
- a fixed eight-position F1–F8 contextual strip, including disabled
  `Unavailable` cells;
- a persistent two-column/four-row P1–P8 parameter matrix;
- visible contextual page name and one-based page position/count;
- explicit PRIMARY versus SHIFT·alternate and SHIFT·FINE feedback;
- existing modal scrim/input ownership and restoration paths retained.

The adapter publishes copied state only. Generic contextual page changes use
the descriptor-owned `DeviceParameterService`; legacy contexts retain their
existing primary/secondary context behavior. No new parameter authority,
physical control, top-level page, audio callback work or plugin GUI was added.

The physical arrangement and provisional/default decisions are recorded in
`docs/UI_INTERACTION_CONTRACT.md`. The exact shifted F1–F8 inventory,
workspace-by-workspace assignments, page naming and LED policy remain an
explicit owner mapping gate.

## Integrated Slint build correction

The prior `build/105e-slint` tree is affected by stale Slint/Cargo byproduct
stamps. Rather than repeating manual archive/link commands, a fresh equivalent
tree was configured with the pinned GCC/Rust toolchains and cached dependency
sources:

```sh
cmake -S . -B build/109a-slint -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DNEUROGENIC_ENABLE_CLAP=ON \
  -DNEUROGENIC_ENABLE_GUI=ON \
  -DNEUROGENIC_ENABLE_SLINT=ON \
  -DNEUROGENIC_FETCH_DEPENDENCIES=ON \
  -DNEUROGENIC_BUILD_TESTS=OFF \
  -DNEUROGENIC_BUILD_SDK_TOOLS=ON \
  -DCMAKE_CXX_COMPILER=/nix/store/1pin5ppvqb4k98yms7xw7xpwb88gilwh-gcc-wrapper-15.3.0/bin/g++ \
  -DFETCHCONTENT_SOURCE_DIR_CORROSION=$PWD/build/slint/_deps/corrosion-src \
  -DFETCHCONTENT_SOURCE_DIR_SLINT=$PWD/build/slint/_deps/slint-src \
  -DFETCHCONTENT_SOURCE_DIR_MINIAUDIO=$PWD/build/dev/_deps/miniaudio-src \
  -DFETCHCONTENT_SOURCE_DIR_LIBREMIDI=$PWD/build/dev/_deps/libremidi-src \
  -DFETCHCONTENT_SOURCE_DIR_LUA=$PWD/build/dev/_deps/lua-src \
  -DFETCHCONTENT_SOURCE_DIR_SOL2=$PWD/build/dev/_deps/sol2-src
cmake --build build/109a-slint --parallel 4
```

PASS. The fresh tree completed the initial 145-step build and the subsequent
incremental 12-step rebuild after the 109A source changes. Both
`build/109a-slint/neurogenic-slint` and the regular `neurogenic` executable
linked from the current source. No manual linker command was used for 109A.

The existing AGENTS.md workflow was verified: `build/105d-dev` is the
dependency-enabled development tree, `build/105e-slint` is the established
Slint tree, `build/105d-sanitize` is the sanitizer tree, and a fresh equivalent
tree is used when an established tree is invalid. The stale `build/dev` tree
was not used for acceptance.

## Exact validation results

Development build:

```sh
cmake --build build/105d-dev --parallel 4
```

PASS.

Full serial CTest:

```sh
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
```

PASS: **75/75**, 17.95 seconds.

Focused shared-shell/controller/presentation test:

```sh
build/105d-dev/neurogenic_slint_adapter_tests
```

PASS: `neurogenic.slint-adapter-tests.v1 passed`. Coverage includes fixed
model dimensions, eight primary/alternate destinations, Shift press/release,
granular/drum presentation regression, stable generic page pagination,
parameter/context bank state, desktop semantic routes and focus-loss cleanup.

Sanitizer check:

```sh
cmake --build build/105d-sanitize \
  --target neurogenic_slint_adapter_tests --parallel 4
ASAN_OPTIONS=detect_leaks=0 LSAN_OPTIONS=detect_leaks=0 \
  build/105d-sanitize/neurogenic_slint_adapter_tests
```

PASS. LeakSanitizer remains disabled because the workstation leak runtime
cannot start; AddressSanitizer/UndefinedBehaviorSanitizer execution passed.

Headless device-enumeration smoke test:

```sh
env -u LD_LIBRARY_PATH build/105d-dev/neurogenic --headless --list-devices
```

PASS. The environment reports explicit Null audio, ALSA 1.2.15.3 linkage and
ALSA raw MIDI with no discovered physical devices.

The repository policy also calls for `nix build` and `nix flake check`; those
were not run in the restricted Codex sandbox. No system configuration or full
Nix build was attempted.

## Screenshots and owner launch

The conditional renderer-independent screenshot hook exists inside the
generated interaction-test path, but the normal `neurogenic-slint` CLI does
not expose an interaction-test or screenshot option. No screenshots were
generated, so visual acceptance is **NOT RUN**. An owner/developer can enable
the existing test hook and capture normal, Shift and modal states at 1920x1200
and 1280x800, or run the frontend in a graphical session with:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/109a-slint/neurogenic-slint --width 1920 --height 1200
```

Resize to 1280x800 for the second view. This is an owner-run procedure, not
evidence of interactive acceptance.

Physical controller, physical audio/MIDI, interactive desktop and subjective
listening acceptance are **NOT RUN**.
