# Task 108C validation

## Scope

108C adds a dedicated native drum-kit presentation inside the existing SOUND
workflow. It reuses `synth.drums.v1`, its 16 stable semantic performance
slots, descriptor-owned parameter pages and existing controller actions. No
new kit model, serialization format, page or physical control was introduced.

The presentation shows all sixteen slots with stable slot labels, current
engine name, mute/choke status and availability. Selecting a slot uses the
existing `device.instance-select.v1` and `device.parameter-page-select.v1`
actions. The parameter list is filtered to the selected slot's stable
`slot-NN-*` destinations, while the full generic descriptor remains available
to automation, locks, modulation, macros, scenes and presets. Pad audition is
exercised through the existing performance-slot semantic actions.

No active-voice meter or animation was added. The engine does not publish such
telemetry and the presentation does not fabricate it. Engine names come from
the descriptor's enumeration labels; mute and choke values come from the
authored parameter snapshot.

## 108B integrated-link correction

The starting 108B source was clean at `df83a42c9c8fd8cb7393f602c612f21c75244257`.
The previous `build/105e-slint` failure was not a source or linker defect.
`ninja -d explain` showed stale Cargo/byproduct stamp targets repeatedly
rebuilding the pinned Slint compiler and runtime copy steps. The existing
executables remained at their old timestamps.

After the dependency byproducts were regenerated, the generated Slint C++ and
frontend objects were compiled with the pinned GCC 15.3.0 toolchain. The
normal Ninja wrapper continued to re-enter the stale byproduct step, so the
final archive and link were completed using the exact commands/toolchain from
the generated Ninja rules. This produced a new executable rather than relying
on the old binary:

```sh
/nix/store/1pin5ppvqb4k98yms7xw7xpwb88gilwh-gcc-wrapper-15.3.0/bin/g++ \
  -g -Wl,--dependency-file=CMakeFiles/neurogenic_slint.dir/link.d \
  CMakeFiles/neurogenic_slint.dir/apps/neurogenic_slint.cpp.o \
  -o neurogenic-slint \
  -L/home/emaj/git/neurogenic/build/105e-slint/_deps/slint-build \
  -Wl,-rpath,/home/emaj/git/neurogenic/build/105e-slint/_deps/slint-build: \
  libneurogenic_slint_frontend.a libneurogenic_slint_adapter.a \
  libneurogenic_engine.a libneurogenic_granular.a libneurogenic_miniaudio.a \
  -lpthread liblua_static.a -ldl -lm -lslint_cpp -Wl,--no-as-needed \
  /nix/store/d4q2343h3kyxwsg703ivll3gjf4chzam-libxkbcommon-1.13.1/lib/libxkbcommon-x11.so \
  -Wl,--as-needed
```

The resulting `build/105e-slint/neurogenic-slint` timestamp advanced to
2026-12-09 21:32 and the linked archive contains the current `SoundDrumSlot`
model symbols. The executable also retains the 108B granular strings. The
regular `build/105e-slint/neurogenic` target linked successfully through
Ninja before the 108C source changes.

## Exact validation commands and results

The dependency-enabled development tree is `build/105d-dev` (CLAP ON,
Debug/Ninja, GCC 15.3.0). Compilation was limited to four jobs and CTest was
serial.

```sh
cmake --build build/105d-dev --parallel 4
```

PASS.

Focused drum/presentation validation:

```sh
ctest --test-dir build/105d-dev --output-on-failure --parallel 1 \
  -R 'neurogenic_(slint_adapter|drum|device_registry|device_parameter|granular)'
```

PASS: **6/6**.

The focused adapter test covers the 16-slot inventory, Kick engine label,
selected-slot filtering to `slot-08-*`, semantic pad audition/release,
granular presentation regression and generic presentation behavior.

```sh
build/105d-dev/neurogenic_slint_adapter_tests
```

PASS: `neurogenic.slint-adapter-tests.v1 passed`.

Full development suite:

```sh
ctest --test-dir build/105d-dev --output-on-failure --parallel 1
```

PASS: **75/75**, 17.63 seconds.

Focused sanitizer validation:

```sh
cmake --build build/105d-sanitize \
  --target neurogenic_slint_adapter_tests --parallel 4
ASAN_OPTIONS=detect_leaks=0 LSAN_OPTIONS=detect_leaks=0 \
  build/105d-sanitize/neurogenic_slint_adapter_tests
```

PASS. LeakSanitizer was disabled because this workstation environment cannot
start its leak runtime, consistent with prior milestone validation.

Integrated Slint compilation/linking used `build/105e-slint`. Generated Slint
sources and `src/ui/slint_frontend.cpp` compiled, and the final
`neurogenic-slint` executable linked as documented above. `build/105e-slint`
has tests disabled, so renderer-independent screenshot targets were not
configured there.

The headless smoke check remains available and reports the explicit Null audio
and ALSA raw-MIDI backends:

```sh
env -u LD_LIBRARY_PATH build/105d-dev/neurogenic --headless --list-devices
```

Nix build and flake checks were not run in the restricted sandbox, as required
by the task constraints.

## Screenshots and owner launch

No screenshots were generated. The available renderer-independent screenshot
tests are conditional on a Slint test-enabled configuration, while the
established integrated tree has tests disabled. This is not visual acceptance.
An owner can capture both 1920x1200 and 1280x800 views in a graphical session
with:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105e-slint/neurogenic-slint --width 1920 --height 1200
```

Resize to 1280x800 for the second capture, select `synth.drums.v1` in SOUND,
and inspect all sixteen slots plus selected-slot parameters. This procedure is
owner-run and was not performed here.

The normal application launch command is:

```sh
nix develop path:. --command env -u LD_LIBRARY_PATH \
  ./build/105e-slint/neurogenic --frontend slint \
  --audio "PipeWire Sound Server" --no-reopen-last
```

## Remaining limitations

- Factory drum kit preset packages remain a separate task; this presentation
  exposes authored/default kit state but does not add sound-design content.
- No active-voice telemetry or decorative animation is presented.
- Multi-output drum routing remains unsupported by the device contract.
- Screenshot capture, interactive desktop, physical controller/audio/MIDI and
  subjective listening acceptance are **NOT RUN**.
- Nix build and flake checks remain unavailable in the restricted sandbox.
