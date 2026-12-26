#!/usr/bin/env python3
"""Generate app/common/ufc_offline_memory.h from the player's own game files or patch TOML.

Game files and binary patches derived from retail/mod XEX images are intentionally kept out of git.
Use this script to generate ufc_offline_memory.h locally before building a game executable:

  - Original (or empty stub):
      python3 scripts/generate_offline_memory.py --empty --output app/common/ufc_offline_memory.h

  - From a Xenia-format .patch.toml file (e.g. from your own Reborn installation):
      python3 scripts/generate_offline_memory.py --patch-toml path/to/5451087D.patch.toml \
          --output app/common/ufc_offline_memory.h

  - From raw binary diff between two decrypted XEX memory images (base 0x82000000):
      python3 scripts/generate_offline_memory.py --bin-diff orig.bin modded.bin \
          --output app/common/ufc_offline_memory.h
"""
from __future__ import annotations

import argparse
from pathlib import Path
import struct
import sys
import tomllib


HEADER_PROLOG = """#pragma once
#include <cstdint>
#include <cstring>
#include <rex/logging.h>
#include <rex/system/xmemory.h>
#include <stdexcept>

inline void ApplyUfcOfflineMemory(rex::memory::Memory* memory) {
  if (!memory) return;
  auto* base = memory->virtual_membase();
  uint64_t verified_bytes = 0, verified_ranges = 0, positive_detected = 0;
  auto write = [&](uint32_t address, const uint8_t* data, uint32_t size) {
    auto* heap = memory->LookupHeap(address);
    uint32_t previous = 0;
    if (!heap || !heap->Protect(address, size,
                                rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite,
                                &previous)) {
      throw std::runtime_error("Cannot prepare offline patch memory");
    }
    std::memcpy(base + address, data, size);
    if (std::memcmp(base + address, data, size) != 0) {
      throw std::runtime_error("Offline patch byte verification failed");
    }
    verified_bytes += size;
    ++verified_ranges;
    if (!positive_detected) {
      auto flipped = uint8_t(data[0] ^ 1);
      if (std::memcmp(base + address, &flipped, 1) == 0) {
        throw std::runtime_error("Offline comparator positive control failed");
      }
      ++positive_detected;
    }
    if (!heap->Protect(address, size, previous)) {
      throw std::runtime_error("Cannot restore offline patch memory");
    }
  };
  (void)base;
  (void)write;
"""

HEADER_EPILOG = """  REXLOG_INFO("[ufc-offline-memory] applied ranges={} bytes={}", verified_ranges, verified_bytes);
}
"""


def parse_patch_toml(path: Path) -> list[tuple[int, bytes]]:
    data = tomllib.loads(path.read_text(encoding="utf-8"))
    runs: list[tuple[int, bytes]] = []
    for group in data.get("patch", []):
        if not group.get("is_enabled", True):
            continue
        for kind, fmt in (("be32", ">I"), ("be16", ">H"), ("be8", ">B"), ("le32", "<I"), ("le16", "<H")):
            for entry in group.get(kind, []):
                addr = int(entry["address"])
                val = int(entry["value"])
                runs.append((addr, struct.pack(fmt, val)))
        for entry in group.get("string", []):
            addr = int(entry["address"])
            raw = str(entry["value"]).encode("utf-8") + b"\x00"
            runs.append((addr, raw))
        for entry in group.get("u16string", []):
            addr = int(entry["address"])
            raw = str(entry["value"]).encode("utf-16-be") + b"\x00\x00"
            runs.append((addr, raw))
        for entry in group.get("array", []):
            addr = int(entry["address"])
            raw = bytes.fromhex(str(entry["value"]).replace(" ", ""))
            runs.append((addr, raw))
    return merge_runs(runs)


def diff_images(orig_path: Path, mod_path: Path, base_addr: int) -> list[tuple[int, bytes]]:
    a = orig_path.read_bytes()
    b = mod_path.read_bytes()
    n = min(len(a), len(b))
    runs: list[tuple[int, bytes]] = []
    i = 0
    while i < n:
        if a[i] != b[i]:
            start = i
            while i < n and a[i] != b[i]:
                i += 1
            runs.append((base_addr + start, b[start:i]))
        else:
            i += 1
    if len(b) > n:
        runs.append((base_addr + n, b[n:]))
    return runs


def merge_runs(runs: list[tuple[int, bytes]]) -> list[tuple[int, bytes]]:
    if not runs:
        return []
    runs = sorted(runs, key=lambda item: item[0])
    merged: list[tuple[int, bytes]] = []
    for addr, payload in runs:
        if not payload:
            continue
        if merged and merged[-1][0] + len(merged[-1][1]) == addr:
            prev_addr, prev_bytes = merged[-1]
            merged[-1] = (prev_addr, prev_bytes + payload)
        else:
            merged.append((addr, payload))
    return merged


def render_header(runs: list[tuple[int, bytes]]) -> str:
    lines = [HEADER_PROLOG]
    for idx, (addr, payload) in enumerate(runs):
        hex_bytes = ",".join(f"0x{b:02x}" for b in payload)
        lines.append(f"  static constexpr uint8_t p{idx}[] = {{{hex_bytes}}};")
        lines.append(f"  write(0x{addr:08X}u, p{idx}, sizeof(p{idx}));")
    lines.append(HEADER_EPILOG)
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--empty", action="store_true", help="Generate an empty no-op ApplyUfcOfflineMemory header.")
    group.add_argument("--patch-toml", type=Path, help="Generate from a Xenia-format .patch.toml file.")
    group.add_argument("--bin-diff", nargs=2, type=Path, metavar=("ORIG_BIN", "MOD_BIN"),
                       help="Generate from the byte diff of two decrypted memory images.")
    parser.add_argument("--base-address", type=lambda x: int(x, 0), default=0x82000000,
                        help="Virtual base address for --bin-diff (default: 0x82000000).")
    parser.add_argument("--output", type=Path, required=True, help="Output header path.")
    args = parser.parse_args()

    if args.empty:
        runs: list[tuple[int, bytes]] = []
    elif args.patch_toml:
        runs = parse_patch_toml(args.patch_toml)
    else:
        runs = diff_images(args.bin_diff[0], args.bin_diff[1], args.base_address)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(render_header(runs), encoding="utf-8", newline="\n")
    print(f"Generated {args.output} ({len(runs)} range(s), {sum(len(p) for _, p in runs)} byte(s))")
    return 0


if __name__ == "__main__":
    sys.exit(main())
