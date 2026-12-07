# Task 105A validation

Date: 2026-12-07

## Delivered slice

The opt-in CLAP foundation is pinned to the official free-audio/clap `1.2.6`
headers under `third_party/clap`. Native builds remain CLAP-free by default.
Stable identity is `clap` plus the descriptor ID; binary path and binary
version are separate metadata and are never substituted by a similarly named
plugin.

Discovery accepts only explicit Linux roots, visits at most eight directory
levels and 256 files by default, sorts paths and IDs deterministically, and
reports duplicate IDs, malformed metadata, incompatible CLAP versions, missing
modules, crashes, timeouts and output-limit failures. The scanner is a bounded
subprocess with a 500 ms default timeout and 16 KiB output cap. It is crash
containment and main-host protection, not a security sandbox: a plugin may
still attack the scanner's account or kernel. No automatic/default-path scan
or untrusted in-process loading is provided.

The prepared adapter performs module load, entry init/deinit, factory lookup,
create/init, activate/start_processing/process/stop_processing/deactivate and
destroy with failure rollback. It requires an explicit trust policy and a
bounded stereo configuration. Host callbacks are no-ops, so restart/process/
callback requests are explicitly unsupported in this slice. The callback
passes pre-existing stereo spans only; it performs no allocation, locks, I/O,
logging, `dlopen`, or resource destruction. CLAP DSP remains untrusted for
real-time safety even after scan isolation; only explicitly trusted fixtures
may be prepared in-process.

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

- `cmake --preset dev && cmake --build --preset dev -j2 && ctest --preset dev --output-on-failure`: **PASS**, 73/73.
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
