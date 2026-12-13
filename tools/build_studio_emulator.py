#!/usr/bin/env python3
"""Build self-contained STUDIO sequencer + inherited DSP WASM in a disposable tree."""
import base64, os, shutil, subprocess, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/"build/studio-emulator"
OUT.mkdir(parents=True,exist_ok=True)
def run(*a,**kw): subprocess.run([str(x) for x in a],check=True,**kw)
def compile_wasm(src,out,extra=(),mem=524288,exports=("--export-all",)):
    run(os.environ.get("WASM_CC","clang"),"--target=wasm32","-std=gnu99","-O2",
        "-ffreestanding","-fno-builtin","-nostdlib","-Wl,--no-entry","-Wl,--export-memory",
        "-Wl,-z,stack-size=65536",f"-Wl,--initial-memory={mem}",
        *("-Wl,"+x for x in exports),*extra,src,"-o",out)
wasm=OUT/"studio.wasm"
compile_wasm(ROOT/"studio/emulator.c",wasm)
dsp=OUT/"studio-dsp.wasm"
with tempfile.TemporaryDirectory(prefix="studio-dsp-") as d:
    tmp=Path(d)
    shutil.copytree(ROOT,tmp,dirs_exist_ok=True,ignore=shutil.ignore_patterns(".git","build","node_modules","__pycache__"))
    # Only DSP headers, no font fetch or packaging.
    normal=tmp/"build/gen";normal.mkdir(parents=True)
    run("python3","tools/gen_lyrics.py",normal/"felucca_lyrics.h",cwd=tmp)
    run("python3","tools/gen_fm6_patches.py",normal/"felucca_fm6.h",cwd=tmp)
    run("python3","tools/gen_drum_maps.py","firmware/src/gen_tables.c","firmware/src/song_dice.c",normal/"gen_drum_maps.h",normal/"dice_bars.h",normal/"gen_bass.h",cwd=tmp)
    run("python3","tools/studio_analog_probe.py",cwd=tmp)
    gen=tmp/"build/studio22";gen.mkdir(parents=True)
    run("python3","tools/gen_tables.py",gen/"felucca_tables.h",cwd=tmp,env={**os.environ,"STUDIO_INTERNAL_RATE":"22050"})
    run("python3","tools/gen_studio_waves.py",gen/"studio_waves.h",cwd=tmp)
    host=(tmp/"tests/hostsim.c").read_text()
    # Same DSP translation unit as hostsim, omit POSIX/WAV/test code.
    core=host[host.index('#include "felucca_tables.h"'):host.index('#define inst (trk[0])')]
    core=core.replace("#undef memset\n#undef memcpy\n#undef memcmp\n","")
    init=host[host.index("static void host_tracks_init("):host.index("/* A saved SAMPLE PERC sound")]
    prefix='#include <stdint.h>\n#include <stddef.h>\n#define __attribute__(x)\n#define memset felucca_memset\n#define memcpy felucca_memcpy\n#define memcmp felucca_memcmp\n'
    # Firmware libc is used directly in freestanding wasm; no host stdio/stdlib.
    source=tmp/"tests/studio_dsp_web.c"
    source.write_text(prefix+core+init+'\n#include "../studio/dsp_bridge.inc"\n'
        '#undef memset\n#undef memcpy\n#undef memcmp\n'
        'void *memset(void *p,int c,unsigned n){return felucca_memset(p,c,n);}\n'
        'void *memcpy(void *p,const void *q,unsigned n){return felucca_memcpy(p,q,n);}\n'
        'int memcmp(const void *p,const void *q,unsigned n){return felucca_memcmp(p,q,n);}\n')
    exports=["--export="+x for x in ("studio_dsp_init","studio_dsp_preset","studio_dsp_set","studio_dsp_get","studio_dsp_mix","studio_dsp_note","studio_dsp_panic","studio_dsp_render","studio_dsp_frames","studio_dsp_voices","studio_dsp_steals")]
    compile_wasm(source,dsp,extra=("-w","-DFELUCCA_NO_SEQUENCER=1","-DMASHINA_WEIGHTED_POLY=1",f"-I{gen}",f"-I{tmp/'build/gen'}",f"-I{tmp/'firmware/src'}"),mem=16777216,exports=exports)
template=(ROOT/"studio/emulator.html").read_text()
for marker,src in (("__STUDIO_WASM_BASE64__",wasm),("__STUDIO_DSP_BASE64__",dsp)):
    assert template.count(marker)==1,marker
    template=template.replace(marker,base64.b64encode(src.read_bytes()).decode())
(OUT/"index.html").write_text(template)
print("Standalone STUDIO emulator:",OUT/"index.html","sequencer/DSP WASM bytes:",wasm.stat().st_size,dsp.stat().st_size)
