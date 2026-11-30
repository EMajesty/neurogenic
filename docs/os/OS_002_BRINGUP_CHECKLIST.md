# OS-002 G10 bring-up checklist

Status: owner display inspection is in progress. The reported reference system
has an AMD Ryzen 5 3500U (four cores/eight threads), 12 GiB visible RAM, Radeon
Vega/amdgpu, NixOS 26.05, a USB-C-powered 1920x1200 HDMI display, CXDIS
touchscreen (USB `0416:c168`) and Conexant CX11880 analog ALSA playback/capture.
DRM, seatd, supplementary groups and libinput touch events were verified. These
facts do not establish successful NEUROGENIC frontend, audio or performance
acceptance. Software KMS rendering and touch were owner-verified only on the
older `dfbd670e...` revision with a temporary display-variable workaround;
FemtoVG worked only with a temporary GLVND library-path workaround. Ctrl+C was
unreliable. OS-002B corrections still require physical retest. Do not alter
firmware, BIOS or disks from this list.

- Record model/serial labels, supplied storage/RAM, power adapter markings and
  all connected display, touch, audio, MIDI and controller devices.
- Record current BIOS/UEFI version and observed cold boot, AC-loss and power
  button behavior without changing settings.
- Boot a non-destructive Linux environment and record kernel, architecture,
  CPU, memory and storage enumeration.
- Record GPU, DRM card/connector/plane enumeration and active modes.
- When the display arrives, verify reported resolution and refresh rate.
- Enumerate touch input, record event node identity, axes and coordinate mapping
  at both reference orientations/resolutions.
- Run the installed direct-KMS frontend without `DISPLAY` or `WAYLAND_DISPLAY`
  and record renderer, mode selection, frame stability and clean exit behavior.
  Do not add dummy desktop variables. Record software and FemtoVG separately.
- Enumerate ALSA playback/capture and MIDI endpoints; do not claim physical I/O
  until loopback or monitored evidence exists.
- When available, enumerate the USB Reference Controller and run protocol 1.3/
  1.4 diagnostics without changing firmware.
- Record idle/load CPU temperature, throttling, sustained callback timing and
  underruns using the production benchmark workload.
- Verify application stop, OS shutdown and power-off behavior.
- Retest SIGINT and SIGTERM from the console and over SSH (`kill -TERM PID`),
  confirming the console/VT and input seat are restored.
- Compare software and FemtoVG CPU/GPU utilization, temperature, sustained
  callback measurements and fan behavior under the same workload.

Keep development power supplies separate until voltage, polarity and current
requirements are confirmed from actual hardware documentation.
