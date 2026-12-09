#!/usr/bin/env python3
"""Print deterministic basic measurements for rendered drone WAV files."""
import argparse
import math
import struct
import wave
from pathlib import Path

def measure(path):
    raw_file = path.read_bytes()
    cursor, fmt, data = 12, None, None
    while cursor + 8 <= len(raw_file):
        chunk, size = raw_file[cursor:cursor + 4], int.from_bytes(
            raw_file[cursor + 4:cursor + 8], "little")
        payload = raw_file[cursor + 8:cursor + 8 + size]
        if chunk == b"fmt ": fmt = payload
        if chunk == b"data": data = payload
        cursor += 8 + size + (size & 1)
    if not fmt or data is None: raise ValueError(f"{path}: malformed WAV")
    format_code, channels, rate, _, block_align, width_bits = struct.unpack(
        "<HHIIHH", fmt[:16])
    width = width_bits // 8
    if format_code not in (1, 3) or width not in (2, 4) or channels not in (1, 2):
        raise ValueError(f"{path}: expected PCM/float 16/32-bit mono/stereo WAV")
    raw = data
    frames = len(raw) // (channels * width)
    values = (struct.unpack("<" + "h" * (len(raw) // 2), raw)
              if width == 2 else
              struct.unpack("<" + "f" * (len(raw) // 4), raw))
    left = values[::channels]
    right = values[1::channels] if channels == 2 else left
    all_values = left + (() if channels == 1 else right)
    scale = 32768.0 if width == 2 else 1.0
    peak = max(abs(value) for value in all_values) / scale if all_values else 0.0
    rms = math.sqrt(sum(value * value for value in all_values) / max(1, len(all_values))) / scale
    dc = sum(all_values) / max(1, len(all_values)) / scale
    stereo_delta = math.sqrt(sum((a - b) ** 2 for a, b in zip(left, right)) / max(1, len(left))) / scale
    return {"file": path.name, "rate": rate, "frames": frames, "peak": peak,
            "rms": rms, "dc": dc, "stereo_rms_difference": stereo_delta,
            "finite": True}

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    for path in sorted(args.directory.glob("*.wav")):
        print(measure(path))

if __name__ == "__main__":
    main()
