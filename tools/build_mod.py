#!/usr/bin/env python3
"""Build @DayZOpenDrone mod folder with PBO into dist/."""

from __future__ import annotations

import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))

from pack_pbo import pack_pbo, read_pbo  # noqa: E402
from validate_enforce import validate_tree  # noqa: E402


def build(out_root: Path | None = None) -> Path:
    src = ROOT / "mod" / "DayZOpenDrone"
    issues = validate_tree(src)
    if issues:
        for it in issues:
            print(f"{it.file}:{it.line} [{it.code}] {it.message}", file=sys.stderr)
        raise SystemExit(1)

    out_root = out_root or (ROOT / "dist")
    mod_dir = out_root / "@DayZOpenDrone"
    addons_dir = mod_dir / "Addons"
    addons_dir.mkdir(parents=True, exist_ok=True)
    pbo_path = addons_dir / "DayZOpenDrone.pbo"
    pack_pbo(src, pbo_path, "DayZOpenDrone")

    asset_pbo = ROOT / "assets" / "OD_EVGModels.pbo"
    if asset_pbo.exists():
        shutil.copy2(asset_pbo, addons_dir / asset_pbo.name)
        print(f"Included asset PBO {asset_pbo.name} ({asset_pbo.stat().st_size} bytes)")

    mod_cpp = ROOT / "mod" / "mod.cpp"
    if mod_cpp.exists():
        shutil.copy2(mod_cpp, mod_dir / "mod.cpp")

    props, files = read_pbo(pbo_path)
    if props.get("prefix") != "DayZOpenDrone":
        raise RuntimeError("unexpected PBO prefix")
    print(f"Built {pbo_path} ({pbo_path.stat().st_size} bytes, {len(files)} files)")
    print(f"Mod folder ready to copy: {mod_dir}")
    return mod_dir


if __name__ == "__main__":
    build()
