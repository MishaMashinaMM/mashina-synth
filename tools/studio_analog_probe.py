#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Prepare a disposable ANALOG-only host experiment. Never package or flash."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "firmware" / "src"

def replace(path, old, new):
    s = path.read_text()
    if s.count(old) != 1:
        raise RuntimeError(f"{path}: expected one match for {old!r}")
    path.write_text(s.replace(old, new, 1))

# The original SYNTH sample/graph bridge is intentionally not applied.
# Preserve engine IDs and legacy declarations needed by the inherited
# host translation unit, but make only ANALOG reachable through the table.
p = SRC / "engines.c"
replace(p, '#include "eng_analog.c"', '#include "eng_analog.c"\n#include "../../studio/drum_engine.inc"')
s = p.read_text()
s, n = re.subn(
    r"(static const engine_t \*const ENGINES\[NENGINES\] = \{).*?\n\};",
    lambda m: m[1] + "\n    &ENG_ANALOG,\n" +
        ",\n".join(["    &ENG_STUDIO_DRUM" if i == 14 else "    &ENG_GONE" for i in range(1,21)]) + "\n};",
    s, count=1, flags=re.S)
if n != 1:
    raise RuntimeError("engine table not found")
p.write_text(s)
replace(p,
    "static int eng_ok(uint32_t e) { return e < NENGINES && (FELUCCA_FM4 || e != ENGI_DIGITAL) && !eng_gone(e); }",
    "static int eng_ok(uint32_t e) { return e == 0u || (FS == 22050 && e == STUDIO_DRUM_ID); }")
replace(SRC / "core.h", "|| e == ENGI_ANIMAL;", "|| (FS != 22050 && e == ENGI_ANIMAL);")
p = SRC / "eng_analog.c"
replace(p, "    v->s[0] = v->s[1] = 0;                            /* filter */",
        "    v->s[0] = v->s[1] = 0;                            /* filter */\n"
        "    v->s[3] = v->s[7] = 0; /* STUDIO: invalidate filter cache and topology */")
sig = "static void analog_dispatch(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)\n{"
replace(p, sig,
    '#include "../../studio/analog_lean.inc"\n' + sig +
    "\n    if (studio_lean_enabled) { studio_analog_render(t,v,out,n,m); return; }")
# Only in this disposable host experiment: allow synthetic admission of
# 32 notes. This is not a change to the physical deadline governor.
replace(SRC / "voice.c", "#define VOICES_2CORE 16u", "#define VOICES_2CORE 32u")
# Keep whole-track ownership and the existing core-1 dispatch/join/fault
# protocol. Replace only partition choice at the fixed internal rate.
p = SRC / "fx.c"
sig = "static __attribute__((noinline)) uint32_t mc_split(uint32_t c1)"
src = p.read_text()
start = src.index(sig)
body = src.index("{",start)
src = src[:start] + '#include "../../studio/track_split.inc"\n' + src[start:body+1] + """
#if FS == 22050
    uint32_t cost22[6]={0};
    for(unsigned t=0;t<NPART && t<trk_live;++t){
        uint32_t v=mc_cost(&trk[t]);
        if(v)cost22[t]=mc_tk[t]+v*MC_VW;
    }
    return studio_track_split(cost22,c1,mc_mask_last);
#endif
""" + src[body+1:]
p.write_text(src)
print("STUDIO host probe prepared: six inherited tracks, ANALOG only, no SYNTH bridge.")
