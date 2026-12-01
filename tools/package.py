#!/usr/bin/env python3
"""Package the release zip Melty uploads: the ASI plus its docs.

The recipe maps only BodycamCounty.asi into the game folder; the docs travel
with the release for the listing and for anyone reading the zip.
"""
import hashlib
import zipfile
from pathlib import Path

VERSION = "1.0.0"
ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "dist" / f"BodycamCounty-{VERSION}.zip"
FILES = [
    (ROOT / "build" / "BodycamCounty.asi", "BodycamCounty.asi"),
    (ROOT / "README.md", "README.md"),
    (ROOT / "CREDITS.md", "CREDITS.md"),
    (ROOT / "LICENSE", "LICENSE"),
    (ROOT / "NOTICE", "NOTICE"),
    (ROOT / "MODLOG.md", "MODLOG.md"),
    (ROOT / "docs" / "CONTRACT.md", "docs/CONTRACT.md"),
]

OUT.parent.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile(OUT, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for src, name in FILES:
        if not src.exists():
            raise SystemExit(f"missing: {src}")
        z.write(src, name)

size = OUT.stat().st_size
digest = hashlib.sha256(OUT.read_bytes()).hexdigest()
print(f"packaged: {OUT}")
print(f"  {size:,} bytes  sha256 {digest}")
