# /// script
# requires-python = ">=3.11"
# ///
"""Write dsp/virus_tables.h from the wavetables of the Access Virus TI.

    uv run tools/virus_tables.py <ti_wavetables.bin> dsp/virus_tables.h

The input is the file of the virus-c-web project (src/engine/ti_wavetables.bin):
"VTWT", uint16 tables, uint16 harmonics, float32 scale, one uint8 per table
with its number of waves, then for each table, wave and harmonic an int16
real part and an int16 imaginary part. A wave is the sum over k of
re * cos(k x) - im * sin(k x).

A table with more than 64 waves is brought to 64 waves by a mix of the two
waves next to each place.
"""

import pathlib
import struct
import sys

# The number of the table in the Virus, and its name there.
TABLES = [
    (23, "Finger Bass"),
    (21, "Robot Wars"),
    (31, "Sawsalito"),
    (45, "Throaty"),
    (47, "Evil"),
    (49, "FM Grit"),
    (52, "Eat Pulse"),
    (56, "Roughage"),
    (58, "Pling Saw"),
    (60, "Bump Sweep"),
    (63, "Formantera"),
    (69, "Voxonix"),
    (73, "Potassium"),
    (87, "Friction"),
    (98, "Bad Signs"),
    (99, "Domina7rix"),
]
HARMONICS = 256
MAX_WAVES = 64


def read(path):
    data = pathlib.Path(path).read_bytes()
    if data[:4] != b"VTWT":
        raise SystemExit("not a wavetable file")
    count, harmonics = struct.unpack_from("<HH", data, 4)
    (scale,) = struct.unpack_from("<f", data, 8)
    at = 12
    waves = list(data[at : at + count])
    at += count
    at += at % 2
    tables = []
    for number in waves:
        size = number * harmonics * 2
        values = struct.unpack_from(f"<{size}h", data, at)
        at += size * 2
        tables.append(
            [values[w * harmonics * 2 : (w + 1) * harmonics * 2] for w in range(number)]
        )
    return tables, harmonics, scale


def shorten(waves):
    if len(waves) <= MAX_WAVES:
        return waves
    out = []
    for i in range(MAX_WAVES):
        place = i * (len(waves) - 1) / (MAX_WAVES - 1)
        first = min(int(place), len(waves) - 2)
        blend = place - first
        out.append(
            [round(a + (b - a) * blend) for a, b in zip(waves[first], waves[first + 1])]
        )
    return out


def main():
    source, target = sys.argv[1], sys.argv[2]
    tables, harmonics, scale = read(source)
    if harmonics < HARMONICS:
        raise SystemExit("the file has too few harmonics")
    chosen = [
        (name, [wave[: HARMONICS * 2] for wave in shorten(tables[number])])
        for number, name in TABLES
    ]
    lines = [
        "#pragma once",
        "",
        "// Wavetables of the Access Virus TI, as the harmonics of each wave.",
        "// tools/virus_tables.py writes this file. Do not edit it.",
        "",
        "#include <array>",
        "#include <cstdint>",
        "",
        "namespace bassliner::dsp {",
        "",
        "struct VirusTable {",
        "    const char* name;",
        "    int first; // the first wave of the table in kVirusWaves",
        "    int waves;",
        "};",
        "",
        f"inline constexpr int kVirusTableCount = {len(chosen)};",
        f"inline constexpr int kVirusHarmonics = {HARMONICS};",
        "",
        "inline constexpr std::array<VirusTable, kVirusTableCount> kVirusTables{{",
    ]
    first = 0
    for name, waves in chosen:
        lines.append(f'    {{"{name}", {first}, {len(waves)}}},')
        first += len(waves)
    lines += [
        "}};",
        "",
        f"inline constexpr int kVirusWaveCount = {first};",
        "",
        "// For each wave and each harmonic k from 1: the real and the imaginary",
        "// part. A wave is the sum of re * cos(k x) - im * sin(k x).",
        "inline constexpr std::int16_t",
        "    kVirusWaves[kVirusWaveCount * kVirusHarmonics * 2] = {",
    ]
    for _, waves in chosen:
        for wave in waves:
            for i in range(0, len(wave), 24):
                lines.append("    " + ",".join(str(v) for v in wave[i : i + 24]) + ",")
    lines += ["};", "", "} // namespace bassliner::dsp", ""]
    pathlib.Path(target).write_text("\n".join(lines))
    print(f"{len(chosen)} tables, {first} waves, scale {scale}")


main()
