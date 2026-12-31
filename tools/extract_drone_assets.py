#!/usr/bin/env python3
"""Extract real multirotor models, materials, and textures into an asset-only PBO.

Uses workshop item 2988099206 (EVG Drones). The asset PBO keeps the original
prefix (evg_drones) and excludes config.bin, scripts, GUI, and sound files so no
third-party classes or scripts are loaded by the game.
"""

from __future__ import annotations

import argparse
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))

from pack_pbo import pack_pbo, read_pbo  # noqa: E402

DEFAULT_PBO = Path(
    "/var/home/a/.var/app/com.valvesoftware.Steam/.local/share/Steam/"
    "steamapps/workshop/content/221100/2988099206/Addons/evg_drones.pbo"
)
KEEP_EXTS = {".p3d", ".paa", ".rvmat"}
PREFIX = "evg_drones"


def extract(src_pbo: Path, out_pbo: Path) -> Path:
    props, files = read_pbo(src_pbo)
    prefix = props.get("prefix") or PREFIX
    if prefix != PREFIX:
        raise SystemExit(f"unexpected source prefix {prefix}")

    staging = out_pbo.parent / f".{out_pbo.stem}_staging"
    if staging.exists():
        for old in staging.rglob("*"):
            if old.is_file():
                old.unlink()
    staging.mkdir(parents=True, exist_ok=True)

    kept = 0
    for name, data in files.items():
        p = Path(name)
        if p.suffix.lower() not in KEEP_EXTS:
            continue
        dest = staging / Path(*name.replace("/", "\\").split("\\"))
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        kept += 1
    if kept == 0:
        raise SystemExit("no model or texture files found in source PBO")

    pack_pbo(staging, out_pbo, prefix)
    _, out_files = read_pbo(out_pbo)
    for k in out_files:
        if k.lower().endswith((".c", ".bin", ".ogg", ".edds")):
            raise SystemExit(f"unexpected non-asset file in output PBO: {k}")
    shutil.rmtree(staging)
    print(f"Packed {len(out_files)} asset files into {out_pbo} ({out_pbo.stat().st_size} bytes)")
    return out_pbo


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--src-pbo", type=Path, default=DEFAULT_PBO)
    ap.add_argument("--out", type=Path, default=ROOT / "assets" / "OD_EVGModels.pbo")
    args = ap.parse_args()
    extract(args.src_pbo, args.out)


if __name__ == "__main__":
    main()
