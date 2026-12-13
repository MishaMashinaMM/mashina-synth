#!/usr/bin/env python3
"""Create an isolated one-device STUDIO engineering candidate.
No factory NOR image and no data-layout reset tag are embedded.
Never publish a release or overwrite SYNTH Pages from this builder.
"""
import hashlib,json,os,shutil,subprocess,sys
from pathlib import Path
import build
import fm1pkg_make as pkg
ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT)
assert os.environ.get("STUDIO_DEVICE_TRIAL")=="ONE-FM1-BACKUP-FIRST"
assert os.environ.get("GITHUB_REF")=="refs/heads/studio-analog-probe"
for name,sha in build.SDK_SHA256.items():
    assert hashlib.sha256(pkg.sdk_file(name)).hexdigest()==sha,name
source=subprocess.check_output(["git","rev-parse","HEAD"],text=True).strip()
out=ROOT/"build/studio-trial"
shutil.rmtree(out,ignore_errors=True)
out.mkdir(parents=True)
# No other firmware configuration is allowed in this dedicated builder.
for flag in ("FELUCCA_LIB32","FELUCCA_LIB32_WRITE","FELUCCA_LIB96","FELUCCA_PROJECT_REFS",
             "FELUCCA_PROJECT_REFS_WRITE","FELUCCA_PROJECT_REFS_FORMAT","FELUCCA_CLEAN_INSTALL_LAYOUT",
             "FELUCCA_INITIALIZED_UPDATE","FELUCCA_PUBLIC_LAYOUT","FELUCCA_FLASH_DIAG","FELUCCA_OTA_DRYRUN","FELUCCA_OTA_RAMONLY"):
    os.environ[flag]="0"
subprocess.run([sys.executable,"tools/studio_native_probe.py","--linked"],check=True)
subprocess.run([sys.executable,"tools/build_studio_native.py","--linked"],check=True)
app=(build.OUT/"felucca.bin").read_bytes()
assert build.APP_SLOT-len(app)>=32768
version="ST04-"+source[:7]
assert version.encode() in app and b"FM-1_923" in app, "compiled revision/identity missing"
# Keep standard app-only loader and narrow its physical write allowance.
# Only known application window and update-record cleanup sectors.
p=ROOT/"firmware/loader/loader.c"
s=p.read_text().replace('"ota-FM-1_900"','"ota-FM-1_923"')
lines=s.splitlines()
i=next(i for i,l in enumerate(lines) if l.startswith("#define FL_RANGE_OK(off, n)"))
lines[i]="#define FL_RANGE_OK(off,n) (FL_IN(off,n,0x4000u,0x93000u) || FL_IN(off,n,0xE4000u,0xE5000u) || FL_IN(off,n,0xE8000u,0xE9000u))"
p.write_text("\n".join(lines)+"\n")
ota=build.build_loader()
assert b"ota-FM-1_923" in (build.LDR/"loader.bin").read_bytes(), "loader identity missing"
# No special layout tag: old data retained during transfer. Native format
# is a separate deliberate two-step panel confirmation after boot.
image=pkg.flash_image(app,pkg.KEY)
assert len(image)<=0x97000
raw=pkg.ufw(image,ota,"FM-1_923")
candidate=out/"mashina-studio-trial04.fwsc"
candidate.write_bytes(raw)
# Real package loader simulation with a different application byte fixture.
# This is not a real rollback firmware; never upload it.
fixture=bytearray(app)
for off in (0x20000-0x4120,0x30000-0x4120):
    assert off<len(fixture)
    fixture[off]^=1
old=build.OUT/"studio-loader-fixture.fwsc"
old.write_bytes(pkg.ufw(pkg.flash_image(bytes(fixture),pkg.KEY),ota,"FM-1_923"))
subprocess.run(["cc","-O2","-std=c11","-fsanitize=address,undefined","-fno-omit-frame-pointer","-no-pie",
    "tests/ldr_test.c","-o","build/studio-ldr-test"],check=True)
for a,b in ((old,candidate),(candidate,old)):
    subprocess.run(["build/studio-ldr-test",str(a),str(b),hex(build.APP_SLOT)],check=True)
old.unlink()
(out/"manifest.json").write_text(json.dumps({"file":candidate.name,"size":len(raw),"sha256":hashlib.sha256(raw).hexdigest(),
    "commit":source,"version":version,"product":"FM-1_923","status":"device-trial"},indent=2)+"\n")
from studio_installer import make as make_installer
make_installer(out)
shutil.copyfile(ROOT/"LICENSE",out/"LICENSE")
shutil.copyfile(ROOT/"LICENSES/Apache-2.0.txt",out/"Apache-2.0.txt")
(out/"README.txt").write_text("""MASHINA STUDIO — TRIAL 04 DIAGNOSTIC
Not hardware validated. Use only one FM1, keep another on stable firmware.
Before installation export/verify a full backup with your current firmware.
Extract ZIP and open index.html in Chrome; enable SysEx and detect one FM1.
If Web MIDI is unavailable, run python -m http.server 8765 in this folder
and open http://localhost:8765/ in Chrome.
Keep USB connected throughout. Do not install while the device is playing or editing.
Verify the ST04- revision shown on the FM1 matches the installer before FORMAT.
On first boot STUDIO displays a separate FORMAT warning. Short OCT+ arms,
hold OCT+ confirms; OCT- cancels. This makes old data inaccessible.
Both OCT keys held 5 seconds retain UBOOT recovery. USB OTA remains available.
Use your previous firmware's installer/package to return, restore your backup.
No Bluetooth, USB audio, Web Library or hardware performance validation yet.
""")
print("STUDIO candidate created after native and two-direction package loader gates:",candidate)
