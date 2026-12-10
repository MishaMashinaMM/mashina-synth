#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Patch a disposable checkout to link SYNTH into the inherited audio path.
Default native build stays read-only; --device-test uses the dedicated installation marker."""
from pathlib import Path
import re
import argparse

ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/"firmware"/"src"
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--web", action="store_true", help="isolated RAM-backed Web Emulator compile probe")
parser.add_argument("--device-test",action="store_true",help="SYNTH clean-install candidate; dedicated package builder only")
args=parser.parse_args()
WEB=args.web
DEVICE=args.device_test
assert not (WEB and DEVICE)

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

# Match the actual four-track instrument; old project format is deliberately
# not supported. This is a size-only probe, not a runnable legacy UI.
replace(SRC/"core.h","#define NPART 6","#define NPART 4")
replace(SRC/"midi_control.c",'_Static_assert(NTRK == 6, "MIDI ownership has six track bits");','_Static_assert(NTRK > 0 && NTRK <= 6, "MIDI owner bits fit below pedal flag");')
if WEB:
    # Use the exact same controller, mixer and note-event path as the
    # target probe, but never include the physical NOR adapter.
    replace(ROOT/"tests"/"hostsim.c",
            '#include "../firmware/src/voice.c"',
            '#include "../synth/fm1_bridge.c"\n'
            '#include "../firmware/src/voice.c"')
    replace(SRC/"project.c",
            "static void persist_boot(void)                    /* before settings_init / panel_init */\n{",
            "static void persist_boot(void)\n{\n    flash_ok=0;settings_fresh();return;")
    web=ROOT/"web"/"emu"/"felucca_web.c"
    replace(web, "static void web_power_on(void)\n{",
            'static void ms_web_init(void);\nstatic void web_power_on(void)\n{')
    # hostsim suppresses GCC attributes until the original export boundary.
    # Keep the sample functions on the same side of that boundary as web_boot.
    replace(web, "#undef __attribute__\n", '#undef __attribute__\n#include "../../synth/web_sample_pool.c"\n')
    replace(web, "    audio_init();", "    ms_web_init();\n    audio_init();")
    # Legacy flash APIs must not overwrite the new catalog. The SYNTH
    # adapter owns the simulated NOR and implements its own range gate.
    inject(web, "static int st_erase(uint32_t off)", "(void)off;return -8;")
    inject(web, "static int st_prog(uint32_t off, const void *src, uint32_t n)       /* NOR: a write only clears bits */", "(void)off;(void)src;(void)n;return -8;")
    # Do not restore inherited legacy sessions over the SYNTH graph.
    replace(ROOT/"web"/"emu"/"felucca_web.c",
            "    autosave_boot(boot_clean);",
            "    /* SYNTH RAM probe: no legacy autosave restore. */")
else:
    replace(SRC/"felucca.c",'#include "voice.c"','#include "../../synth/fm1_bridge.c"\n#include "voice.c"')
    # Compile the physical read-only XIP backend, not the RAM demo.
    replace(SRC/"felucca.c",'#include "storage_hw.c"','#include "storage_hw.c"\n#include "../../synth/fm1_nor.c"')
    replace(SRC/"main.c","    audio_init();","    (void)ms_hw_synth_init();\\n    audio_init();")
    if DEVICE:
        replace(SRC/"felucca.c",'#include "fm1_flash.h"','#define MS_DEVICE_TEST 1\\nstatic volatile uint8_t ms_hw_write_gate;\\n#include "fm1_flash.h"')
    replace(SRC/"main.c","    autosave_boot(boot_clean);","    /* SYNTH does not restore old session data. */")
    # Old flash writers must never be reachable in this probe. At the lowest
    # driver gate permit only updater staging, not legacy or SYNTH writes.
    replace(ROOT/"firmware"/"hal"/"fm1_flash.h",
            "#define FL_RANGE_OK(off, n) (FL_STORE_OK(off, n) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI) || FL_LIB32_OK(off,n))",
            ("#define FL_RANGE_OK(off, n) (FL_IN(off,n,FL_OTA_LO,FL_OTA_HI)||(ms_hw_write_gate&&(FL_IN(off,n,0x8b000u,0x93000u)||FL_IN(off,n,0x97000u,0xe0000u)||FL_IN(off,n,0xe5000u,0xe8000u)||FL_IN(off,n,0xfc000u,0xfe000u))))" if DEVICE else "#define FL_RANGE_OK(off, n) FL_IN(off, n, FL_OTA_LO, FL_OTA_HI)"))
    replace(SRC/"project.c","static void persist_boot(void)                    /* before settings_init / panel_init */\n{",
           """static void persist_boot(void)
    {
        uint32_t ms_irq=irq_save();
        uint32_t ms_id=FL_FAR(fl_jedec_ram)();
        irq_restore(ms_irq);
        flash_ok=ms_id==0x856014u||ms_id==0xB36014u;
        settings_fresh();return;""")
voice=SRC/"voice.c"
# Keep the inherited bounded timing queue, but all SYNTH tracks are melodic.
inject(voice,"static int timing_is_drum(uint32_t engine)","(void)engine;return 0;")
inject(voice,"static void trk_note_on(track_t *t, uint32_t note, uint32_t vel)",
       "if(!ms_sample_changing&&!t->p[P_MUTE]&&!drum_delay_enqueue(t,note,vel))ms_fm1_on(t,note,vel);return;")
inject(voice,"static void trk_note_on_raw(track_t *t, uint32_t note, uint32_t vel)","ms_fm1_on(t,note,vel);return;")
inject(voice,"static void trk_note_off(track_t *t, uint32_t note)",
       "if(!drum_delay_release(t,note))ms_fm1_off(t,note);return;")
inject(voice,"static void trk_note_off_raw(track_t *t, uint32_t note)","ms_fm1_off(t,note);return;")
inject(voice,"static void trk_all_off(track_t *t)","ms_fm1_stop(t);")
inject(voice,"static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)","return ms_fm1_render(t,out,n);")
# Local keyboard dispatch, not MIDI-channel broadcast. Keep splash, UI
# layer, and naming key handling in the inherited edge scanner.
seq=SRC/"seq.c"
replace(seq,"    keys_strum(CTL);", """    /* Muting stops this track immediately and drops its key ownership.
     * Unmuting does not re-trigger already held keys. */
    uint32_t mute=0, avail=0;
    for(unsigned i=0;i<MS_TRACKS;++i) {
        if(i>=trk_live || trk[i].p[P_MUTE]) mute|=1u<<i;
        else avail|=1u<<i;
        if((mute&(1u<<i))&&!(ms_mute_seen&(1u<<i))) ms_fm1_stop(&trk[i]);
    }
    ms_mute_seen=(uint8_t)mute;
    keys_strum(CTL);""")
replace(seq,"            else if (song.grid)", """            else if (!song.grid) {
                unsigned mask=ms_local_targets(ms_local_mode,song.sel,avail);
                /* The SYNTH keybed is chromatic, independent of legacy
                 * engine key maps. Zone sees untransposed key + octave. */
                int32_t source=53+(int32_t)k+12*(int32_t)song.octave;
                kb_note[k]=KB_SILENT;
                if(source>=0&&source<=127) for(unsigned i=0;i<MS_TRACKS;++i) {
                    if(!(mask&(1u<<i))||!midi_zone_accept(i,(uint32_t)source,100)) continue;
                    int32_t pitch=source+midi_transpose[i];
                    if(pitch<0||pitch>127) continue;
                    if(ms_local_press(&ms_keybed,k,i,(unsigned)pitch)&&!midi_note_held(&trk[i],(unsigned)pitch))
                        input_on(&trk[i],(unsigned)pitch,midi_sound_velocity(i,100));
                }
                continue;
            }
            else if (song.grid)""")
replace(seq,"            if (kb_note[k] == KB_SILENT) {\n                lv.kb", """            for(unsigned i=0;i<MS_TRACKS;++i) {
                int pitch=ms_local_release(&ms_keybed,k,i);
                if(pitch>=0&&!midi_note_held(&trk[i],(unsigned)pitch))
                    input_off(&trk[i],(unsigned)pitch);
            }
            if (kb_note[k] == KB_SILENT) {
                lv.kb""")
inject(SRC/"midi_control.c","static int midi_local_held(const track_t *t, uint32_t note)",
       "if(ms_local_held(&ms_keybed,trk_index(t),note)) return 1;")
inject(SRC/"midi_control.c","static int midi_track_held(uint32_t track)",
       "if(ms_local_track_held(&ms_keybed,track)) return 1;")
# Every SYNTH track is melodic, irrespective of the retired engine ID.
replace(SRC/"midi_control.c","pitch = (int32_t)note + ((drum_track(t) || t->eng_req == ENGI_DRUMLAB) ? 0 : midi_transpose[i]);",
        "pitch = (int32_t)note + midi_transpose[i];")
# HOME retains the old SELECT navigation and macros. The Controls page
# uses the actual SYNTH live controls instead of retired engine parameters.
replace(SRC/"ui_draw.c","static void ui_draw_body(uint32_t counting)\n{",
        '#include "../../synth/fm1_pages.c"\nstatic void ui_draw_body(uint32_t counting)\n{')
replace(SRC/"ui_draw.c","    if (ui.confirm == CF_DICE_ALL) {                    /* (0.8.5) GEN:",
        """    {unsigned sec=ms_ui_section();if(sec){ms_ui_draw_pages(sec);return;}ms_ui_draw_signature=UINT32_MAX;ms_arp_sig=UINT32_MAX;ms_save_view=255;ms_glo_invalidate();ms_save_invalidate();}
    if (ui.confirm == CF_DICE_ALL) {                    /* (0.8.5) GEN:""")
replace(SRC/"ui_input.c","if (!lay && (s = panel_enc(EN_PRESET)) != 0) {\n        if (gen_on())",
        """if (!lay && (s = panel_enc(EN_PRESET)) != 0) {
        unsigned sec=ms_ui_section();
        if(sec==MS_UI_LFO&&ms_pages.page[sec]==2) {
            ms_pages.route[song.sel]=(uint8_t)clamp((int32_t)ms_pages.route[song.sel]+s,0,15);ui.force=1;
        } else if(sec==MS_UI_EDIT) {
            ms_pages.edit_target[song.sel]=(uint8_t)clamp((int32_t)ms_pages.edit_target[song.sel]+s,0,MS_EDIT_PATCH);ui.force=1;
        } else if(sec || (!ui.home&&!ui.menu&&!dlg_on()&&nav_sec()==SEC_GLO)) { /* PRESET unused in GLO */ }
        else if (gen_on())""")
replace(SRC/"ui_input.c","        else\n            nav_select(s);",
        """        else {
            unsigned sec=ms_ui_section();
            if(sec==MS_UI_SAVE){ms_save_cancel();nav_select(s);ui.act=0;}
            else if(sec&&sec!=MS_UI_HOME&&sec!=MS_UI_GLO) {
                ms_ui_select(sec,song.sel,s);ui.force=1;
            } else nav_select(s);
        }""")
replace(SRC/"ui_input.c","        if (home_macros()) {                            /* (0.8.5) HOME's MACROS / ROUTES:",
        """        {unsigned sec=ms_ui_section();
        if(sec==MS_UI_SAVE){ms_save_turn(k,s);continue;}
        if(sec==MS_UI_ARP){ms_arp_turn(k,s);continue;}
        if(sec==MS_UI_GLO) {
            ms_glo_turn(k,s);continue;
        }
        if(sec) {
            unsigned sample_change=sec==MS_UI_SEL&&(!ms_ui_page(sec,song.sel)||k<2);
            if(sample_change)ms_sample_begin();
            uint32_t irq=irq_save();
            int changed=ms_control_turn(&ms_fm1_pool,song.sel,sec,ms_ui_page(sec,song.sel),ms_ui_target(sec,song.sel),k,s);
            irq_restore(irq);if(sample_change)ms_sample_end();
            if(changed){if(sec!=MS_UI_HOME&&!(sec==MS_UI_ENV&&ms_ui_page(sec,song.sel)==0))drum_delay_drop_track(song.sel);ui.hot_col=(uint8_t)k;ui.hot_t=40;ui.force=1;}
            continue;
        }}
        if (home_macros()) {                            /* (0.8.5) HOME's MACROS / ROUTES:""")
# PLAY owns a separate render panel, independent of the retired transport.
replace(SRC/"ui_input.c","    fm6_poll();                                         /* FM6: PTCH turned -> its patch */",
        "    if(ms_render_panel(pressed))return;\n    if(ms_samples_panel(pressed))return;\n    fm6_poll();                                         /* FM6: PTCH turned -> its patch */")
inject(SRC/"ui_draw.c","static void ui_draw_body(uint32_t counting)",
       "if(ms_render_open){ms_render_draw();return;}if(ms_samples_open){ms_samples_draw();return;}")
# SAVE owns OCT confirmation and never invokes inherited project actions.
replace(SRC/"ui_input.c","oct = oct_taps(pressed, ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open());",
        "if(!ms_save_on()&&ms_save_action)ms_save_cancel();\n    oct = oct_taps(pressed, ms_save_on() || ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open());")
replace(SRC/"ui_input.c","if (act_cols() || layer_set_open() || gen_on())",
        "if (ms_save_on() || act_cols() || layer_set_open() || gen_on())")
replace(SRC/"ui_input.c","if (gen_on() && (oct & 2u)) {",
        "if(ms_save_on()){if(oct)ms_save_oct(oct);ui.act=0;} else if (gen_on() && (oct & 2u)) {")
# Prevent legacy SAVE action selection by page entry.
replace(SRC/"ui_lens.c","if (PAGES[i].graph == GR_USER || PAGES[i].graph == GR_SLOTS)",
        "if (sec!=SEC_SAVE && (PAGES[i].graph == GR_USER || PAGES[i].graph == GR_SLOTS))")
# Preserve the REC 700 ms toggle; the four physical shortcuts load
# SYNTH projects, not legacy project sections.
replace(SRC/"ui_input.c", "int result = project_live_sounds(slot[i]);\n                    if (result == 2) ui_message(\"INVALID PROJECT\");", """int result = ms_hw_recall(slot[i]);
                    static const char *const names[4]={"PROJECT A","PROJECT B","PROJECT C","PROJECT D"};
                    ui_message(result==0?names[i]:result==1?"EMPTY PROJECT":"INVALID PROJECT");
                    ui.force=1u;""")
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
print("SYNTH note events -> shared pool -> per-track mixer connected for "+("RAM-only web" if WEB else "FM1 compile-only")+" probe")


# REC keeps its established panel and seven-byte rows, but target IDs now
# name SYNTH graph parameters instead of inherited engine parameter numbers.
replace(SRC/"midi_control.c","static int __attribute__((noinline)) cm_apply(uint32_t ch, uint32_t cc, uint32_t value)",
        '#include "../../synth/fm1_macros.c"\nstatic int __attribute__((noinline)) cm_apply(uint32_t ch, uint32_t cc, uint32_t value)')
inject(SRC/"midi_control.c","static int __attribute__((noinline)) cm_apply(uint32_t ch, uint32_t cc, uint32_t value)",
       "return ms_macro_apply_midi(ch,cc,value);")
replace(SRC/"ui_input.c","static uint32_t cm_settle_ms;",
        'static uint32_t cm_settle_ms;\n#include "../../synth/fm1_macro_capture.c"')
inject(SRC/"ui_input.c","static void cm_knob_cap(track_t *t, uint32_t id)","(void)t;(void)id;return;")
replace(SRC/"ui_input.c","        if(sec==MS_UI_SAVE){ms_save_turn(k,s);continue;}",
        "        if(cm_wait==2){ms_macro_capture_ui(sec,k);continue;}\n        if(sec==MS_UI_SAVE){ms_save_turn(k,s);continue;}")
# Replace destination text and suspension test while retaining table geometry.
replace(SRC/"ui_draw.c",'    uint32_t ti = r[1] >> 4, id = r[3], engine = r[2];',
        '    uint32_t ti = r[1] >> 4;')
replace(SRC/"ui_draw.c",'''            if (ti < NTRK && id < P_COUNT && engine < NENGINES) {
                const char *label = param_desc_of(engine, id)->label;
                str_cpy(b + 3, label ? label : "?", 7);
            } else str_cpy(b + 3, "?", 7);''',
        '''            str_cpy(b + 3, ms_macro_short(r), 8);''')
replace(SRC/"ui_draw.c",'ti < NTRK && eng_idx(trk[ti].eng_req) != engine ? "S" : "Y";',
        '!ms_macro_enabled(r) ? "S" : "Y";')
replace(SRC/"ui_draw.c",'''            uint32_t ti = r[1] >> 4;
            uint8_t status = !(r[4] & CM_ON) ? 0u :
                ti < NTRK && eng_idx(trk[ti].eng_req) != r[2] ? 2u : 1u;''',
        '''            uint8_t status = !(r[4] & CM_ON) ? 0u : !ms_macro_enabled(r) ? 2u : 1u;''')
replace(SRC/"ui_draw.c",'    else cv_text(6, 30 + CAP_IN(S, 10), &AF_S, "SELECT ROW / ALGO ON-OFF", T_ACCENT);',
        '''    else if(cm_count){char dest[40];ms_macro_destination(cm_rows[cm_pick],dest,sizeof dest);
        cv_text_in(6,30+CAP_IN(S,10),228,&AF_S,dest,T_ACCENT,T_BG);}
    else cv_text(6, 30 + CAP_IN(S, 10), &AF_S, "SELECT ROW / ALGO ON-OFF", T_ACCENT);''')
replace(SRC/"ui_draw.c",'int full = !cc_open || first != cc_first_old || cm_count != cc_count_old ||',
        'int full = !cc_open || cm_pick != cc_pick_old || first != cc_first_old || cm_count != cc_count_old ||')

replace(SRC/"ui_draw.c","static void draw_cc_macro_cell(uint32_t i, uint32_t row, uint32_t col)",
        '#include "../../synth/fm1_macro_labels.c"\nstatic void draw_cc_macro_cell(uint32_t i, uint32_t row, uint32_t col)')

# Local and MIDI input use the same arpeggiator. Do not re-trigger during PANIC.
inject(seq,"static void input_on(track_t *t, uint32_t note, uint32_t vel)","if(ms_sample_changing)return;")
replace(seq,"    arp_remove(t, note);                            /* both: the note may have started in the */\n    trk_note_off(t, note);                          /* other mode (ARP switched while held) */",
        """    if(t->p[P_AMODE]){
        arp_remove(t,note);
        if(!t->nheld)arp_off(t);
    }else trk_note_off(t,note);""")
# Encode generated MIDI pitch + 1, so MIDI 0 is not mistaken for idle.
replace(seq,"rec_release(t, t->arp_ch[i]);","rec_release(t, t->arp_ch[i]-1u);")
replace(seq,"seq_note_off(t, t->arp_ch[i]);","seq_note_off(t, t->arp_ch[i]-1u);")
replace(seq,"t->arp_note = (uint8_t)nt;","t->arp_note = (uint8_t)(nt+1u);")
replace(seq,"t->arp_ch[i - 1u] = (uint8_t)nt;","t->arp_ch[i - 1u] = (uint8_t)(nt+1u);")
s=seq.read_text()
assert s.count("seq_note_off(t, t->arp_note);")==2
s=s.replace("seq_note_off(t, t->arp_note);","if(t->arp_note)seq_note_off(t,t->arp_note-1u);")
seq.write_text(s)
replace(seq,"rec_release(t, t->arp_note);","rec_release(t, t->arp_note-1u);")
replace(seq,"t->arp_note = (uint8_t)list[j];","t->arp_note = (uint8_t)(list[j]+1u);")
replace(seq,"rec_note(t, t->arp_note, 100);","rec_note(t, t->arp_note-1u, 100);")
replace(seq,"seq_note_on(t, t->arp_note, 100);","seq_note_on(t, t->arp_note-1u, 100);")
replace(seq,"if ((uint32_t)(rng() & 127u) <= (uint32_t)t->p[P_APROB]) {",
        "if (t->p[P_APROB]==127||((uint32_t)(rng() & 127u)<(uint32_t)t->p[P_APROB])) {")

# The HOME menu keeps three populated pages; old restore toggle is hidden.
# Restore is always on; legacy settings/project writers are never used.

# Dedicated preview mixes raw PCM after project FX but before output correction.
replace(SRC/"fx.c","    prf_blk[PRF_POST] = t0 - t1;","    ms_audition_mix(mix_l,mix_r,n);\n    prf_blk[PRF_POST] = t0 - t1;")
replace(seq,"    if (panic_all_req) {\n        panic_all_req = 0;","    if (panic_all_req) {\n        ms_audition_stop();panic_all_req = 0;")

# SYNTH section selection: page memories are session-scoped and the current
# section button does not reset its SELECT position.
inject(SRC/"ui_lens.c","static void nav_button(uint32_t sec)",
       "if(nav_sec()==sec && (sec==SEC_HOME || !ui.home))return;")
# Only the actual foreground panel is bright, not the hidden underlying page
# or ongoing arp/FX state. Keep physical held-button feedback.
p=SRC/"ui_input.c"
s=p.read_text()
a=s.index("        if (ui.menu) active = 1u << B_HOME;")
b=s.index("        uint32_t held = fm1_in.buttons;",a)
s=s[:a]+"""        if (ui.menu) active = 1u << B_HOME;
        else if (ms_render_open) active = 1u << B_PLAY;
        else if (ms_samples_open) active = 1u << B_SEQ;
        else if (cm_ui_open || live_recall_on) active = 1u << B_REC;
        else if (ui.layer) active = 1u << layer_btn();
        else active = 1u << FAM_BTN[fam];
"""+s[b:]
p.write_text(s)
# Clear cached foreground state only when modal overlays actually replace it.
replace(SRC/"ui_draw.c",
        "if(ms_render_open){ms_render_draw();return;}if(ms_samples_open){ms_samples_draw();return;}",
        "if(ms_render_open){ms_ui_draw_signature=UINT32_MAX;ms_arp_sig=UINT32_MAX;ms_save_view=255;ms_glo_invalidate();ms_render_draw();return;}if(ms_samples_open){ms_ui_draw_signature=UINT32_MAX;ms_arp_sig=UINT32_MAX;ms_save_view=255;ms_glo_invalidate();ms_samples_draw();return;}")
# REC must not redraw the whole display just because the selected macro moved.
replace(SRC/"ui_draw.c",
        "int full = !cc_open || cm_pick != cc_pick_old || first != cc_first_old || cm_count != cc_count_old ||",
        "int full = !cc_open || first != cc_first_old || cm_count != cc_count_old ||")
replace(SRC/"ui_draw.c",
        "if (full || (ui.force && !changed && cm_pick == cc_pick_old)) draw_cc_macros();",
        "if (full) draw_cc_macros();")
replace(SRC/"ui_draw.c",
        "if (cm_pick != cc_pick_old) draw_cc_macro_position();",
        """if (cm_pick != cc_pick_old) {
            cv_begin(240,40,T_BG);cv_text(6,CAP_IN(M,24),&AF_M,"MIDI CC MACROS",T_TEXT);
            if(cm_count){char dest[40];ms_macro_destination(cm_rows[cm_pick],dest,sizeof dest);
                cv_text_in(6,30+CAP_IN(S,10),228,&AF_S,dest,T_ACCENT,T_BG);}
            cv_blit(0,0);draw_cc_macro_position();
        }""")
# FX retains its inherited parameter mapping but uses the common footer.
inject(SRC/"ui_draw.c","static void draw_foot(void)",
       """if(!ui.home&&!ui.menu&&!ui.layer&&PAGES[ui.page].fam==FAM_FX){
           uint8_t v[16];unsigned n=nav_list(SEC_FX,v),at=0,e=nav_cur();
           while(at+1<n&&v[at]!=e)++at;
           ms_footer("FX",nav_page_name(),"",0,at,n);return;
       }""")

replace(SRC/"ui_draw.c","static void draw_foot(void)",
        "static void ms_footer(const char *,const char *,const char *,unsigned,unsigned,unsigned);\\nstatic void draw_foot(void)".replace("\\n","\n"))

inject(SRC/"ui_draw.c","static void draw_cc_macros(void)",
       "ms_ui_return_redraw();")
# Prevent the inherited grid force flag from clearing FX on every parameter edit.
# Track/layout transitions invalidate the existing column cache via its page signature.
replace(SRC/"ui_draw.c",
        "    if (glo_mix_table_ui()) {   /* Only MIXER, ZONES and TUNING use the six-track table. */",
        """    {
        if(!ui.home&&!ui.menu&&!ui.layer&&PAGES[ui.page].fam==FAM_FX){
            unsigned view=ui.page;
            if(ms_fx_view==view)ui.force=0;
            else ui.force=1;
            ms_fx_view=view;
        }else ms_fx_view=UINT32_MAX;}
    if (glo_mix_table_ui()) {   /* Only MIXER, ZONES and TUNING use the six-track table. */""")

replace(SRC/"ui_draw.c","static void draw_cc_macros(void)",
        "static void ms_ui_return_redraw(void);\nstatic void draw_cc_macros(void)")

# One foreground-transition gate, even for inherited modal UI.
inject(SRC/"ui_draw.c","static void ui_draw_body(uint32_t counting)","ms_ui_foreground_tick();")
# The normal settings screen, REC table and Bluetooth share the SYNTH footer.
inject(SRC/"ui_draw.c","static void draw_foot(void)",
       'if(ui.menu==1){ms_footer("MENU",MPAGE[menu_page()].name,"",0,menu_page(),MP_COUNT);return;}')
p=SRC/"ui_draw.c"
s=p.read_text()
a=s.index("static void draw_cc_macro_position(void)\n{")
b=s.index("\nstatic void draw_cc_macros(void)",a) if "\nstatic void draw_cc_macros(void)" in s[a:] else -1
# Replace only the body of position renderer, preserving forward declarations.
end=s.index("\n}",a)+2
s=s[:a]+'''static void draw_cc_macro_position(void)
{
    char extra[16]="MACRO ";
    fmt_int(extra+6,cm_count?cm_pick+1u:0u);
    unsigned pages=(cm_count+5u)/6u;
    ms_footer("REC","CC MACROS",extra,0,cm_pick/6u,pages?pages:1u);
}'''+s[end:]
p.write_text(s)
replace(SRC/"mashina_ble.c","    const uint32_t full=ui.force;",
        "    const uint32_t full=!ms_ble_view;ms_ble_view=1;ui.force=(uint8_t)full;")
replace(SRC/"mashina_ble.c",
        '    if(full){cv_begin(240,18,T_BG);cv_rect(3,1,43,16,T_VALUE);cv_text_in(5,1,39,&AF_S,"GLO",T_INK,T_VALUE);cv_rect(48,1,65,16,RGB(58,58,58));cv_text_in(51,1,59,&AF_S,"SYSTEM",T_TEXT,RGB(58,58,58));cv_text(117,1,&AF_S,"BLUETOOTH",T_VALUE);cv_text_r(237,1,&AF_S,"8/8",T_VALUE,T_BG);cv_blit(0,222);}',
        '    ms_footer("GLO","BLUETOOTH","",0,7,8);')
# Normal settings values have their own cached cards. Treat force as a layout
# invalidation only on entry/page changes; document mode keeps its own path.
inject(SRC/"ui_menu.c","static void draw_menu(void)",
       "if(ui.menu==1){unsigned page=menu_page();ui.force=(ms_menu_view!=page);ms_menu_view=(uint8_t)page;}else ms_menu_view=255;")

# Both held-GLO mute controls and mixer K4 use the same per-track state.
replace(SRC/"ui_layer.c","trk[p].p[P_MUTE] = (int16_t)!trk[p].p[P_MUTE];",
        "ms_glo_set_state(p,trk[p].p[P_MUTE]);")
replace(SRC/"ui_layer.c","trk[i].p[P_MUTE] = 0;",
        "ms_glo_set_state(i,1);")
