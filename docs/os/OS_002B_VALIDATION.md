# OS-002B validation

## Physical evidence (owner reported, historical revision)

At `dfbd670e2edbf3048d3f7339fd2ed2a7466cdb62`, the owner built the installed
Nix KMS package on the Ryzen 5 3500U/Vega 8 G10. Software LinuxKMS rendered at
1920x1200 with accurate CXDIS touch using temporary `DISPLAY=:0`. Ctrl+C did
not reliably exit. FemtoVG initially panicked with `Error creating EGL display:
not found`; system `eglinfo -B` succeeded, and a temporary shell supplying
GLVND plus `/run/opengl-driver/lib` made FemtoVG responsive with no audible fan.
Mesa 26.0.3 supplied packaged GBM while the NixOS 26.1.8 system driver supplied
radeonsi/raven/ACO. Physical audio, CPU/GPU utilization, temperature, sustained
performance, and OS-002A/OS-002B retesting were not performed.

## Implemented corrections

- The GPU KMS package explicitly retains GLVND/EGL and GBM for libraries loaded
  by Slint/glutin with `dlopen`. Its installed resolution probe does not open a
  DRM device and therefore does not claim EGL hardware initialization.
- The launcher uses standard NixOS `/run/opengl-driver` manifest/DRI discovery
  when available, requires no manual library path, defaults to FemtoVG, and
  preserves explicit software selection without fallback.
- GUI lifecycle `ready:true` is emitted only after SDL window creation or
  Slint `show()` succeeds. Headless readiness is unchanged. A Rust panic that
  aborts across Slint's FFI cannot be recovered by a C++ exception handler;
  process stderr and the absence of a ready snapshot remain the diagnostics.
- SIGINT/SIGTERM handlers perform only a `sig_atomic_t` notification. The
  normal UI/control loop performs dirty-project policy and ordered engine,
  audio, MIDI, controller, seat and frontend teardown.

## Owner retest

1. `nix build .#kms` and run `env -u DISPLAY -u WAYLAND_DISPLAY
   ./result/bin/neurogenic_graphics_runtime_check`.
2. Run `env -u DISPLAY -u WAYLAND_DISPLAY ./result/bin/neurogenic-kms`; confirm
   the printed `linuxkms-femtovg` selection, rendering and touch.
3. Run the same command with `SLINT_BACKEND=linuxkms-software`.
4. Send Ctrl+C, then separately `kill -TERM PID` over SSH; verify orderly
   shutdown and console/VT restoration.
5. Run `--list-devices`, then select Conexant explicitly with `--audio
   default:CARD=Generic_1 --input default:CARD=Generic_1`; do not record audio
   as passed without monitored streaming evidence.
6. Under an identical workload, record CPU/GPU utilization, temperatures,
   callback/XRUN data and fan observations for both renderers.

## Automated validation

- Development CTest: **60/60 passed**.
- ASan/UBSan CTest: **60/60 passed** with `ASAN_OPTIONS=detect_leaks=0`.
  LeakSanitizer itself cannot start under this managed runner's ptrace policy;
  the initial leak-enabled run failed uniformly with that tooling diagnostic.
- Separate Slint CTest: **64/64 passed**, including both generated rendered
  layouts, backend preflight, and post-initialization readiness acknowledgement.
- Production CTest: **64/64 passed**.
- SIGINT/SIGTERM process test: both signals produced bounded orderly shutdown.
- Installed production tree: clean-environment headless device enumeration,
  protocol 1.3 simulator, and protocol 1.4 diagnostic passed.
- Audio, Slint publication, and granular benchmarks completed within their
  existing budgets; this platform-only change introduced no DSP path changes.
- Local KMS CMake configuration succeeded, but compilation stopped in Slint's
  `libudev-sys` build because this shell lacks `libudev.pc`. The standalone
  resolution probe correctly reports that this non-KMS host environment lacks
  `libEGL.so.1`; that is not evidence about the Nix KMS closure.
- `nix eval`, `nix build .#kms`, and `nix flake check` were each attempted with
  60/120-second bounds. The managed Nix daemon produced no evaluation or build
  output before timeout, so the installed KMS EGL closure check is **NOT RUN**
  here. Reproduce on the owner system with `nix build .#kms` followed by
  `env -u LD_LIBRARY_PATH ./result/bin/neurogenic_graphics_runtime_check`.

Physical OS-002B acceptance remains **NOT RUN**.
