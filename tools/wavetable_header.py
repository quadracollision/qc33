"""Generate phase-aligned wavetables with progressively fewer harmonics."""

import math
import sys
from pathlib import Path


def spectra(harmonic):
    odd = harmonic % 2 == 1
    return (
        (-1) ** (harmonic // 2) / harmonic**2 if odd else 0,
        1 / harmonic,
        1 / harmonic if odd else 0,
        math.sin(harmonic * math.pi * 0.21) / harmonic,
        math.exp(-((harmonic - 5) / 2.2)**2) / math.sqrt(harmonic) + (0.52 if harmonic == 1 else 0),
    )


def main():
    limits = (48, 24, 12, 6, 3, 1)
    size = 256
    bins = [spectra(harmonic) for harmonic in range(1, limits[0] + 1)]
    with Path(sys.argv[1]).open("w") as out:
        out.write("static const uint8_t bl_table_harmonics[] = {48, 24, 12, 6, 3, 1};\n")
        out.write("static const int16_t bl_tables[5][6][256] = {\n")
        for frame in range(len(bins[0])):
            out.write("    {\n")
            scale = None
            for limit in limits:
                wave = [
                    sum(bins[h - 1][frame] * math.sin(i * h * math.tau / size)
                        for h in range(1, limit + 1))
                    for i in range(size)
                ]
                if scale is None:
                    scale = 28500 / max(map(abs, wave))
                out.write("        {\n")
                for first in range(0, size, 16):
                    row = [round(value * scale) for value in wave[first:first + 16]]
                    out.write("            " + ", ".join(map(str, row)) + ",\n")
                out.write("        },\n")
            out.write("    },\n")
        out.write("};\n")


if __name__ == "__main__":
    main()
