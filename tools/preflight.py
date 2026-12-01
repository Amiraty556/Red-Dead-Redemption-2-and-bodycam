#!/usr/bin/env python3
"""Bodycam County preflight: the sheets are the source of truth.

Build gate:   python tools/preflight.py --allow-unverified
Release gate: python tools/preflight.py

Checks:
  - every sheet has columns/rows and every declared cell is filled;
  - native hashes in sheets/natives.json match the constants in src/main.cpp;
  - hook patterns are well formed;
  - systems, encounters, weapons and bodycam rows cross-resolve;
  - every check named in checks/recipe.json is really reported by the mod;
  - strict mode also requires every row verified and the built .asi + README.
Exit 0 = clean, 1 = findings (fix the sheets, not the checker).
"""
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SHEETS = ROOT / "sheets"
STRICT = "--allow-unverified" not in sys.argv
ALLOW_EMPTY = {
    "systems": {"natives", "hooks", "dependsOn"},
}
SHEET_NAMES = ["natives", "hooks", "systems", "weapons", "encounters", "bodycam"]
findings = []
unverified = []


def load(name):
    with open(SHEETS / f"{name}.json", encoding="utf-8") as f:
        return json.load(f)


def empty(v):
    return v is None or (isinstance(v, str) and not v.strip()) or (isinstance(v, list) and not v)


def row_id(row, i):
    return row.get("id") or row.get("codeName") or f"row{i}"


sheets = {}
for name in SHEET_NAMES:
    try:
        sheets[name] = load(name)
    except FileNotFoundError:
        findings.append(f"FATAL: sheet missing: {name}.json")
    except json.JSONDecodeError as e:
        findings.append(f"FATAL: {name}.json is not valid JSON: {e}")
if findings:
    print("\n".join(findings))
    sys.exit(1)

# ---- 1. shape and fill -----------------------------------------------------
for name, sheet in sheets.items():
    cols = sheet.get("columns")
    rows = sheet.get("rows")
    if not cols or not rows:
        findings.append(f"{name}: missing columns or rows")
        continue
    seen = set()
    for i, row in enumerate(rows):
        rid = row_id(row, i)
        if rid in seen:
            findings.append(f"{name}/{rid}: duplicate id")
        seen.add(rid)
        for c in cols:
            if c not in row:
                findings.append(f"{name}/{rid}: column '{c}' absent")
            elif empty(row[c]) and c not in ALLOW_EMPTY.get(name, set()):
                findings.append(f"{name}/{rid}: cell '{c}' empty")
        for k in row:
            if k not in cols:
                findings.append(f"{name}/{rid}: field '{k}' not in columns")

by_id = {
    name: {row_id(r, i): r for i, r in enumerate(s.get("rows", []))}
    for name, s in sheets.items()
}
natives = by_id["natives"]
hooks = by_id["hooks"]
systems = by_id["systems"]
weapons = by_id["weapons"]
encounters = by_id["encounters"]

# ---- 2. natives: shape, uniqueness, source parity --------------------------
code = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
constants = {
    m.group(1): m.group(2)
    for m in re.finditer(r"constexpr\s+uint64_t\s+([A-Z0-9_]+)\s*=\s*(0x[0-9A-Fa-f]{16});", code)
}
for nid, n in natives.items():
    if not re.fullmatch(r"0x[0-9A-F]{16}", n["hash"]):
        findings.append(f"natives/{nid}: hash '{n['hash']}' is not 0x + 16 hex")
    code_name = n["codeName"]
    if code_name not in constants:
        findings.append(f"natives/{nid}: codeName '{code_name}' is not a constant in src/main.cpp")
    elif constants[code_name].lower() != n["hash"].lower():
        findings.append(
            f"natives/{nid}: sheet hash {n['hash']} != src/main.cpp {constants[code_name]}"
        )
for code_name, value in constants.items():
    if code_name not in {n["codeName"] for n in natives.values()}:
        findings.append(f"src/main.cpp: native constant '{code_name}' ({value}) is not in natives.json")

# ---- 3. hooks --------------------------------------------------------------
PATTERN = re.compile(r"^([0-9A-F]{2}|\?)( ([0-9A-F]{2}|\?))+$")
for hid, h in hooks.items():
    if not PATTERN.fullmatch(h["pattern"]):
        findings.append(f"hooks/{hid}: pattern malformed")
    if h["status"] != "verified":
        unverified.append(f"hooks/{hid}: status={h['status']}")

# ---- 4. cross references ---------------------------------------------------
for sid, s in systems.items():
    for n in s["natives"]:
        if n not in natives:
            findings.append(f"systems/{sid}: native '{n}' not in natives.json")
    for h in s["hooks"]:
        if h not in hooks:
            findings.append(f"systems/{sid}: hook '{h}' not in hooks.json")
    for d in s["dependsOn"]:
        if d not in systems:
            findings.append(f"systems/{sid}: dependsOn '{d}' does not resolve")

for wid, w in weapons.items():
    if not re.fullmatch(r"WEAPON_[A-Z0-9_]+", w["rdr2Weapon"]):
        findings.append(f"weapons/{wid}: rdr2Weapon '{w['rdr2Weapon']}' malformed")

for cid, c in encounters.items():
    if c["weaponRef"] not in weapons:
        findings.append(f"encounters/{cid}: weaponRef '{c['weaponRef']}' does not resolve")

# ---- 5. verified cells -----------------------------------------------------
for name in ["natives", "systems", "weapons", "encounters", "bodycam"]:
    for rid, row in by_id[name].items():
        if row.get("verified") is not True:
            unverified.append(f"{name}/{rid}: verified=false")

# ---- 6. recipe + reported checks ------------------------------------------
recipe_path = ROOT / "checks" / "recipe.json"
if not recipe_path.exists():
    findings.append("checks/recipe.json missing")
else:
    recipe = json.loads(recipe_path.read_text(encoding="utf-8"))
    games = {g["slug"]: g["role"] for g in recipe.get("games", [])}
    if games.get("red-dead-redemption-2") != "primary":
        findings.append("recipe: red-dead-redemption-2 must be the primary game")
    if games.get("custom-bodycam") != "companion":
        findings.append("recipe: custom-bodycam must be the required companion")
    if recipe.get("mode") != "installed":
        findings.append("recipe: mode must be installed")
    if not any(r.get("kind") == "loader" and r.get("id") == "ultimate-asi-loader"
               for r in recipe.get("requirements", [])):
        findings.append("recipe: missing ultimate-asi-loader requirement")
    if not any(m.get("from") == "BodycamCounty.asi" and m.get("to") == "{game}"
               for m in recipe.get("mappings", [])):
        findings.append("recipe: BodycamCounty.asi must map to {game}")
    if recipe.get("launch", {}).get("kind") != "game":
        findings.append("recipe: launch must be kind game")
    reported = set(re.findall(r'TestReport\("([a-z0-9-]+)"', code))
    for check in recipe.get("test", {}).get("checks", []):
        if check not in reported:
            findings.append(f"recipe: test check '{check}' is never reported by src/main.cpp")

# ---- 7. strict release gate ------------------------------------------------
if STRICT:
    asi = ROOT / "build" / "BodycamCounty.asi"
    if not asi.exists() or asi.stat().st_size < 500_000:
        findings.append("release: build/BodycamCounty.asi missing or too small")
    if not (ROOT / "README.md").exists():
        findings.append("release: README.md missing")

# ---- report ----------------------------------------------------------------
print(f"preflight ({'RELEASE gate, strict' if STRICT else 'build gate, unverified allowed'}):")
print(f"  sheets: {len(sheets)}  rows: {sum(len(s['rows']) for s in sheets.values())}")
if unverified:
    print(f"  unverified ({len(unverified)}):")
    for u in unverified:
        print("    -", u)
if findings:
    print(f"  FINDINGS ({len(findings)}):")
    for f in findings:
        print("    !", f)
    sys.exit(1)
if STRICT and unverified:
    print("  ! strict mode: unverified cells block release")
    sys.exit(1)
print("  CLEAN" + ("" if not STRICT else " - release allowed"))
sys.exit(0)
