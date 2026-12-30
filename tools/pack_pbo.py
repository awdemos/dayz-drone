#!/usr/bin/env python3
"""Pack and verify DayZ .pbo archives with $PREFIX$ handling and SHA-1 trailer."""

from __future__ import annotations

import argparse
import hashlib
import struct
from pathlib import Path


def pack_pbo(src: Path, out: Path, prefix: str, extra_props: dict[str, str] | None = None) -> Path:
    src = src.resolve()
    files = sorted(
        (p for p in src.rglob("*") if p.is_file() and p.name not in ("$PREFIX$", "$PBOPREFIX$")),
        key=lambda p: p.relative_to(src).as_posix().lower(),
    )
    if not files:
        raise ValueError(f"no files to pack in {src}")

    header = bytearray()
    header += b"\x00" + struct.pack("<5I", 0x56657273, 0, 0, 0, 0)
    props = {"product": "dayz", "prefix": prefix, "version": "1.0.0"}
    if extra_props:
        props.update(extra_props)
    for k, v in props.items():
        header += k.encode("ascii") + b"\x00" + str(v).encode("ascii") + b"\x00"
    header += b"\x00"

    entries: list[tuple[bytes, bytes]] = []
    for p in files:
        rel = p.relative_to(src).as_posix().replace("/", "\\")
        rel_bytes = rel.encode("ascii")
        data = p.read_bytes()
        header += rel_bytes + b"\x00" + struct.pack("<5I", 0, 0, 0, 0, len(data))
        entries.append((rel_bytes, data))
    header += b"\x00" + struct.pack("<5I", 0, 0, 0, 0, 0)
    body = b"".join(data for _, data in entries)
    raw = bytes(header) + body
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(raw + b"\x00" + hashlib.sha1(raw).digest())
    return out


def read_pbo(path: Path) -> tuple[dict[str, str], dict[str, bytes]]:
    data = path.read_bytes()
    trailer = b"\x00" + hashlib.sha1(data[:-21]).digest()
    if len(data) < 21 or data[-21:] != trailer:
        raise ValueError("PBO SHA-1 trailer mismatch")

    pos = 0
    props: dict[str, str] = {}
    pos = 21
    while True:
        end = data.index(b"\x00", pos)
        key = data[pos:end].decode("ascii")
        pos = end + 1
        if not key:
            break
        vend = data.index(b"\x00", pos)
        props[key] = data[pos:vend].decode("ascii")
        pos = vend + 1

    headers: list[tuple[str, int]] = []
    while True:
        end = data.index(b"\x00", pos)
        fname = data[pos:end].decode("ascii")
        pos = end + 1
        vals = struct.unpack("<5I", data[pos : pos + 20])
        pos += 20
        size = vals[4]
        if not fname:
            break
        headers.append((fname, size))

    out: dict[str, bytes] = {}
    for fname, size in headers:
        out[fname] = data[pos : pos + size]
        pos += size
    return props, out


def main() -> None:
    ap = argparse.ArgumentParser(description="Pack a DayZ PBO archive")
    ap.add_argument("src", type=Path)
    ap.add_argument("out", type=Path)
    ap.add_argument("--prefix", default=None)
    args = ap.parse_args()
    prefix_file = args.src / "$PREFIX$"
    prefix = args.prefix or (
        prefix_file.read_text(encoding="utf-8").strip() if prefix_file.exists() else args.src.name
    )
    pack_pbo(args.src, args.out, prefix)
    props, files = read_pbo(args.out)
    print(f"Packed {len(files)} files into {args.out} (prefix={props.get('prefix')})")


if __name__ == "__main__":
    main()
