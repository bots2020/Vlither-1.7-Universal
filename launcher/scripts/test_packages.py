#!/usr/bin/env python3
import hashlib
import json
from pathlib import Path, PurePosixPath
import zipfile

base = Path(__file__).resolve().parents[1] / "resources" / "packages"
manifest = json.loads((base / "manifest.json").read_text(encoding="utf-8"))
assert len(manifest["packages"]) == 4
for name, info in manifest["packages"].items():
    blob = (base / info["archive"]).read_bytes()
    assert len(blob) == info["size"]
    assert hashlib.sha256(blob).hexdigest() == info["sha256"]
    with zipfile.ZipFile(base / info["archive"]) as z:
        assert z.testzip() is None
        assert len(z.namelist()) == len(set(z.namelist())) == len(info["files"])
        for f in info["files"]:
            p = PurePosixPath(f["path"])
            assert not p.is_absolute() and all(x not in ("", ".", "..") and ":" not in x for x in p.parts)
            assert p.name.lower() not in ("settings.dat", "vlither.log")
            data = z.read(f["path"])
            assert len(data) == f["size"] and hashlib.sha256(data).hexdigest() == f["sha256"]
        assert "licenses/Poppins-OFL.txt" in z.namelist()
    print(name, "OK")
