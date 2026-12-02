#!/usr/bin/env python3
"""Create deterministic, independently verifiable launcher payloads.

This is a build-time tool; the player does not need Python.  It intentionally
excludes configuration, logs, and source files from player installations.
"""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "launcher" / "resources" / "packages"
PACKAGES = {
    "vulkan-x64": (ROOT / "builds/Vulkan/x64", "Vlither-1.7-Vulkan-x64.exe"),
    "vulkan-x86": (ROOT / "builds/Vulkan/x86", "Vlither-1.7-Vulkan-x86.exe"),
    "directx11-x64": (ROOT / "Vlither DirectX 64 bits", "Vlither-1.7-DirectX11-x64.exe"),
    "directx11-x86": (ROOT / "Vlither DirectX 32 bits", "Vlither-1.7-DirectX11-x86.exe"),
}

def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()

def included(rel: PurePosixPath) -> bool:
    if any(part.startswith(".") for part in rel.parts):
        return False
    if rel.name.lower() in {"settings.dat", "vlither.log"}:
        return False
    return rel.suffix.lower() not in {".vert", ".frag", ".hlsl", ".pdb"}

def package(name: str, root: Path, executable: str) -> dict:
    if not (root / executable).is_file():
        raise FileNotFoundError(root / executable)
    entries = []
    for path in sorted(root.rglob("*")):
        if path.is_symlink():
            raise ValueError(f"Symbolic link is not allowed in a package: {path}")
        if not path.is_file():
            continue
        rel = PurePosixPath(path.relative_to(root).as_posix())
        if not included(rel):
            continue
        if rel.is_absolute() or any(p in ("", ".", "..") or ":" in p for p in rel.parts):
            raise ValueError(f"Unsafe path: {rel}")
        data = path.read_bytes()
        entries.append((str(rel), data))
    license_dir = ROOT / "launcher/resources/licenses"
    for path in sorted(license_dir.glob("*.txt")):
        entries.append(("licenses/" + path.name, path.read_bytes()))
    required = {executable, "LICENSE", "app/res/textures/icon_s.png", "app/res/fonts/Poppins-Regular.ttf"}
    missing = required - {name for name, _ in entries}
    if missing:
        raise ValueError(f"{name}: missing required resources: {sorted(missing)}")
    OUT.mkdir(parents=True, exist_ok=True)
    archive = OUT / (name + ".zip")
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for rel, data in entries:
            info = zipfile.ZipInfo(rel, (2024, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            z.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(archive) as z:
        if z.testzip() is not None:
            raise ValueError(f"Corrupt ZIP: {archive}")
        for rel, data in entries:
            if digest(z.read(rel)) != digest(data):
                raise ValueError(f"Hash mismatch in {archive}: {rel}")
    blob = archive.read_bytes()
    return {"archive": archive.name, "sha256": digest(blob), "size": len(blob),
            "executable": executable,
            "files": [{"path": rel, "size": len(data), "sha256": digest(data)} for rel, data in entries]}

def main() -> int:
    payloads = {key: package(key, *value) for key, value in PACKAGES.items()}
    (OUT / "manifest.json").write_text(json.dumps({"format": 1, "packages": payloads}, indent=2) + "\n", encoding="utf-8")
    for key, info in payloads.items():
        print(f"{key}: {info['size']} bytes, {len(info['files'])} files, SHA-256 {info['sha256']}")
    return 0

if __name__ == "__main__":
    sys.exit(main())
