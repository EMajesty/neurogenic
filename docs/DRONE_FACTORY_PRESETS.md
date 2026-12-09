# Drone factory presets

`tools/generate-drone-presets.py` installs eight deterministic `synth.drone.v1`
presets in the native `PresetLibrary` format. The device sidecar uses stable
drone parameter IDs and is optional, so older preset packages remain readable.

The factory directions are:

1. Subterranean Pressure
2. Dissonant Metallic Resonance
3. Slowly Shifting Harmonic Cloud
4. Broken Industrial Machinery
5. Unstable Radio Transmission
6. Wide Spectral Haze
7. Deep Resonant Pulse
8. Aggressive Feedback Texture

Install them without changing the repository:

```sh
python3 tools/generate-drone-presets.py \
  "$HOME/.local/share/neurogenic/presets" \
  --manifest /tmp/neurogenic-drone-presets.json
```

The preset library treats the device type and parameter identities as data;
there is no implicit substitution to another instrument.
