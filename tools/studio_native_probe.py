#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Prepare a compile-only native STUDIO checkout; no packaging or flash."""
import runpy
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
# This script also installs the host-tested renderer and track scheduler.
runpy.run_path(str(ROOT/"tools/studio_analog_probe.py"))
SRC=ROOT/"firmware/src"

def replace(path,old,new):
    s=path.read_text()
    assert s.count(old)==1,(path,old)
    path.write_text(s.replace(old,new,1))

# The inherited clock switch depends on RAM/flash-controller helpers
# even with persistent storage compiled out. Keep those HAL definitions,
# but reject all NOR erase/program ranges and omit storage/OTA code.
p=SRC/"felucca.c"
replace(p,"/* --------------------------------------------- storage, update, editor --- */\n#if FELUCCA_FLASH",
        "/* --------------------------------------------- storage, update, editor --- */\n"
        "#if !FELUCCA_FLASH\n"
        "#define FL_RANGE_OK(off,n) 0\n"
        "#if FELUCCA_DUAL_CORE\n"
        "#define FL_PARK() fm1_mc_park()\n"
        "#endif\n"
        '#include "fm1_flash.h"\n'
        '#include "fm1_clk320.h"\n'
        "#endif\n"
        "#if FELUCCA_FLASH")

p=SRC/"audio.c"
replace(p,"#define HALF_WORDS (HALF_FRAMES * 2u)",
        '#include "../../studio/output_rate.inc"\n'
        '#if FS != 22050 || FELUCCA_UAC\n'
        '#error "STUDIO compile probe requires fixed 22k synthesis and no USB audio"\n'
        '#endif\n'
        '_Static_assert(HALF_FRAMES % STUDIO_OUTPUT_FRAMES == 0, "whole output blocks in DMA half");\n'
        'static studio_output_state studio_dac_state;\n'
        '#define HALF_WORDS (HALF_FRAMES * 2u)')
replace(p,"    mix_block(out, n);","    studio_output_block(&studio_dac_state,out);")
replace(p,"for (b = 0; b < HALF_FRAMES; b += CTL)",
        "for (b = 0; b < HALF_FRAMES; b += STUDIO_OUTPUT_FRAMES)")
replace(p,"audio_block(o + 2u * b, CTL);",
        "audio_block(o + 2u * b, STUDIO_OUTPUT_FRAMES);")
s=p.read_text()
assert s.count("HALF_FRAMES * 1000000u / FS")==12
p.write_text(s.replace("HALF_FRAMES * 1000000u / FS",
                       "HALF_FRAMES * 1000000u / STUDIO_OUTPUT_RATE"))
replace(p,"    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);",
        "    memset(&studio_dac_state,0,sizeof studio_dac_state);\n"
        "    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);")

# Keep one consistent engine selection and basic startup sounds. No legacy
# project restore is permitted in this compile-only image.
p=SRC/"engines.c"
replace(p,"return e >= NENGINES ? 0u : eng_gone(e) ? ENGI_PHYS_TO : !eng_ok(e) ? ENGI_FM6 : e;",
        "return e == STUDIO_DRUM_ID ? STUDIO_DRUM_ID : 0u;")
s=p.read_text()
import re
s,n=re.subn(r"static const uint8_t TRK_DEF\[NPART\]\[3\] = \{.*?\};",
           "static const uint8_t TRK_DEF[NPART][3] = {{0,1,0},{0,9,0},{0,10,0},{0,2,0},{0,18,0},{14,0,0}};",
           s,count=1,flags=re.S)
assert n==1
p.write_text(s)
replace(p,"static uint32_t eng_vis(uint32_t n) { return ENGINE_ORDER[n % NENG_SHOWN]; }",
        "static uint32_t eng_vis(uint32_t n) { return n % 2u ? STUDIO_DRUM_ID : 0u; }")
# Native UI probe offers just the two engines, with fixed track roles.
p=SRC/"core.h"
s=p.read_text()
s,n=re.subn(r"#define NENG_SHOWN .*?\*/", "#define NENG_SHOWN 2u", s,count=1,flags=re.S)
assert n==1
p.write_text(s)
p=SRC/"engines.c"
s=p.read_text()
s,n=re.subn(r"static const uint8_t ENGINE_ORDER\[NENG_SHOWN\] = \{.*?\};",
           "static const uint8_t ENGINE_ORDER[NENG_SHOWN] = {0,STUDIO_DRUM_ID};",
           s,count=1,flags=re.S)
assert n==1
p.write_text(s)
replace(SRC/"ui.c", "static void set_engine_of(track_t *t, uint32_t ei)\n{",
        "static void set_engine_of(track_t *t, uint32_t ei)\n{\n"
        "    ei = t == &trk[5] ? STUDIO_DRUM_ID : 0u;")
p=SRC/"main.c"
replace(p,"autosave_boot(boot_clean);","/* STUDIO compile-only: never restore a legacy session. */")
# The SYNTH preferences callback belongs to its separate storage bridge.
# STUDIO's probe has no persistent settings.
replace(SRC/"ui_menu.c",
        "ms_device_pref_changed(); /* SYNTH device preferences; never write legacy layout */",
        "/* STUDIO probe: settings are volatile. */")
# Native baseline picks the existing BLEP oscillators and exact filter
# cache. Test alternatives separately once actual timing is available.
p=ROOT/"studio/wave_table.inc"
replace(p,"static unsigned studio_table_enabled = 1;",
        "static unsigned studio_table_enabled = 0;")
p=ROOT/"studio/filter_lean.inc"
replace(p,"static unsigned studio_filter_mode;",
        "static unsigned studio_filter_mode = 1;")
print("Native 22k audio bridge prepared; hardware deadlines remain 44.1k.")

# Linked application mode: still a compile-only audit, with no package.
# Keep the legacy build untouched outside this disposable checkout.
import sys
if "--linked" in sys.argv:
    # Only native 16-row strips and inherited text/calibration/OTA/crash
    # helpers reach the canvas. Keep 64 rows (more than those text heights).
    replace(SRC/"gfx.c","#define CV_MAX (240u * 150u)","#define CV_MAX (240u * 64u)")
    p=SRC/"felucca.c"
    replace(p,"#define FL_RANGE_OK(off,n) 0",
        "static volatile uint8_t studio_write_unlock,studio_ota_unlock;\n"
        "static volatile uint32_t sn_flash_stage,sn_flash_off;\n"
        "#define FL_RANGE_OK(off,n) ((studio_write_unlock && FL_IN(off,n,0x97000u,0xE0000u)) || (studio_ota_unlock && FL_IN(off,n,0xE0000u,0xE5000u)))")
    # OTA-only service: no legacy editor or storage implementation.
    replace(p,'#if FELUCCA_OTA && !FELUCCA_FLASH\n#error "FELUCCA_OTA needs FELUCCA_FLASH"\n#endif',
        '/* STUDIO: OTA has its own bounded HAL, legacy storage disabled. */')
    replace(p,'#include "project.c"',
        '#if !FELUCCA_FLASH\n#undef FL_LED_QUIET\n#define FL_LED_QUIET() fm1__led_lines(0)\n#include "storage_hw.c"\n#endif\n#include "project.c"')
    replace(p,'#include "editor.c"              /* web editor SysEx (needs the OTA SysEx plumbing) */',
        '/* STUDIO: legacy editor intentionally absent. */')
    replace(p,'#include "main.c"','#include "../../studio/native.inc"\n#include "main.c"')
    # Report the exact storage substage if the hardware faults again.
    p=SRC/"storage_hw.c"
    s=p.read_text()
    start=s.index("static int st_erase(")
    end=s.index("static int st_prog(",start)
    erase=s[start:end]
    erase=erase.replace("    lcd_sync();","    if(studio_write_unlock)sn_flash_stage=0x12;\n    lcd_sync();")
    erase=erase.replace("    f = irq_save();","    if(studio_write_unlock)sn_flash_stage=0x13;\n    f = irq_save();")
    erase=erase.replace("    FL_LED_QUIET();","    if(studio_write_unlock)sn_flash_stage=0x14;\n    FL_LED_QUIET();")
    erase=erase.replace("    audio_silence();","    if(studio_write_unlock)sn_flash_stage=0x15;\n    audio_silence();")
    erase=erase.replace("    rc = FL_FAR(fl_erase4k_ram)","    if(studio_write_unlock)sn_flash_stage=0x16;\n    rc = FL_FAR(fl_erase4k_ram)")
    erase=erase.replace("    irq_restore(f);","    if(studio_write_unlock)sn_flash_stage=0x17;\n    irq_restore(f);")
    p.write_text(s[:start]+erase+s[end:])
    p=SRC/"main.c"
    replace(p,"    t0 = fm1_ticks();\n    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)",
        '    str_cpy(b, "PHASE ", 8);hex8(b+6,sn_flash_stage);\n'
        '    draw_text_line(10,184,220,&AF_M,b,UI_CRASH_INK,UI_CRASH_BG,0);\n'
        '    str_cpy(b, "ADDR ", 8);hex8(b+5,sn_flash_off);\n'
        '    draw_text_line(10,204,220,&AF_M,b,UI_CRASH_INK,UI_CRASH_BG,0);\n'
        '    t0 = fm1_ticks();\n    while ((uint32_t)(fm1_ticks() - t0) < 8000u * 1000u * FM1_TICKS_PER_US)')
    p=SRC/"seq.c"
    replace(p,"static void events_block(uint32_t n)\n{",
        "static void studio_audio_events(uint32_t n);\n"
        "static void events_block(uint32_t n)\n{\n"
        "    studio_audio_events(n);return;")
    p=SRC/"main.c"
    replace(p,"    cpu_clock();","    cpu_cfg |= CPU_320;\n    cpu_clock();")
    replace(p,"    if (flash_ok)\n        ota_boot_cleanup();",
        "    studio_ota_boot();\n    /* bounded OTA staging cleanup */")
    replace(p,"            if (flash_ok)\n                ota_session();",
        "            studio_native_upgrade();")
    # Replace old splash and product identity while preserving UBOOT recovery.
    replace(p,"    draw_splash();",
        '    lcd_fill(0,0,240,240,0);\n    draw_text_line(0,98,240,&AF_M,"MASHINA STUDIO",0xFFFF,0,1);\n'
        '    draw_text_line(0,124,240,&AF_S,FELUCCA_VERSION,0x3652,0,1);')
    p=SRC/"usb.c"
    replace(p,"#define USB_STR_PRODUCT 5u", "#define USB_STR_PRODUCT 9u")
    replace(p,"static const uint8_t STR_PROD[] = {16, 3, 'M', 0, 'A', 0, 'S', 0, 'H', 0, 'I', 0, 'N', 0, 'A', 0};",
        "static const uint8_t STR_PROD[] = {30, 3, 'M', 0, 'A', 0, 'S', 0, 'H', 0, 'I', 0, 'N', 0, 'A', 0, ' ', 0, 'S', 0, 'T', 0, 'U', 0, 'D', 0, 'I', 0, 'O', 0};")
    p=SRC/"main.c"
    replace(p,"    kb_boot_hold = 0;","    kb_boot_hold = 0;\n    studio_native_boot();")
    # No old UI draw/input or autosave/project poll can reach the new store.
    s=p.read_text()
    s=s.replace("ui_input();","studio_native_poll();").replace("ui_draw();","studio_native_draw();")
    s=s.replace("ed_service();","/* STUDIO: legacy editor disabled */")
    s=s.replace("        ui_leds();","        studio_native_leds();")
    for call in ("settings_poll();","autosave_poll();","mutate_poll();","song_poll();"):
        s=s.replace(call,"/* STUDIO: legacy poll disabled */")
    p.write_text(s)
    print("STUDIO linked main-loop controller and bounded native flash adapter prepared; no package.")
