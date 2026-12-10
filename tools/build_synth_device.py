#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build only the explicitly marked SYNTH clean-install candidate."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import build
import fm1pkg_make as pkg

ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT)
seed=(ROOT/"build/factory/factory.nor").read_bytes()
assert len(seed)==0x100000
assert seed[0x97000:0x97004]==b"MSD5" or seed[0x98000:0x98004]==b"MSD5"
for key,value in build.SDK_SHA256.items():
    assert hashlib.sha256(pkg.sdk_file(key)).hexdigest()==value, key
for flag in ("FELUCCA_LIB32","FELUCCA_LIB32_WRITE","FELUCCA_LIB96","FELUCCA_PROJECT_REFS",
             "FELUCCA_PROJECT_REFS_WRITE","FELUCCA_PROJECT_REFS_FORMAT","FELUCCA_CLEAN_INSTALL_LAYOUT",
             "FELUCCA_INITIALIZED_UPDATE","FELUCCA_PUBLIC_LAYOUT","FELUCCA_FLASH_DIAG"):
    os.environ[flag]="0"
os.environ.update(FELUCCA_FLASH="1",FELUCCA_OTA="1",FELUCCA_NO_SEQUENCER="1",MASHINA_BLE_EXPERIMENT="1")
sha=subprocess.check_output(["git","rev-parse","HEAD"],text=True).strip()
build.PRODUCT="FM-1_918"
build.VERSION="SYNTH-"+sha[:7]
p=ROOT/"firmware/loader/loader.c"
s=p.read_text().replace('"ota-FM-1_900"','"ota-FM-1_918"')
old="#define FL_RANGE_OK(off, n)"
lines=s.splitlines()
i=next(i for i,l in enumerate(lines) if l.startswith(old))
lines[i]='#include "../../synth/install_layout.h"\n#define FL_RANGE_OK(off,n) (MS_INSTALL_PAYLOAD(off,n)||MS_INSTALL_RECORD(off,n)||MS_INSTALL_IN(off,n,MS_INSTALL_MARKER,MS_INSTALL_END))'
p.write_text("\n".join(lines)+"\n")
(ROOT/"firmware/loader/ldr_core.c").write_text((ROOT/"synth/synth_loader_core.c").read_text().replace('#include "install_layout.h"','#include "../../synth/install_layout.h"'))
build.generate()
ota=build.build_loader()
app,syms,dis,rt=build.build_app()
errors,notes=build.check(app,syms,dis,rt)
for n in notes: print(n)
assert not errors,errors
free=build.APP_SLOT-len(app)
print("SYNTH writable image",len(app),"bytes; free",free)
assert free>=32768,"32 KiB engineering reserve required"
flash=bytearray(pkg.flash_image(app,pkg.KEY,b"MASHINA-SYNTH-MSD5-CLEAN-0001".ljust(32,b"\0")))
flash.extend(b"\xff"*(0xff000-len(flash)))
for lo,hi in ((0x8b000,0x93000),(0x97000,0xe0000),(0xe5000,0xe8000)):
    assert all(b==255 for b in flash[lo:hi])
    flash[lo:hi]=seed[lo:hi]
flash[0xfe000:0xfe020]=b"MASHINA-SYNTH-MSD5-READY-0001".ljust(32,b"\0")
for off in range(0x4f00,0xff000,4096):
    r=flash[off:off+80]
    assert not (r[6:8]==b"AT" and int.from_bytes(r[:2],"little") and int.from_bytes(r[:2],"little")==pkg.crc16(r[2:80])),hex(off)
out=ROOT/"build/installer"
out.mkdir(parents=True,exist_ok=True)
name="mashina-synth-trial.fwsc"
data=pkg.ufw(flash,ota,build.PRODUCT)
(out/name).write_bytes(data)
(out/"manifest.json").write_text(json.dumps({"file":name,"sha256":hashlib.sha256(data).hexdigest(),"size":len(data),"commit":sha,"product":build.PRODUCT,"status":"device-trial"},indent=2)+"\n")
(out/"package.json").write_text('{"type":"module"}\n')
# Version the complete module graph, not just the page URL: Android
# Chrome and the Pages CDN can otherwise mix old JS with new HTML.
ota_name=f"fm1ota-{sha[:12]}.js"
pkg_name=f"fm1pkg-{sha[:12]}.js"
src=ROOT/"web/installer"
page=(src/"index.html").read_text().replace("./fm1ota.js","./"+ota_name)
(out/"index.html").write_text(page)
(out/ota_name).write_text((src/"fm1ota.js").read_text().replace("./fm1pkg.js","./"+pkg_name))
shutil.copyfile(src/"fm1pkg.js",out/pkg_name)
shutil.copyfile(ROOT/"LICENSES/Apache-2.0.txt",out/"Apache-2.0.txt")
shutil.copyfile(ROOT/"LICENSE",out/"LICENSE")
shutil.copyfile(ROOT/"build/factory/factory.smp",out/"factory.smp")
print("Candidate package prepared; physical validation still required")
