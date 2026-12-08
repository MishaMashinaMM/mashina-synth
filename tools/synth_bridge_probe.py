#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Patch a disposable checkout to link SYNTH into the inherited audio path.
No runnable image or installer is authorized; old UI/store is still present."""
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/"firmware"/"src"

def replace(p,old,new):
    s=p.read_text()
    assert s.count(old)==1,(p,old)
    p.write_text(s.replace(old,new,1))

def inject(p,signature,code):
    s=p.read_text()
    pattern=re.escape(signature)+r"\s*\{"
    s,n=re.subn(pattern,lambda m:m[0]+"\n    "+code+"\n",s,count=1)
    assert n==1,(p,signature)
    p.write_text(s)

replace(SRC/"felucca.c",'#include "voice.c"','#include "../../synth/fm1_bridge.c"\n#include "voice.c"')
replace(SRC/"main.c","    audio_init();","    ms_fm1_init();\n    audio_init();")
voice=SRC/"voice.c"
for name in ("trk_note_on","trk_note_on_raw"):
    inject(voice,f"static void {name}(track_t *t, uint32_t note, uint32_t vel)","ms_fm1_on(t,note,vel); return;")
for name in ("trk_note_off","trk_note_off_raw"):
    inject(voice,f"static void {name}(track_t *t, uint32_t note)","ms_fm1_off(t,note); return;")
inject(voice,"static void trk_all_off(track_t *t)","ms_fm1_stop(t);")
inject(voice,"static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)","return ms_fm1_render(t,out,n);")
# Keep render serial until event/voice ownership is designed for two cores.
# Force the old mixer to process blocks even though old voice slots are empty.
replace(SRC/"fx.c","if (!perf && mix_hush())","if (0 && !perf && mix_hush())")
replace(SRC/"fx.c","if (!mc_off && mc_live()) {","if (0 && !mc_off && mc_live()) {")
# Disable the old engine-only factory and speech facilities, which are
# still reachable through the inherited editor/storage/UI. They must never
# populate a new SYNTH recipe. The inherited callers remain for now.
inject(SRC/"mashina_factory_records.h",
       "static int mashina_factory_decode(uint32_t slot,uint8_t *out)",
       "(void)slot; (void)out; return 1;")
inject(SRC/"sing.c","static void sing_init(void)","return;")
inject(SRC/"sing.c",
       "static uint32_t sy_word(uint32_t lang, const char *w, uint32_t n, uint8_t *out, uint32_t *ns)",
       "(void)lang; (void)w; (void)n; (void)out; *ns=0; return 0;")
inject(SRC/"sing.c",
       "static void lyr_dice(const track_t *t, uint32_t lang, uint32_t seed, char *out, uint32_t max)",
       "(void)t; (void)lang; (void)seed; if(max) out[0]=0; return;")
# Keep the original hot RAM whitelist and safety checks.
print("SYNTH note events -> shared pool -> per-track mixer connected for compile-only probe")
