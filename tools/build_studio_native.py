#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compile/link audit only. Never call packaging, loader or release code."""
import os
import subprocess
import sys
from pathlib import Path
import build

ROOT=Path(__file__).resolve().parents[1]
os.environ.update(STUDIO_INTERNAL_RATE="22050",FELUCCA_FLASH="0",
                  FELUCCA_OTA="1" if "--linked" in sys.argv else "0",FELUCCA_UAC="0",
                  FELUCCA_NO_SEQUENCER="1",MASHINA_BLE_EXPERIMENT="0")
build.VERSION="STUDIO-PROBE"
if "--linked" in sys.argv:
    build.PRODUCT="FM-1_924"
    build.VERSION="ST05-"+subprocess.check_output(["git","rev-parse","--short=7","HEAD"],text=True).strip()
build.generate()
subprocess.run([sys.executable,str(ROOT/"tools/gen_studio_waves.py"),
                str(build.GEN/"studio_waves.h")],check=True)
build.tc("cc", *build.CFLAGS, "-std=c99", "-c", ROOT/"tests/studio_core_native.c",
         "-o", build.OUT/"studio_core_native.o")
print("STUDIO sequencer core target object compiled (not linked, no HAL binding)")
image,syms,dis,rt=build.build_app()
errors,notes=build.check(image,syms,dis,rt)
errors+=build.mmio_check()
for note in notes: print(note)
for error in errors: print("FAIL:",error)
if errors: raise SystemExit("STUDIO native gates failed")
print("STUDIO native compile-only audit passed; NO installer generated")
