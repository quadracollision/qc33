"""Embed the firmware's trimmed 16 kHz, mono G.711 µ-law drum samples."""

import struct
import sys
from pathlib import Path


def main():
    packed = (Path(__file__).resolve().parents[1] / "app/assets/drum-samples.mulaw").read_bytes()
    lengths = struct.unpack_from("<72H", packed)
    pcm = packed[struct.calcsize("<72H"):]
    if not all(lengths) or sum(lengths) != len(pcm):
        raise ValueError("Invalid factory drum sample bank")

    offsets = [0]
    for length in lengths:
        offsets.append(offsets[-1] + length)
    with Path(sys.argv[1]).open("w") as out:
        out.write("static const uint32_t bl_drum_offsets[] = {\n")
        for first in range(0, len(offsets), 12):
            out.write("    " + ", ".join(map(str, offsets[first:first + 12])) + ",\n")
        out.write("};\nstatic const uint8_t bl_drum_pcm[] = {\n")
        for first in range(0, len(pcm), 24):
            out.write("    " + ", ".join(map(str, pcm[first:first + 24])) + ",\n")
        out.write("};\n")


if __name__ == "__main__":
    main()
