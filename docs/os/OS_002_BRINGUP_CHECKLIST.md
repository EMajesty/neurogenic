# OS-002 G10 bring-up checklist

Status: the owner reports that the G10 reference mini PC is available; the
reference display is expected separately. No physical acceptance has been run.
Do not infer specifications or alter firmware, BIOS or disks from this list.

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
- Run the installed direct-KMS frontend and record renderer, mode selection,
  frame stability and clean exit behavior.
- Enumerate ALSA playback/capture and MIDI endpoints; do not claim physical I/O
  until loopback or monitored evidence exists.
- When available, enumerate the USB Reference Controller and run protocol 1.3/
  1.4 diagnostics without changing firmware.
- Record idle/load CPU temperature, throttling, sustained callback timing and
  underruns using the production benchmark workload.
- Verify application stop, OS shutdown and power-off behavior.

Keep development power supplies separate until voltage, polarity and current
requirements are confirmed from actual hardware documentation.
