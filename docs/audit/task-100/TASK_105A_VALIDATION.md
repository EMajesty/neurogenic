# Task 105A validation

Date: 2026-12-07

## Delivered slice

The opt-in CLAP foundation is pinned to the official free-audio/clap `1.2.6`
headers under `third_party/clap`. Native builds remain CLAP-free by default.
Stable identity is `clap` plus the descriptor ID; binary path and binary
version are separate metadata and are never substituted by a similarly named
plugin.

Discovery requires explicit caller authorization before it starts the scanner
process, accepts only explicit Linux roots, bounds roots, total traversal
entries, depth, files, diagnostics and scanner output, sorts paths and IDs
deterministically, requires exactly six metadata fields, rejects control
characters, checks all version components as bounded uint32 values, and keeps
duplicate IDs ambiguous after any number of collisions. It reports
duplicate/ambiguous IDs, malformed metadata,
incompatible CLAP versions, architecture/load failures, crashes, timeouts and
output-limit failures. EOF is not treated as child completion: the scanner is
reaped under the same deadline, including EINTR and a child that closes stdout
then hangs. The scanner is crash containment and main-host protection, not a
security sandbox: a plugin may still attack the scanner's account or kernel.
No automatic/default-path scan or untrusted in-process loading is provided.

The prepared adapter performs module load, entry init/deinit, factory lookup,
create/init and transactional rollback. `activate`/`deactivate` remain
control/main-thread lifecycle calls; explicit `start_processing`/
`stop_processing`/`reset`/`process` are audio-side calls. Audio stop is owned
by the audio thread and must precede main-thread deactivate or destruction;
wrong-thread stop and main-thread fallback are refused. Start error reporting
is bounded and allocation-free. All spans, frame and event bounds and sample
rate are checked, with deterministic bounded failure output. A nonnull bounded
output-event sink rejects unsupported events and counts them. Restart/process/
callback requests are explicitly unsupported but published through a bounded
control-side queue, never silently dropped unless that queue is full. The
callback performs no allocation, locks, I/O, logging, `dlopen`, or resource
destruction. CLAP DSP remains
untrusted for real-time safety even after scan isolation; only explicitly
trusted fixtures may be prepared in-process.

## Evidence

Local deterministic fixture modules cover scanner success, malformed metadata
(including exact field count, controls and uint32 overflow), triple duplicate
IDs, explicit scan authorization, incompatible versions, crashing/hanging
modules, trust refusal, lifecycle ownership, stereo PCM,
partition-independent gain behavior, bounded output events and observable host
requests.
Physical hardware and subjective listening: **NOT RUN**.

The ordinary graph/registry admission path is intentionally not changed. The
next gate is a control-side descriptor-to-`DeviceDescriptor` registration and
prepared graph publication plan that preserves missing-plugin project state.
Parameter/state/note mapping, generic UI, persistence, plugin GUI and deeper
graph integration are 105B work.

## Commands and results

- `cmake --preset dev && cmake --build --preset dev -j2 && ctest --preset dev --output-on-failure`: **PASS**, 74/74; CLAP test is included in the independent dev preset.
- `cmake --preset native-off && cmake --build --preset native-off -j2`: **BLOCKED** at configure; the dependency-enabled preset differs only by CLAP option, but this environment cannot find `ALSA_LIBRARY`/`ALSA_INCLUDE_DIR`.
- `ctest --preset native-off --output-on-failure`: **NOT RUN** because native-off configure was blocked.
- `cmake --build --preset dev -j2 --target neurogenic_clap_tests && ctest --preset dev --output-on-failure -R '^neurogenic_clap_tests$'`: **PASS**, 1/1.
- `env -u LD_LIBRARY_PATH build/dev/neurogenic --headless --list-devices`: **PASS**; Null audio selected and no physical MIDI devices discovered.
- `git diff --check` plus vendored-header whitespace scan: **PASS**.
- `cmake --preset sanitize`: **BLOCKED**; this environment lacks `ALSA_LIBRARY` and `ALSA_INCLUDE_DIR`.
- `cmake --preset slint` and `cmake --preset production`: **BLOCKED** by the same missing ALSA development files.
- `nix build path:. --no-write-lock-file --print-build-logs`: **BLOCKED**; the Nix daemon socket is not permitted in this environment.
- `nix flake check path:. --no-write-lock-file --print-build-logs`: **BLOCKED**; the Nix daemon socket is not permitted in this environment.

The exact candidate object `53321e79418b92fed1db30cb479aba37999a64b9` was
verified as a direct child of baseline `d8a85aa68842ad989122a4b93ae8b7d034c94eaf`
and its complete binary diff was applied unstaged. Updating the shared fetch ref
was unavailable because the worktree's shared Git metadata is read-only.

An older pre-existing `build-clap` configuration with
`NEUROGENIC_BUILD_SDK_TOOLS=OFF` also fails its unrelated full build because
`neurogenic_granular_tests` still links `neurogenic_sdk_examples`; the focused
CLAP target is independent and passes.
