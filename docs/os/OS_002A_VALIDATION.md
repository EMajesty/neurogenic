# OS-002A LinuxKMS frontend initialization validation

Observed physical baseline: `dfbd670e2edbf3048d3f7339fd2ed2a7466cdb62`.
The original `run_slint_frontend()` rejected every Linux process lacking
`DISPLAY` and `WAYLAND_DISPLAY` before Slint could initialize an explicitly
selected LinuxKMS platform.

The frontend now validates `SLINT_BACKEND` against compile-time capabilities.
`linuxkms-software` and, when compiled, `linuxkms-femtovg` proceed without
desktop variables. Desktop winit selections still require X11 or Wayland.
Unknown and uncompiled selections fail with a backend-specific diagnostic;
there is no desktop fallback. The generated-component interaction-test platform
continues to bypass native display initialization.

The application audio adapter also distinguishes intentional `--headless` Null
audio from an implicit Null fallback caused by an unavailable system backend.
Missing playback/default-PCM errors now recommend ALSA configuration, explicit
`--audio` selection or intentional `--headless` operation. Exact output
selection and explicit Null operation are unchanged.

Owner-reported G10 inventory comprises Ryzen 5 3500U (four cores/eight
threads), 12 GiB visible RAM, Radeon Vega/amdgpu, NixOS 26.05, an HDMI
1920x1200 USB-C-powered display, CXDIS `0416:c168` touchscreen and Conexant
CX11880 analog ALSA playback/capture. DRM, seatd, supplementary groups and
libinput touch events are available. Successful NEUROGENIC LinuxKMS rendering,
touch interaction, audio streaming and performance remain **NOT RUN** pending
owner confirmation.

## Software evidence

The dedicated frontend test calls the same preflight used by
`run_slint_frontend()` and covers desktop missing-display diagnostics, both KMS
renderer selections, software-only rejection of FemtoVG, desktop rejection of
KMS, unknown backend rejection, compiled KMS default selection and the
interaction-test override.

- Development CTest: **59/59 passed** (6.28 s).
- ASan/UBSan CTest: **59/59 passed** with
  `ASAN_OPTIONS=detect_leaks=0` (32.85 s).
- Separate Slint CTest: **63/63 passed** (10.98 s), including the new
  application preflight test and both rendered interaction resolutions.
- Production CTest: **63/63 passed** (7.16 s).
- Focused Slint tests: missing-display, 1920x1200 rendering, 1024x600
  rendering and application preflight: **4/4 passed**.
- Installed production headless enumeration: PASS without `LD_LIBRARY_PATH`;
  explicit Null audio remained selected.
- Installed controller protocol diagnostic and V2 protocol 1.3 simulator:
  PASS; no physical controller claim.
- Non-headless startup on the no-card validation host reported the backend,
  failed default PCM, ALSA remedy, `--audio` selection and intentional
  `--headless` alternative, then continued only because interactive mode
  permits degraded control-only operation.
- Production benchmark: integrated workload **223,297 ns/block**, peak callback
  **440,324 ns**, zero deadline overruns, zero MIDI drops and zero recording
  overflows. Slint publication medians were **73,527 ns idle**, **282,569 ns
  full** and **93,184 ns incremental**. These are development-host samples,
  not G10 measurements.

The direct KMS CMake preset configured Slint with LinuxKMS, libseat, libinput,
software and FemtoVG features. Its non-Nix build then stopped in
`libudev-sys` because this development shell does not provide `libudev.pc`.
The default, KMS and flake Nix commands connected to the managed daemon but
produced no evaluation/build output and were bounded and interrupted. They are
**INCOMPLETE**, not passing:

```sh
nix build path:.#default --no-link -L
nix build path:.#kms --no-link -L
nix flake check path:. -L
```

The audit found no second application desktop-display preflight. The KMS
wrapper only supplies the intended default `SLINT_BACKEND`; the Nix install
check invokes the application and was updated for the retained desktop error
text. Appliance service/preflight scripts do not require X11 or Wayland.
