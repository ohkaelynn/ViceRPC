#!/usr/bin/env python3
"""Offline generator for ViceRPC's 64-bit GTA VI vehicle lookup table.

Reads a pinned `vehicles.tsv` from NotHGM/gta6-hash-database, validates each
row's 32-bit JOAAT against `model_hash`, computes the 64-bit model key
(low 64 bits of MurmurHash3_x64_128 with seed 0 of the ASCII-lowercased
internal `model` name), rejects conflicting duplicate keys, and emits
deterministically sorted C++ source files (`src/gta6_vehicle_data.h` and
`src/gta6_vehicle_data.cpp`).

Usage:
    python tools/generate_vehicle_table.py --input path/to/vehicles.tsv
    python tools/generate_vehicle_table.py --fetch
"""

from __future__ import annotations

import argparse
import csv
import pathlib
import struct
import sys
import urllib.request
from dataclasses import dataclass

DEFAULT_SOURCE_REPO = "NotHGM/gta6-hash-database"
DEFAULT_SOURCE_PATH = "data/game/vehicles.tsv"
DEFAULT_SOURCE_COMMIT = "8a6e8f8195456bf999731caaf505b5e286bc02d7"

MASK64 = 0xFFFFFFFFFFFFFFFF
MASK32 = 0xFFFFFFFF


def rotl64(x: int, r: int) -> int:
    return ((x << r) & MASK64) | (x >> (64 - r))


def fmix64(k: int) -> int:
    k ^= k >> 33
    k = (k * 0xFF51AFD7ED558CCD) & MASK64
    k ^= k >> 33
    k = (k * 0xC4CEB9FE1A85EC53) & MASK64
    k ^= k >> 33
    return k


def murmurhash3_x64_128_low64(data: bytes, seed: int = 0) -> int:
    """Compute the low 64 bits (h1) of MurmurHash3_x64_128."""
    c1 = 0x87C37B91114253D5
    c2 = 0x4CF5AD432745937F

    length = len(data)
    h1 = seed & MASK64
    h2 = seed & MASK64
    nblocks = length // 16

    for i in range(nblocks):
        k1, k2 = struct.unpack_from("<QQ", data, i * 16)

        k1 = (k1 * c1) & MASK64
        k1 = rotl64(k1, 31)
        k1 = (k1 * c2) & MASK64
        h1 ^= k1
        h1 = rotl64(h1, 27)
        h1 = (h1 + h2) & MASK64
        h1 = (h1 * 5 + 0x52DCE729) & MASK64

        k2 = (k2 * c2) & MASK64
        k2 = rotl64(k2, 33)
        k2 = (k2 * c1) & MASK64
        h2 ^= k2
        h2 = rotl64(h2, 31)
        h2 = (h2 + h1) & MASK64
        h2 = (h2 * 5 + 0x38495AB5) & MASK64

    tail = data[nblocks * 16 :]
    k1 = 0
    k2 = 0
    rem = length & 15

    if rem >= 15:
        k2 ^= tail[14] << 48
    if rem >= 14:
        k2 ^= tail[13] << 40
    if rem >= 13:
        k2 ^= tail[12] << 32
    if rem >= 12:
        k2 ^= tail[11] << 24
    if rem >= 11:
        k2 ^= tail[10] << 16
    if rem >= 10:
        k2 ^= tail[9] << 8
    if rem >= 9:
        k2 ^= tail[8]
        k2 = (k2 * c2) & MASK64
        k2 = rotl64(k2, 33)
        k2 = (k2 * c1) & MASK64
        h2 ^= k2

    if rem >= 8:
        k1 ^= tail[7] << 56
    if rem >= 7:
        k1 ^= tail[6] << 48
    if rem >= 6:
        k1 ^= tail[5] << 40
    if rem >= 5:
        k1 ^= tail[4] << 32
    if rem >= 4:
        k1 ^= tail[3] << 24
    if rem >= 3:
        k1 ^= tail[2] << 16
    if rem >= 2:
        k1 ^= tail[1] << 8
    if rem >= 1:
        k1 ^= tail[0]
        k1 = (k1 * c1) & MASK64
        k1 = rotl64(k1, 31)
        k1 = (k1 * c2) & MASK64
        h1 ^= k1

    h1 ^= length
    h2 ^= length
    h1 = (h1 + h2) & MASK64
    h2 = (h2 + h1) & MASK64
    h1 = fmix64(h1)
    h2 = fmix64(h2)
    h1 = (h1 + h2) & MASK64
    return h1


def ascii_lower(s: str) -> bytes:
    try:
        raw = s.encode("ascii")
    except UnicodeEncodeError as exc:
        raise ValueError(f"Non-ASCII model name: {s!r}") from exc
    return bytes(b + 32 if 65 <= b <= 90 else b for b in raw)


def joaat(s: str) -> int:
    """Jenkins one-at-a-time lowercase hash (matches RAGE / ViceHook joaat)."""
    h = 0
    for b in ascii_lower(s):
        h = (h + b) & MASK32
        h = (h + ((h << 10) & MASK32)) & MASK32
        h ^= h >> 6
    h = (h + ((h << 3) & MASK32)) & MASK32
    h ^= h >> 11
    h = (h + ((h << 15) & MASK32)) & MASK32
    return h


def compute_model_key64(model: str) -> int:
    return murmurhash3_x64_128_low64(ascii_lower(model), seed=0)


def parse_hash32(text: str) -> int:
    s = text.strip()
    if s.lower().startswith("0x"):
        val = int(s, 16)
    else:
        val = int(s, 16)
    if not (0 <= val <= MASK32):
        raise ValueError(f"Out-of-range 32-bit hash: {text!r}")
    return val


def escape_cpp_string(s: str) -> str:
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\r":
            out.append("\\r")
        elif ch == "\t":
            out.append("\\t")
        elif ord(ch) < 0x20:
            out.append(f"\\x{ord(ch):02X}")
        else:
            out.append(ch)
    return "".join(out)


@dataclass(frozen=True)
class VehicleRow:
    model_key: int
    model: str
    display_name: str
    manufacturer: str


def load_vehicles_tsv(tsv_text: str) -> list[VehicleRow]:
    reader = csv.DictReader(tsv_text.splitlines(), delimiter="\t")
    if reader.fieldnames is None:
        raise ValueError("vehicles.tsv is empty or missing a header row")

    required = {"model", "model_hash", "display_name", "make"}
    missing = required - set(reader.fieldnames)
    if missing:
        raise ValueError(f"vehicles.tsv missing required columns: {sorted(missing)}")

    by_key: dict[int, VehicleRow] = {}
    for line_no, raw_row in enumerate(reader, start=2):
        model = (raw_row["model"] or "").strip()
        model_hash_str = (raw_row["model_hash"] or "").strip()
        display_name = (raw_row["display_name"] or "").strip()
        manufacturer = (raw_row["make"] or "").strip()

        if not model:
            raise ValueError(f"Line {line_no}: empty model name")

        expected_joaat = parse_hash32(model_hash_str)
        actual_joaat = joaat(model)
        if actual_joaat != expected_joaat:
            raise ValueError(
                f"Line {line_no}: JOAAT mismatch for model {model!r}: "
                f"computed 0x{actual_joaat:08X}, TSV has 0x{expected_joaat:08X}"
            )

        model_key = compute_model_key64(model)
        row = VehicleRow(
            model_key=model_key,
            model=model.lower(),
            display_name=display_name,
            manufacturer=manufacturer,
        )

        existing = by_key.get(model_key)
        if existing is not None:
            if existing != row:
                raise ValueError(
                    f"Line {line_no}: conflicting duplicate 64-bit key 0x{model_key:016X}: "
                    f"{existing!r} vs {row!r}"
                )
            continue

        by_key[model_key] = row

    rows = sorted(by_key.values(), key=lambda r: r.model_key)
    if not rows:
        raise ValueError("vehicles.tsv yielded zero vehicle rows")
    return rows


def render_header(source_repo: str, source_path: str, source_commit: str, count: int) -> str:
    return (
        "// Auto-generated by tools/generate_vehicle_table.py — DO NOT EDIT BY HAND.\n"
        f"// Source: https://github.com/{source_repo}/blob/{source_commit}/{source_path}\n"
        f"// Pinned commit: {source_commit} ({count} entries, MIT License; see NOTICE.md)\n"
        "#pragma once\n"
        "\n"
        "#include <cstdint>\n"
        "\n"
        "namespace vicerpc {\n"
        "\n"
        "struct VehicleDataEntry {\n"
        "    uint64_t modelKey;\n"
        "    const char* displayName;\n"
        "    const char* manufacturer;\n"
        "};\n"
        "\n"
        "// Binary-searches the generated GTA VI vehicle table by 64-bit model key\n"
        "// (low 64 bits of MurmurHash3_x64_128 with seed 0 of the ASCII-lowercased\n"
        "// internal model name). Returns nullptr if not found.\n"
        "const VehicleDataEntry* LookupVehicleDataByModelKey(uint64_t modelKey);\n"
        "\n"
        "}  // namespace vicerpc\n"
    )


def render_source(
    rows: list[VehicleRow], source_repo: str, source_path: str, source_commit: str
) -> str:
    lines = [
        "// Auto-generated by tools/generate_vehicle_table.py — DO NOT EDIT BY HAND.",
        f"// Source: https://github.com/{source_repo}/blob/{source_commit}/{source_path}",
        f"// Pinned commit: {source_commit} ({len(rows)} entries, MIT License; see NOTICE.md)",
        '#include "gta6_vehicle_data.h"',
        "",
        "#include <algorithm>",
        "#include <cstddef>",
        "",
        "namespace vicerpc {",
        "namespace {",
        "",
        "constexpr VehicleDataEntry kVehicleData[] = {",
    ]

    for row in rows:
        disp = escape_cpp_string(row.display_name)
        make = escape_cpp_string(row.manufacturer)
        lines.append(
            f'    {{0x{row.model_key:016X}ull, "{disp}", "{make}"}},'
        )

    lines.extend(
        [
            "};",
            "",
            "}  // namespace",
            "",
            "const VehicleDataEntry* LookupVehicleDataByModelKey(uint64_t modelKey) {",
            "    if (modelKey == 0) return nullptr;",
            "    constexpr size_t kCount = sizeof(kVehicleData) / sizeof(kVehicleData[0]);",
            "    auto it = std::lower_bound(",
            "        kVehicleData, kVehicleData + kCount, modelKey,",
            "        [](const VehicleDataEntry& entry, uint64_t key) {",
            "            return entry.modelKey < key;",
            "        });",
            "    if (it != kVehicleData + kCount && it->modelKey == modelKey) {",
            "        return it;",
            "    }",
            "    return nullptr;",
            "}",
            "",
            "}  // namespace vicerpc",
            "",
        ]
    )
    return "\n".join(lines)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description="Generate ViceRPC 64-bit vehicle lookup table from vehicles.tsv."
    )
    parser.add_argument(
        "--input",
        type=pathlib.Path,
        help="Path to a local vehicles.tsv file.",
    )
    parser.add_argument(
        "--fetch",
        action="store_true",
        help="Download vehicles.tsv from the pinned GitHub commit.",
    )
    parser.add_argument(
        "--commit",
        default=DEFAULT_SOURCE_COMMIT,
        help=f"Pinned source commit SHA (default: {DEFAULT_SOURCE_COMMIT}).",
    )
    parser.add_argument(
        "--out-dir",
        type=pathlib.Path,
        default=pathlib.Path(__file__).resolve().parent.parent / "src",
        help="Output directory for gta6_vehicle_data.h/.cpp (default: src/).",
    )
    args = parser.parse_args(argv)

    if bool(args.input) == bool(args.fetch):
        parser.error("Specify exactly one of --input <path> or --fetch.")

    if args.input:
        tsv_text = args.input.read_text(encoding="utf-8")
    else:
        url = (
            f"https://raw.githubusercontent.com/{DEFAULT_SOURCE_REPO}/"
            f"{args.commit}/{DEFAULT_SOURCE_PATH}"
        )
        req = urllib.request.Request(url, headers={"User-Agent": "ViceRPC-Generator"})
        with urllib.request.urlopen(req) as resp:
            tsv_text = resp.read().decode("utf-8")

    rows = load_vehicles_tsv(tsv_text)

    args.out_dir.mkdir(parents=True, exist_ok=True)
    header_path = args.out_dir / "gta6_vehicle_data.h"
    source_path = args.out_dir / "gta6_vehicle_data.cpp"

    header_path.write_text(
        render_header(DEFAULT_SOURCE_REPO, DEFAULT_SOURCE_PATH, args.commit, len(rows)),
        encoding="utf-8",
        newline="\n",
    )
    source_path.write_text(
        render_source(rows, DEFAULT_SOURCE_REPO, DEFAULT_SOURCE_PATH, args.commit),
        encoding="utf-8",
        newline="\n",
    )

    print(f"Generated {header_path} and {source_path} ({len(rows)} entries, commit {args.commit}).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
