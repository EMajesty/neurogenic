#!/usr/bin/env python3
"""Install the eight deterministic synth.drone.v1 factory presets.

The output is the native PresetLibrary directory format and is intentionally
generated outside the repository (normally under ~/.local/share/neurogenic).
"""
from pathlib import Path
import argparse
import json

PRESETS = [
    ("subterranean-pressure", "Subterranean Pressure", "low, dense pressure", {"pitch": -24, "structure": .78, "interaction": .35, "resonance": .72, "motion": .18, "continuous": 1, "continuous-note": 30, "resonator-mix": .78, "resonator-decay": .78, "output": .48}),
    ("metallic-resonance", "Dissonant Metallic Resonance", "inharmonic struck metal", {"pitch": -12, "structure": .9, "interaction": .72, "fold": .35, "resonance": .9, "motion": .24, "osc-b-ratio": 2.71, "osc-c-ratio": 3.83, "resonator-spread": .9, "resonator-mix": .86, "output": .42}),
    ("harmonic-cloud", "Slowly Shifting Harmonic Cloud", "wide evolving harmonic haze", {"pitch": 0, "structure": .35, "interaction": .2, "motion": .72, "random-depth": .42, "stereo-rate": .12, "width": .95, "continuous": 1, "continuous-note": 42, "output": .44}),
    ("broken-machinery", "Broken Industrial Machinery", "rough gated mechanical movement", {"pitch": -7, "interaction": .82, "fold": .64, "drive": 12, "motion": .58, "motion-rate": 1.8, "feedback": .35, "resonator-mix": .62, "output": .36}),
    ("radio-transmission", "Unstable Radio Transmission", "thin unstable broadcast texture", {"pitch": 12, "structure": .62, "interaction": .76, "motion": .86, "random-depth": .72, "osc-a-shape": .82, "osc-b-shape": .66, "stereo-rate": .32, "width": .72, "output": .34}),
    ("spectral-haze", "Wide Spectral Haze", "soft decorrelated stereo field", {"pitch": -5, "structure": .5, "resonance": .42, "motion": .48, "stereo-rate": .2, "width": 1, "resonator-spread": .72, "resonator-mix": .58, "continuous": 1, "continuous-note": 48, "output": .46}),
    ("resonant-pulse", "Deep Resonant Pulse", "slow breathing resonant pulse", {"pitch": -19, "structure": .72, "resonance": .95, "motion": .34, "motion-rate": .42, "resonator-decay": .9, "resonator-mix": .92, "continuous": 1, "continuous-note": 28, "output": .4}),
    ("feedback-texture", "Aggressive Feedback Texture", "controlled saturated feedback", {"pitch": -9, "structure": .88, "interaction": .9, "fold": .7, "feedback": .7, "drive": 18, "motion": .5, "resonator-mix": .64, "width": .8, "output": .3}),
]

def modulation_file():
    lines = ["NEUROGENIC_MODULATION 8", "interval 16"]
    # Twelve source records are part of the stable modulation envelope.
    for index in range(12):
        lines.append(f"source {index} 0 1 0 1 0 0 0.01 0.1 1 0.2 {index + 1} 0.01 0.1 1 0")
    lines += ["modulators 0", "routes 0"]
    return "\n".join(lines) + "\n"

def write_preset(root, item):
    ident, name, description, values = item
    generation = "generation-107a"
    directory = root / ident / "generations" / generation
    directory.mkdir(parents=True, exist_ok=True)
    (root / ident / "manifest.ngp").write_text(
        'NEUROGENIC_PRESET 1\n'
        f'id "{ident}"\n type "synth"\n name "{name}"\n'
        'author "NEUROGENIC"\n'
        f'description "{description}"\n generation "{generation}"\n'
        'track 1 0\n tags 3 "drone" "native" "factory"\n'
        'capabilities 1 "native-synth"\n processors 0\n modulators 0\n')
    (directory / "parameters.ngp").write_text("NEUROGENIC_PRESET_PARAMETERS 1\n")
    device = ['NEUROGENIC_PRESET_DEVICE 1', 'type "synth.drone.v1"', f'parameters {len(values)}']
    device += [f'"{key}" {value:.17g}' for key, value in sorted(values.items())]
    (directory / "device.ngd").write_text("\n".join(device) + "\n")
    (directory / "modulation.ngm").write_text(modulation_file())

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("root", type=Path, help="PresetLibrary root")
    parser.add_argument("--manifest", type=Path)
    args = parser.parse_args()
    args.root.mkdir(parents=True, exist_ok=True)
    for item in PRESETS:
        write_preset(args.root, item)
    if args.manifest:
        args.manifest.write_text(json.dumps([
            {"id": ident, "name": name, "description": desc}
            for ident, name, desc, _ in PRESETS
        ], indent=2) + "\n")

if __name__ == "__main__":
    main()
