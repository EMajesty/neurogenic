# Task 105A validation

Date: 2026-12-07

## Delivered slice

The opt-in CLAP foundation is pinned to the official free-audio/clap `1.2.6`
headers under `third_party/clap`. Native builds remain CLAP-free by default.
Stable identity is `clap` plus the descriptor ID; binary path and binary
version are separate metadata and are never substituted by a similarly named
plugin.

Discovery accepts only explicit Linux roots, bounds roots, total traversal
entries, depth, files, diagnostics and scanner output, sorts paths and IDs
deterministically, and reports duplicate/ambiguous IDs, malformed metadata,
incompatible CLAP versions, architecture/load failures, crashes, timeouts and
output-limit failures. EOF is not treated as child completion: the scanner is
reaped under the same deadline, including EINTR and a child that closes stdout
then hangs. The scanner is crash containment and main-host protection, not a
security sandbox: a plugin may still attack the scanner's account or kernel.
No automatic/default-path scan or untrusted in-process loading is provided.

The prepared adapter performs module load, entry init/deinit, factory lookup,
create/init and transactional rollback. `activate`/`deactivate` remain
control/main-thread lifecycle calls; explicit `start_processing`/
`stop_processing`/`reset`/`process` are audio-side calls. All spans, frame and
event bounds and sample rate are checked, with deterministic bounded failure
output. Host callbacks are no-ops, so restart/process/callback requests are
explicitly unsupported in this slice. The callback performs no allocation,
locks, I/O, logging, `dlopen`, or resource destruction. CLAP DSP remains
untrusted for real-time safety even after scan isolation; only explicitly
trusted fixtures may be prepared in-process.

## Evidence

Local deterministic fixture modules cover scanner success, malformed metadata,
duplicate IDs, incompatible versions, crashing/hanging modules, trust refusal,
full lifecycle cleanup, stereo PCM, and partition-independent gain behavior.
Physical hardware and subjective listening: **NOT RUN**.

The ordinary graph/registry admission path is intentionally not changed. The
next gate is a control-side descriptor-to-`DeviceDescriptor` registration and
prepared graph publication plan that preserves missing-plugin project state.
Parameter/state/note mapping, generic UI, persistence, plugin GUI and deeper
graph integration are 105B work.

## Commands and results

- `cmake --preset dev && cmake --build --preset dev -j2 && ctest --preset dev --output-on-failure`: **PASS**, 74/74; CLAP test is included in the independent dev preset.
- `cmake --preset native-off && cmake --build --preset native-off -j2`: **PASS**; explicit CLAP-off native build.
- `ctest --preset native-off --output-on-failure`: **96%**, 68/71; the three failures are pre-existing optional-miniaudio runtime tests because this preset intentionally has dependency fetching disabled and reports `miniaudio support was not built`.
- `cmake --build build-clap --target neurogenic_clap_tests -j1 && ctest --test-dir build-clap --output-on-failure -R '^neurogenic_clap_tests$'`: **PASS**, 1/1.
- `env -u LD_LIBRARY_PATH build/dev/neurogenic --headless --list-devices`: **PASS**; Null audio selected and no physical MIDI devices discovered.
- `git diff --check` plus vendored-header whitespace scan: **PASS**.
- `cmake --preset sanitize`: **BLOCKED**; this environment lacks `ALSA_LIBRARY` and `ALSA_INCLUDE_DIR`.
- `cmake --preset slint` and `cmake --preset production`: **BLOCKED** by the same missing ALSA development files.
- `nix build path:. --no-write-lock-file --print-build-logs` and `nix flake check path:. --no-write-lock-file --print-build-logs`: **BLOCKED**; the Nix daemon socket is not permitted in this environment.

An older pre-existing `build-clap` configuration with
`NEUROGENIC_BUILD_SDK_TOOLS=OFF` also fails its unrelated full build because
`neurogenic_granular_tests` still links `neurogenic_sdk_examples`; the focused
CLAP target is independent and passes.
