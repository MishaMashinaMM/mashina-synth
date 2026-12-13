#!/usr/bin/env python3
"""Build self-contained STUDIO sequencer emulator; never creates FM1 firmware."""
import base64, os, subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/"build/studio-emulator"
OUT.mkdir(parents=True,exist_ok=True)
wasm=OUT/"studio.wasm"
subprocess.run([os.environ.get("WASM_CC","clang"),"--target=wasm32","-std=c99","-O2",
    "-ffreestanding","-fno-builtin","-nostdlib","-Wl,--no-entry","-Wl,--export-memory",
    "-Wl,--export-dynamic","-Wl,-z,stack-size=65536","-Wl,--initial-memory=524288",
    str(ROOT/"studio/emulator.c"),"-o",str(wasm)],check=True)
template=(ROOT/"studio/emulator.html").read_text()
assert template.count("__STUDIO_WASM_BASE64__")==1
(OUT/"index.html").write_text(template.replace("__STUDIO_WASM_BASE64__",base64.b64encode(wasm.read_bytes()).decode()))
print("Standalone STUDIO emulator:",OUT/"index.html", "WASM bytes:",wasm.stat().st_size)
