#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Disposable compile-only probe, NEVER a runnable or installable firmware."""
import argparse
import json
import re
from pathlib import Path
from size_fns import definitions

SRC = Path(__file__).resolve().parents[1] / "firmware" / "src"
LEGACY = sorted(SRC.glob("eng_*.c"))

def sever():
    p = SRC / "engines.c"
    old = p.read_text()
    assert re.search(r"#define NENGINES 21\b", (SRC / "core.h").read_text())
    pattern = r"(static const engine_t \*const ENGINES\[NENGINES\] = \{).*?\n\};"
    new, n = re.subn(pattern, r"\1\n" + ",\n".join(["    &ENG_GONE"] * 21) + "\n};", old, count=1, flags=re.S)
    assert n == 1 and new != old
    p.write_text(new)
    print("Disconnected every legacy engine descriptor (21 IDs, 14 active engines).")

def inventory(symbols):
    names = {}
    for p in LEGACY:
        for name in definitions(p.read_text()):
            names.setdefault(name, []).append(p.name)
    linked = {}
    for line in symbols.read_text().splitlines():
        m = re.match(r"^([0-9a-fA-F]+)\s+.*?\s+(\.[\w.]+)\s+([0-9a-fA-F]+)\s+(\S+)$", line)
        if m and m[4] in names and int(m[3],16):
            linked[m[4]] = {"bytes": int(m[3],16), "section": m[2], "source": names[m[4]]}
    consumers = {}
    for p in SRC.glob("*.c"):
        if p in LEGACY:
            continue
        clean = re.sub(r"/\*.*?\*/|//[^\n]*", " ", p.read_text(), flags=re.S)
        found = sorted(set(re.findall(r"\b[A-Za-z_]\w*\b", clean)) & names.keys())
        if found:
            consumers[p.name] = found
    print(json.dumps({"linked_exact_names": linked, "source_consumers": consumers}, indent=2))

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--sever", action="store_true")
    ap.add_argument("--symbols", type=Path)
    a = ap.parse_args()
    if a.sever:
        sever()
    if a.symbols:
        inventory(a.symbols)
