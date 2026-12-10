// SPDX-License-Identifier: GPL-3.0-only
// Browser NOR sample pool probe; no physical installation or project persistence claims.
import fs from "node:fs";
import assert from "node:assert/strict";
const {instance}=await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{});
const ex=instance.exports;
ex._initialize();
ex.web_nor_erase();
ex.web_boot();
const render=ms=>{let n=Math.round(ms*44.1);while(n>0){const m=Math.min(n,128);ex.web_render(m);n-=m;}};
render(2500);
assert.equal(ex.web_trk_live(),4,"SYNTH must boot with four tracks");
const {createHash}=await import("node:crypto");
for(const [k,name,digest] of [[0,"BASS","0281760e52fef78ec8c116e7d167b06db1bb6ca7fe8470fb0d71ae550c07b51b"],[1,"LEAD","950ec2bd1e0bf86d85afb30a64e3c5125868616ee22590dec84d5d8d30c675c1"]]){
    assert.equal(String.fromCharCode(...Array.from({length:15},(_,i)=>ex.web_synth_name_char(k,i))).split("\0")[0],name);
    assert.equal(ex.web_synth_slot(k,0),11036);assert.equal(ex.web_synth_slot(k,1),11025);
    assert.equal(ex.web_synth_slot(k,6),8);assert.equal(ex.web_synth_slot(k,3),0);
    assert.equal(ex.web_synth_audition(k),11036);
    const signed=new Uint8Array(ex.memory.buffer,ex.web_synth_buffer(),11036);
    assert.equal(createHash("sha256").update(Uint8Array.from(signed,x=>x^128)).digest("hex"),digest);
}
console.log("S01 BASS and S02 LEAD: source PCM SHA-256 exact, 11025 Hz, signed PCM8, no loop");
const screen=()=>new Uint16Array(ex.memory.buffer,ex.web_screen(),240*240).slice();
const tap=b=>{ex.web_buttons(1<<b);render(80);ex.web_buttons(0);render(80);};
tap(1); // SEL
const sel=screen();
assert.ok(new Set(sel).size>2,"SEL must draw a nonblank screen");
tap(2); // ENV
assert.notDeepEqual(screen(),sel,"ENV must differ from SEL");
tap(3); // LFO
assert.ok(new Set(screen()).size>2,"LFO must draw a nonblank screen");
console.log("SYNTH four-track boot and screen navigation smoke test passed");
// Navigate to MOD MATRIX (LFO 3/3) using actual SELECT and PRESET inputs.
const turn=(role,n)=>{ex.web_enc(role,n);render(150);};
turn(0,1);turn(0,1);
const matrix1=screen();
const region=(pixels,x0,y0,x1,y1)=>Array.from({length:y1-y0},(_,i)=>Array.from(pixels.subarray((i+y0)*240+x0,(i+y0)*240+x1))).flat();
const indicator=p=>region(p,144,222,211,240);
const sectionLabel=p=>region(p,0,222,143,240);
const pageNumber=p=>region(p,212,222,240,240);
assert.notDeepEqual(sectionLabel(matrix1),sectionLabel(sel),"LFO matrix footer differs from SEL");
turn(2,1);
const matrix2=screen();
assert.notDeepEqual(indicator(matrix2),indicator(matrix1),"PRESET must repaint MOD number");
assert.deepEqual(sectionLabel(matrix2),sectionLabel(matrix1),"PRESET must leave section label intact");
assert.deepEqual(pageNumber(matrix2),pageNumber(matrix1),"PRESET must leave page number intact");
assert.deepEqual(region(matrix2,0,0,240,24),region(matrix1,0,0,240,24),"MOD number belongs only in footer");
turn(2,-1);
assert.deepEqual(indicator(screen()),indicator(matrix1),"returning to MOD 1 restores indicator");
for(let i=0;i<15;i++)turn(2,1);
const matrix16=screen();assert.notDeepEqual(indicator(matrix16),indicator(matrix1),"two-digit MOD number is visible");
turn(2,1);assert.deepEqual(indicator(screen()),indicator(matrix16),"route clamps at MOD 16");
console.log("MOD MATRIX footer tracks PRESET selection without changing title/page");
tap(4); // EDIT
const osc1=screen();assert.notDeepEqual(osc1,matrix16);
turn(0,1);const pcm=screen();assert.notDeepEqual(sectionLabel(pcm),sectionLabel(osc1));
turn(0,-1);turn(3,1); // TABLE
const table1=screen();assert.notDeepEqual(table1,osc1);
turn(0,1);const table2=screen();assert.notDeepEqual(sectionLabel(table2),sectionLabel(pcm));
turn(0,-1);turn(3,1); // GRAIN
const grain1=screen();assert.notDeepEqual(pageNumber(grain1),pageNumber(table1));
turn(0,1);turn(0,1);const grain3=screen();assert.notDeepEqual(sectionLabel(grain3),sectionLabel(table2));
turn(2,1);const osc2=screen();assert.notDeepEqual(indicator(osc2),indicator(grain3));
turn(2,3);const patch1=screen();assert.notDeepEqual(indicator(patch1),indicator(osc2));
turn(0,1);const patch2=screen();assert.notDeepEqual(sectionLabel(patch2),sectionLabel(patch1));
turn(0,1);const patch3=screen();assert.notDeepEqual(sectionLabel(patch3),sectionLabel(patch2));
turn(2,-4);assert.deepEqual(pageNumber(screen()),pageNumber(grain3),"remember oscillator's own page");
// Return to initial PCM patch for the sample pool smoke test.
turn(0,-2);turn(3,-1);turn(3,-1);
console.log("EDIT navigation: PCM, TABLE, GRAIN, PATCH, per-target page memory passed");
// Exercise the real panel and state consumed by MIDI/mixer/FX.
tap(5);const mixer=screen();assert.equal(ex.web_synth_glo_page(),0);
const gv=(p,t,k)=>ex.web_synth_glo_value(p,t,k);
const vol=gv(0,0,1);turn(4,-1);assert.ok(gv(0,0,1)<vol);turn(4,1);
const rx=gv(0,0,0);turn(3,1);assert.equal(gv(0,0,0),rx+1);turn(3,-1);
turn(1,1);const t2=screen();assert.notDeepEqual(t2,mixer);turn(1,-1);
turn(0,1);assert.equal(ex.web_synth_glo_page(),1);
const min=gv(1,0,0);turn(3,1);assert.ok(gv(1,0,0)>min);turn(3,-1);
turn(0,1);assert.equal(ex.web_synth_glo_page(),2);
turn(3,1);assert.equal(gv(2,0,0),1);turn(3,-1);
turn(4,1);assert.equal(gv(2,0,1),1);turn(4,-1);
turn(5,10);assert.ok(gv(2,0,2)>0);turn(5,-32);
turn(6,1);assert.equal(gv(2,0,3),1);turn(6,-1);
turn(0,1);assert.equal(ex.web_synth_glo_page(),3);
const send=gv(3,0,2);turn(5,1);assert.ok(gv(3,0,2)>send);turn(5,-1);
turn(0,1);assert.equal(ex.web_synth_glo_page(),4);
turn(3,1);assert.ok(gv(4,0,0)>0);turn(3,-1);
turn(0,1);assert.equal(ex.web_synth_glo_page(),5);
turn(5,1);assert.equal(gv(5,0,2),1);turn(5,-1);
turn(0,1);assert.equal(ex.web_synth_glo_page(),6);
turn(4,1);assert.equal(gv(6,0,1),1);turn(4,-1);
turn(0,1);assert.equal(ex.web_ble_page(),1);
turn(3,1);turn(4,1);turn(6,1);assert.equal(ex.web_ble_status()&5,5);
turn(3,-1);
turn(0,-1);tap(4);tap(5);assert.equal(ex.web_synth_glo_page(),6,"GLO remembers last page");
console.log("GLO four-track mixer, zones, tuning, sends, EQ, performance, system, simulated Bluetooth and page memory passed");
// SAVE page: action knob arms; no write until OCT+.
// Leave meaningful project settings and a separate device preference to test persistence.
turn(0,-2);assert.equal(ex.web_synth_glo_page(),4);turn(3,3);const eqSaved=gv(4,0,0);
turn(0,-2);assert.equal(ex.web_synth_glo_page(),2);turn(4,5);const fineSaved=gv(2,0,1);
turn(0,4);assert.equal(ex.web_synth_glo_page(),6);turn(4,1);
// Learn CC24 on MIDI channel 1, then capture ENV amplitude ATTACK.
tap(11);tap(13);assert.equal(ex.web_synth_macro_wait(),1);
ex.web_midi(0xb0,24,64);render(100);assert.equal(ex.web_synth_macro_wait(),2);
tap(2);turn(3,1);assert.equal(ex.web_synth_macro_count(),1);
assert.equal(ex.web_synth_macro_field(0,0),24);assert.equal(ex.web_synth_macro_field(0,2),2);assert.equal(ex.web_synth_macro_field(0,3),0);
ex.web_midi(0xb0,24,127);render(100);assert.equal(ex.web_synth_macro_value(0,2,0),10000);
ex.web_midi(0xb0,24,0);render(100);assert.equal(ex.web_synth_macro_value(0,2,0),0);
ex.web_midi(0x90,60,100);render(100);
const heldMacroNotes=ex.web_synth_glo_notes(0);assert.ok(heldMacroNotes>0);
ex.web_midi(0xb0,24,32);render(100);assert.equal(ex.web_synth_glo_notes(0),heldMacroNotes,"CC must preserve held notes");
ex.web_midi(0x80,60,0);render(200);
render(200);turn(6,1);assert.equal(ex.web_synth_macro_field(0,4),6);
ex.web_midi(0xb0,24,127);render(100);assert.equal(ex.web_synth_macro_value(0,2,0),0);
ex.web_midi(0xb0,24,0);render(100);assert.equal(ex.web_synth_macro_value(0,2,0),10000);
ex.web_midi(0xb0,24,127);render(100);
tap(7);
turn(6,1);assert.equal(ex.web_synth_save_state(),3);assert.equal(ex.web_synth_project_mask(),0);
tap(13);assert.equal(ex.web_synth_project_mask(),1);assert.equal(ex.web_synth_active_project(),0);
turn(0,1);const tools=screen();turn(6,1);assert.equal(ex.web_synth_save_state(),7);
tap(13);assert.equal(ex.web_synth_osc_slot(1,0),0,"copy track retains source slot reference");
assert.equal(gv(2,1,1),fineSaved,"copy track retains track tuning");
turn(4,1);tap(13);assert.equal(ex.web_synth_osc_slot(0,0),255,"INIT PATCH resets oscillator");
assert.equal(gv(2,0,1),fineSaved,"INIT PATCH preserves tuning");
turn(5,1);tap(13);assert.equal(ex.web_synth_osc_slot(1,0),255,"INIT PROJECT resets copied track");
assert.equal(ex.web_synth_project_mask(),1,"INIT PROJECT leaves saved slot");
assert.equal(ex.web_synth_macro_count(),0,"INIT PROJECT clears macro table");
assert.equal(gv(4,0,0),0);assert.equal(gv(6,0,1),1,"INIT PROJECT preserves device preferences");
turn(0,-1);turn(4,1);tap(13);assert.equal(gv(4,0,0),eqSaved);assert.equal(gv(2,0,1),fineSaved);
assert.equal(ex.web_synth_macro_count(),1,"project recalls macro table");assert.equal(ex.web_synth_macro_field(0,4),6);
turn(0,1);
turn(3,1);tap(12);assert.equal(ex.web_synth_osc_slot(0,0),0,"cancel init");
turn(3,1);tap(13);assert.equal(ex.web_synth_osc_slot(0,0),255);
turn(0,-1);turn(4,1);tap(13);assert.equal(ex.web_synth_osc_slot(0,0),0);assert.equal(ex.web_synth_osc_slot(1,0),255);
turn(3,1);turn(6,1);tap(13);assert.equal(ex.web_synth_project_mask(),3);
turn(5,1);tap(13);assert.equal(ex.web_synth_project_mask(),1);
console.log("SAVE panel: save/load/copy/init/cancel/erase; sibling preservation passed");
const projectBefore=new Uint8Array(ex.memory.buffer,ex.web_nor()+0x99000,0x4000).slice();
tap(10);assert.equal(ex.web_synth_render_open(),1);assert.equal(ex.web_synth_render_dest(),16);
const renderPage=screen();turn(0,1);assert.equal(ex.web_synth_render_page(),1);assert.notDeepEqual(screen(),renderPage);
turn(0,-1);tap(13);render(3000);
assert.equal(ex.web_synth_render_busy(),0);
assert.equal(ex.web_synth_slot(16,0),11025);assert.equal(ex.web_synth_slot(16,1),22050);
assert.equal(ex.web_synth_slot(16,2),2646);assert.equal(ex.web_synth_slot(16,3),11025);assert.equal(ex.web_synth_slot(16,4),Math.ceil(22050/16)*16);
assert.equal(ex.web_synth_render_direct(0),255);assert.equal(ex.web_synth_render_cached(0),0);assert.equal(ex.web_synth_osc_slot(0,0),0);
assert.deepEqual(new Uint8Array(ex.memory.buffer,ex.web_nor()+0x99000,0x4000),projectBefore);
assert.equal(ex.web_synth_audition(16),11025);
const rendered=new Int16Array(ex.memory.buffer,ex.web_synth_buffer(),11025);
assert.ok(rendered.some(x=>x>1000)&&rendered.some(x=>x< -1000));
tap(13);assert.equal(ex.web_synth_render_armed(),1);tap(12);
assert.equal(ex.web_synth_render_armed(),0);assert.equal(ex.web_synth_slot(16,0),11025);
turn(3,-16);assert.equal(ex.web_synth_render_dest(),0);tap(13);
assert.equal(ex.web_synth_slot(0,0),11036);assert.equal(ex.web_synth_render_busy(),0);
turn(3,17);turn(5,1);tap(13);render(3500);
assert.equal(ex.web_synth_slot(17,0),22050);assert.equal(ex.web_synth_slot(17,1),44100);
turn(3,1);turn(0,1);turn(5,1);tap(13);render(3500);
assert.equal(ex.web_synth_slot(18,0),22050);assert.equal(ex.web_synth_slot(18,6),8);assert.equal(ex.web_synth_slot(18,4),Math.ceil(22050/16)*16);
assert.equal(ex.web_synth_audition(18),22050);const render8=new Int8Array(ex.memory.buffer,ex.web_synth_buffer(),22050);assert.ok(render8.some(x=>x>4)&&render8.some(x=>x< -4));
const renderSaved=new Uint8Array(ex.memory.buffer,ex.web_nor(),ex.web_nor_size()).slice();
const renderBoot=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
renderBoot._initialize();renderBoot.web_nor_erase();
new Uint8Array(renderBoot.memory.buffer,renderBoot.web_nor(),renderBoot.web_nor_size()).set(renderSaved);
renderBoot.web_boot();assert.equal(renderBoot.web_synth_slot(17,0),22050);assert.equal(renderBoot.web_synth_slot(18,6),8);
assert.equal(renderBoot.web_synth_osc_slot(0,0),0);
assert.equal(renderBoot.web_synth_macro_count(),1,"macros survive boot");assert.equal(renderBoot.web_synth_render_cached(0),0);
assert.equal(ex.web_synth_delete(16),1);assert.equal(ex.web_synth_delete(17),1);assert.equal(ex.web_synth_delete(18),1);
tap(1);assert.equal(ex.web_synth_render_open(),0);
console.log("PLAY RENDER: panel, 22/44 kHz output, loop, nonzero PCM, confirmation, source protection, project and NOR restore passed");

assert.equal(ex.web_synth_ready(),1);
assert.equal(Array.from({length:64},(_,k)=>ex.web_synth_slot(k,0)).filter(Boolean).length,16);
const used=()=>Array.from({length:64},(_,k)=>ex.web_synth_slot(k,4)).reduce((a,b)=>a+b,0);
assert.equal(ex.web_synth_pool_bytes(),304*1024);assert.equal(ex.web_synth_allocation_unit(),16);assert.equal(used(),69152);
const buf=new Uint8Array(ex.memory.buffer,ex.web_synth_buffer(),ex.web_synth_capacity());
buf.fill(0,0,4098);
assert.equal(ex.web_synth_import(16,2049,22050,0,0),1);
assert.equal(ex.web_synth_slot(16,4),4112);
assert.equal(ex.web_synth_slot(16,1),22050);
const originalFrames=ex.web_synth_audition(0);const original=buf.slice(0,originalFrames);
assert.equal(ex.web_synth_delete(0),1,"referenced slot can be deleted with panic");
assert.equal(ex.web_synth_osc_slot(0,0),0);assert.equal(ex.web_synth_missing(0)&1,1);
buf.set(original);assert.equal(ex.web_synth_import_format(0,originalFrames,11025,0,0,8),1);
assert.equal(ex.web_synth_missing(0)&1,0,"restoring sample reactivates oscillator");
assert.equal(ex.web_synth_delete(16),1);
assert.equal(used(),69152);
assert.equal(ex.web_synth_import(63,2049,22050,0,0),1);
const bankLen=ex.web_synth_export();
assert.ok(bankLen>0);
const bank=buf.slice(0,bankLen);
assert.equal(String.fromCharCode(...bank.subarray(0,4)),"MSU4");
const saved=new Uint8Array(ex.memory.buffer,ex.web_nor(),ex.web_nor_size()).slice();
const fresh=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
fresh._initialize();fresh.web_nor_erase();
new Uint8Array(fresh.memory.buffer,fresh.web_nor(),fresh.web_nor_size()).set(saved);
fresh.web_boot();assert.equal(fresh.web_synth_ready(),1);assert.equal(fresh.web_synth_slot(63,0),2049);
assert.equal(fresh.web_synth_project_mask(),1);
assert.equal(fresh.web_synth_active_project(),0);
assert.equal(fresh.web_synth_osc_slot(0,0),0);
assert.equal(fresh.web_synth_glo_value(4,0,0),eqSaved);
assert.equal(fresh.web_synth_glo_value(2,0,1),fineSaved);
assert.equal(fresh.web_synth_glo_value(6,0,1),1);
console.log("MSP4 project and independent device preferences restored from NOR");
assert.equal(fresh.web_synth_slot(63,4),4112);
assert.equal(fresh.web_synth_slot(16,0),0);
assert.equal(fresh.web_synth_export(),bankLen);
assert.deepEqual(new Uint8Array(fresh.memory.buffer,fresh.web_synth_buffer(),bankLen),bank);
console.log("SYNTH starter bank, sector accounting, locks, delete, MSU2 export and NOR restore passed");

const saved2=new Uint8Array(fresh.memory.buffer,fresh.web_nor(),fresh.web_nor_size());
const transfer=new Uint8Array(fresh.memory.buffer,fresh.web_synth_buffer(),fresh.web_synth_capacity());
// Import a one-entry valid MSU2 bank for an unused slot.
const payload=new Uint8Array(36),dv=new DataView(payload.buffer);
payload.set([77,83,85,50]);dv.setUint32(4,36,true);dv.setUint32(12,1,true);
dv.setUint32(16,20|(16000<<8),true);dv.setUint32(20,2,true);
dv.setInt16(32,1234,true);dv.setInt16(34,-1234,true);
let crc=0xffffffff;for(const b of payload.subarray(16)){crc^=b;for(let j=0;j<8;j++)crc=(crc>>>1)^((crc&1)?0xedb88320:0);}
dv.setUint32(8,(~crc)>>>0,true);transfer.set(payload);
assert.equal(fresh.web_synth_import_bank(payload.length),1);
assert.equal(fresh.web_synth_slot(20,1),16000);
assert.equal(fresh.web_synth_audition(20),2);
assert.deepEqual(Array.from(new Int16Array(transfer.buffer,transfer.byteOffset,2)),[1234,-1234]);
// Capacity failure must leave directory and payload unchanged.
const before=saved2.slice();transfer.fill(0,0,319488);
assert.equal(fresh.web_synth_import(21,159744,44100,0,0),0);
assert.deepEqual(saved2,before);
const {parseWav}=await import("./synth-sample-pool.mjs");
const wav=new ArrayBuffer(48),v=new DataView(wav),u=new Uint8Array(wav);
u.set([82,73,70,70],0);v.setUint32(4,40,true);u.set([87,65,86,69,102,109,116,32],8);
v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);v.setUint32(24,22050,true);v.setUint32(28,44100,true);v.setUint16(32,2,true);v.setUint16(34,16,true);
u.set([100,97,116,97],36);v.setUint32(40,4,true);v.setInt16(44,-32768,true);v.setInt16(46,32767,true);
const parsed=parseWav(wav);assert.equal(parsed.rate,22050);assert.deepEqual(Array.from(parsed.bytes),[0,128,255,127]);
assert.throws(()=>parseWav(wav.slice(0,46)));
console.log("MSU2 import, raw audition, capacity rejection and WAV rate/PCM validation passed");

/* Independent clean instance: actual panel, local and MIDI arp entry, HOLD,
 * sample PANIC, and last-active-project/device preferences across restart. */
const ar=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
ar._initialize();ar.web_nor_erase();ar.web_boot();
const arRun=ms=>{let n=Math.round(ms*44.1);while(n>0){const m=Math.min(n,128);ar.web_render(m);n-=m;}};
const arTap=b=>{ar.web_buttons(1<<b);arRun(80);ar.web_buttons(0);arRun(80);};
const arTurn=(r,n)=>{ar.web_enc(r,n);arRun(150);};
arRun(2500);arTap(8);assert.equal(ar.web_synth_arp_page(),0);
arTurn(3,1);assert.equal(ar.web_synth_arp_value(0,0),1);
assert.equal(ar.web_synth_arp_value(1,0),0);
ar.web_midi(0x90,60,100);ar.web_midi(0x90,64,100);ar.web_midi(0x90,67,100);arRun(20);
assert.equal(ar.web_synth_arp_held(0),3);assert.ok(ar.web_synth_arp_note(0)>0);
const initialStep=ar.web_synth_arp_step(0);arRun(390);assert.ok(ar.web_synth_arp_step(0)>=initialStep+3);
ar.web_midi(0x80,60,0);ar.web_midi(0x80,64,0);ar.web_midi(0x80,67,0);arRun(150);
assert.equal(ar.web_synth_arp_held(0),0);assert.equal(ar.web_synth_arp_note(0),0);
ar.web_keys(1);arRun(30);assert.equal(ar.web_synth_arp_held(0),1);
ar.web_keys(0);arRun(100);assert.equal(ar.web_synth_arp_held(0),0);
arTurn(0,1);assert.equal(ar.web_synth_arp_page(),1);
arTurn(5,1);assert.equal(ar.web_synth_arp_value(0,6),1);
ar.web_midi(0x90,60,100);arRun(30);ar.web_midi(0x80,60,0);arRun(300);
assert.equal(ar.web_synth_arp_held(0),1,"HOLD retains chord");
arTap(1);arTurn(3,1);assert.equal(ar.web_synth_arp_held(0),0,"sample PANIC clears latched arps");
arTap(7);arTurn(6,1);arTap(13);
assert.equal(ar.web_synth_project_mask(),1);
arTurn(3,1);arTurn(6,1);arTap(13);assert.equal(ar.web_synth_active_project(),1);
ar.web_buttons(1<<6);arRun(1000);ar.web_buttons(0);arRun(150);
assert.equal(ar.web_synth_menu_page(),0);arTurn(0,1);assert.equal(ar.web_synth_menu_page(),1);
arTurn(3,1);assert.equal(ar.web_synth_speaker_eq(),1);arTap(6);
const arSaved=new Uint8Array(ar.memory.buffer,ar.web_nor(),ar.web_nor_size()).slice();
const arBoot=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
arBoot._initialize();arBoot.web_nor_erase();new Uint8Array(arBoot.memory.buffer,arBoot.web_nor(),arBoot.web_nor_size()).set(arSaved);
arBoot.web_boot();assert.equal(arBoot.web_synth_active_project(),1);
assert.equal(arBoot.web_synth_arp_value(0,0),1);assert.equal(arBoot.web_synth_arp_value(0,6),1);
assert.equal(arBoot.web_synth_arp_held(0),0);assert.equal(arBoot.web_synth_speaker_eq(),1);
console.log("ARP local/MIDI, clock, latch and PANIC, project persistence and last-active boot/device preferences passed");

/* Real panel sample browser: names, populated-only filter, exact use,
 * details, bounded raw preview and no mutation of patch/project. */
const sb=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
sb._initialize();sb.web_nor_erase();sb.web_boot();
const sbRun=ms=>{let n=Math.round(ms*44.1);while(n>0){const m=Math.min(n,128);sb.web_render(m);n-=m;}};
const sbTap=b=>{sb.web_buttons(1<<b);sbRun(80);sb.web_buttons(0);sbRun(80);};
const sbTurn=(r,n)=>{sb.web_enc(r,n);sbRun(150);};
const sbName=k=>String.fromCharCode(...Array.from({length:15},(_,i)=>sb.web_synth_name_char(k,i))).split("\0")[0];
sbRun(2500);assert.equal(sbName(0),"BASS");sbTap(9);assert.equal(sb.web_synth_browser_open(),1);
assert.equal(sb.web_synth_browser_count(),16);assert.equal(sb.web_synth_browser_use(0),1);
sbTurn(3,1);assert.equal(sb.web_synth_browser_count(),1);assert.equal(sb.web_synth_browser_selected(),0);
sbTurn(3,1);assert.equal(sb.web_synth_browser_count(),15);
sbTurn(3,1);assert.equal(sb.web_synth_browser_count(),1);
sbTurn(5,1);assert.equal(sb.web_synth_browser_count(),0);sbTurn(5,-1);
sbTurn(0,1);assert.equal(sb.web_synth_browser_page(),1);
sbTap(13);assert.equal(sb.web_synth_browser_preview(),1);sbTap(12);assert.equal(sb.web_synth_browser_preview(),0);
sbTap(13);assert.equal(sb.web_synth_browser_preview(),1);
sbTap(1);assert.equal(sb.web_synth_browser_open(),0);assert.equal(sb.web_synth_browser_preview(),0);assert.equal(sb.web_synth_osc_slot(0,0),0);
const name="MY WAVE";for(let i=0;i<15;i++)sb.web_synth_set_name_char(i,name.charCodeAt(i)||0);
const sbBuf=new Uint8Array(sb.memory.buffer,sb.web_synth_buffer(),sb.web_synth_capacity());sbBuf.fill(0,0,64);
assert.equal(sb.web_synth_import(40,32,22050,0,0),1);assert.equal(sbName(40),name);
const sbBank=sbBuf.slice(0,sb.web_synth_export());sbBuf.set(sbBank);
assert.equal(sb.web_synth_import_bank(sbBank.length),1);assert.equal(sbName(40),name);
console.log("SEQ browser filters, exact usage, audition, named import/bank roundtrip passed");
// 3000 signed PCM8 frames occupy 3008 aligned bytes vs 6000 for PCM16.
const mixed8=Uint8Array.from({length:3000},(_,i)=>(i%256));
sbBuf.set(mixed8);assert.equal(sb.web_synth_import_format(41,3000,22050,0,3000,8),1);
assert.equal(sb.web_synth_slot(41,6),8);assert.equal(sb.web_synth_slot(41,4),3008);
const mixed16=new Uint8Array(6000);for(let i=0;i<3000;i++)mixed16[i*2+1]=mixed8[i];
sbBuf.set(mixed16);assert.equal(sb.web_synth_import_format(42,3000,22050,0,3000,16),1);
assert.equal(sb.web_synth_slot(42,4),6000);
assert.equal(sb.web_synth_audition(41),3000);assert.deepEqual(sbBuf.slice(0,3000),mixed8);
const mixedBank=sbBuf.slice(0,sb.web_synth_export());sbBuf.set(mixedBank);assert.equal(sb.web_synth_import_bank(mixedBank.length),1);
assert.equal(sb.web_synth_slot(41,6),8);assert.equal(sb.web_synth_slot(42,6),16);
const {encodeDepth}=await import("./synth-sample-pool.mjs");
const q8=encodeDepth({bytes:Uint8Array.of(0,128,0,0,255,127)},8);assert.deepEqual(Array.from(q8.bytes),[128,0,127]);
const mixedNor=new Uint8Array(sb.memory.buffer,sb.web_nor(),sb.web_nor_size()).slice();
const sbBoot=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
sbBoot._initialize();sbBoot.web_nor_erase();new Uint8Array(sbBoot.memory.buffer,sbBoot.web_nor(),sbBoot.web_nor_size()).set(mixedNor);sbBoot.web_boot();
assert.equal(sbBoot.web_synth_slot(41,6),8);assert.equal(sbBoot.web_synth_slot(42,6),16);assert.equal(sbBoot.web_synth_audition(41),3000);
assert.deepEqual(new Uint8Array(sbBoot.memory.buffer,sbBoot.web_synth_buffer(),3000),mixed8);
console.log("Mixed PCM8/PCM16 storage, quantization, raw audition, bank and NOR reboot passed");

// Foreground UI: page memory, incremental LCD transfer, and exclusive LEDs.
const uiProbe=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
uiProbe._initialize();uiProbe.web_nor_erase();uiProbe.web_boot();
const uRun=ms=>{let n=Math.round(ms*44.1);while(n>0){const m=Math.min(n,128);uiProbe.web_render(m);n-=m;}};
const uTap=b=>{uiProbe.web_buttons(1<<b);uRun(80);uiProbe.web_buttons(0);uRun(100);};
const uTurn=(r,n)=>{uiProbe.web_enc(r,n);uRun(150);};
const uFooter=()=>region(new Uint16Array(uiProbe.memory.buffer,uiProbe.web_screen(),240*240),212,222,240,240);
const uActive=b=>{assert.equal(uiProbe.web_lit_buttons()&0xfff,1<<b,"exactly foreground section LED must be bright: "+b);assert.equal(uiProbe.web_dim_buttons()&0xfff,0xfff^(1<<b));};
uRun(2500);
for(const b of [6,0,1,2,3,4,5,7,8,9,10]){
    uTap(b);uActive(b);assert.equal(uiProbe.web_synth_foreground_page(),0,"first visit starts at page one: "+b);const first=uFooter();
    uTurn(0,1);assert.equal(uiProbe.web_synth_foreground_page(),1);const second=uFooter();
    assert.notDeepEqual(second,first,"SELECT must advance page on button "+b);
    const away=b===6?1:6;uTap(away);uActive(away);uTap(b);uActive(b);assert.equal(uiProbe.web_synth_foreground_page(),1);
    assert.deepEqual(uFooter(),second,"return must retain last page on button "+b);
    uTurn(0,-1);assert.equal(uiProbe.web_synth_foreground_page(),0);assert.deepEqual(uFooter(),first,"return to page one "+b);
}
uTap(8);uActive(8);
let clear=uiProbe.web_screen_full_clears(),pix=uiProbe.web_screen_pixels_written();
uTurn(3,1);
assert.equal(uiProbe.web_screen_full_clears(),clear,"ARP knob must not clear full display");
assert.ok(uiProbe.web_screen_pixels_written()-pix<240*240,"ARP knob should write less than one display");
uTap(9);uActive(9);clear=uiProbe.web_screen_full_clears();pix=uiProbe.web_screen_pixels_written();
uTurn(2,1);
assert.equal(uiProbe.web_screen_full_clears(),clear,"SEQ cursor must not clear full display");
assert.ok(uiProbe.web_screen_pixels_written()-pix<240*240,"SEQ cursor should write less than one display");
uTap(7);uActive(7);clear=uiProbe.web_screen_full_clears();
uTurn(3,1);assert.equal(uiProbe.web_screen_full_clears(),clear,"SAVE slot selection must not clear full display");
uTap(10);uActive(10);clear=uiProbe.web_screen_full_clears();
uTurn(4,1);assert.equal(uiProbe.web_screen_full_clears(),clear,"RENDER length must not clear full display");
uTap(11);uActive(11);assert.equal(uiProbe.web_synth_foreground_page(),0);uTap(1);uActive(1);
uTap(5);uTurn(0,7);assert.equal(uiProbe.web_synth_foreground_page(),7);
uTap(6);uTap(5);assert.equal(uiProbe.web_synth_foreground_page(),7);uActive(5);
clear=uiProbe.web_screen_full_clears();uTurn(3,1);assert.equal(uiProbe.web_screen_full_clears(),clear,"Bluetooth control must not clear display");
uTap(6);uiProbe.web_buttons(1<<6);uRun(1000);uiProbe.web_buttons(0);uRun(150);
assert.equal(uiProbe.web_synth_foreground_page(),0);uActive(6);
uTurn(0,1);assert.equal(uiProbe.web_synth_foreground_page(),1);
uTap(6);uiProbe.web_buttons(1<<6);uRun(1000);uiProbe.web_buttons(0);uRun(150);
assert.equal(uiProbe.web_synth_foreground_page(),1,"HOME menu retains page");uTap(6);
uTap(0);clear=uiProbe.web_screen_full_clears();pix=uiProbe.web_screen_pixels_written();
uTurn(3,1);assert.equal(uiProbe.web_screen_full_clears(),clear,"FX control must not clear display");
console.log("SYNTH page memory, exclusive section LEDs and measured incremental redraw passed");

// Portable resources: actual firmware API, slot isolation and reboot.
const portable=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
portable._initialize();portable.web_nor_erase();portable.web_boot();
const resourceBytes=n=>new Uint8Array(portable.memory.buffer,portable.web_synth_buffer(),n);
const exp=(kind,src)=>{const n=portable.web_synth_resource_export(kind,src);assert.ok(n);return resourceBytes(n).slice();};
const imp=(kind,dest,b)=>{resourceBytes(b.length).set(b);return portable.web_synth_resource_import(kind,dest,b.length);};
const working=exp(2,4),patch=exp(1,0);
assert.equal(String.fromCharCode(...working.slice(0,4)),"MSJ1");
assert.equal(String.fromCharCode(...patch.slice(0,4)),"MSK1");
assert.equal(working[8]&1,1);assert.equal(patch[8]&1,1);
assert.equal(portable.web_synth_project_mask(),0);
assert.equal(imp(2,0,working),1);assert.equal(portable.web_synth_project_mask(),1);
assert.equal(imp(2,3,working),1);assert.equal(portable.web_synth_project_mask(),9);
assert.deepEqual(exp(2,0),working);assert.deepEqual(exp(2,3),working);
const broken=working.slice();broken[broken.length-1]^=1;
assert.equal(imp(2,0,broken),0);assert.deepEqual(exp(2,0),working);
assert.equal(imp(1,2,patch),1);assert.deepEqual(exp(1,2),patch);
assert.deepEqual(exp(2,0),working,"patch import must not autosave a project");
assert.equal(portable.web_synth_resource_load(0),1);assert.equal(portable.web_synth_active_project(),0);
assert.deepEqual(exp(2,4),working);
const state=new Uint8Array(portable.memory.buffer,portable.web_nor(),portable.web_nor_size()).slice();
const restored=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
restored._initialize();restored.web_nor_erase();new Uint8Array(restored.memory.buffer,restored.web_nor(),restored.web_nor_size()).set(state);restored.web_boot();
assert.equal(restored.web_synth_active_project(),0);assert.equal(restored.web_synth_project_mask(),9);
let size=restored.web_synth_resource_export(2,0);
assert.deepEqual(new Uint8Array(restored.memory.buffer,restored.web_synth_buffer(),size).slice(),working);
console.log("Portable resources: working/saved project roundtrip, patch isolation, corruption rejection and persistence passed");

{
// MSA1 complete collection regression using actual firmware, not mock data.
const {exportSynth,inspectSynth,restoreSynth}=await import("./synth-collection.mjs");
const newCollectionDevice=async()=>{const e=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;e._initialize();e.web_nor_erase();e.web_boot();assert.equal(e.web_synth_ready(),1);return e;};
const backup=await newCollectionDevice(),dest=await newCollectionDevice();
const collectionBuf=(e,n)=>new Uint8Array(e.memory.buffer,e.web_synth_buffer(),n);
function saveWorking(e,k){const n=e.web_synth_resource_export(2,4);assert.ok(n);assert.equal(e.web_synth_resource_import(2,k,n),1);}
function sample(e,k,size,depth=8){collectionBuf(e,size).fill(127);for(let i=0;i<15;i++)e.web_synth_set_name_char(i,i<4?"TEST".charCodeAt(i):0);assert.equal(e.web_synth_import_format(k,size/(depth/8),22050,0,0,depth),1);}
assert.equal(backup.web_synth_delete(2),1);sample(backup,63,336);sample(backup,40,1024,16);
saveWorking(backup,0);saveWorking(backup,3);assert.equal(backup.web_synth_resource_load(0),1);
const n=backup.web_synth_resource_export(2,4),p=collectionBuf(backup,n+10);
p.set(Uint8Array.from({length:10},(_,i)=>backup.web_synth_backup_pref(i)),n);
p[n+3]=1;assert.equal(backup.web_synth_backup_finish(0,0,n+10),1);
const runBackup=ms=>{let left=Math.round(ms*44.1);while(left>0){const f=Math.min(left,128);backup.web_render(f);left-=f;}};
runBackup(2500);
backup.web_buttons(1<<8);runBackup(80);backup.web_buttons(0);runBackup(100);
assert.equal(backup.web_synth_arp_page(),0);
const previousMode=backup.web_synth_arp_value(0,0);
backup.web_enc(3,1);runBackup(150);
assert.notEqual(backup.web_synth_arp_value(0,0),previousMode,"fixture must actually edit a working parameter");
const archive=exportSynth(backup,true),info=inspectSynth(archive);
assert.equal(info.mask,9);assert.equal(info.active,0);assert.equal(info.last,0);
assert.equal(info.samples.length,17);assert.equal(info.prefs[3],1);
assert.notDeepEqual(info.saved[0],info.working,"unsaved edits must be separately captured");
saveWorking(dest,1);sample(dest,62,640);
const destBefore=exportSynth(dest,true);
const candidate=await newCollectionDevice();
const restoredInfo=restoreSynth(candidate,dest,archive,true);
assert.deepEqual(restoredInfo.working,info.working);
assert.equal(candidate.web_synth_slot(2,0),0);assert.equal(candidate.web_synth_slot(62,0),0);assert.equal(candidate.web_synth_project_mask(),9);
assert.deepEqual(exportSynth(dest,true),destBefore,"staged restore must not mutate live instrument");
const round=inspectSynth(exportSynth(candidate,true));
for(const k of ["bank","saved","working","prefs","active","last","mask"])assert.deepEqual(round[k],info[k]);
const keepPrefs=await newCollectionDevice();restoreSynth(keepPrefs,dest,archive,false);
assert.equal(keepPrefs.web_synth_backup_pref(3),dest.web_synth_backup_pref(3));
const noPrefs=exportSynth(backup,false);assert.equal(inspectSynth(noPrefs).prefs,null);
const corrupt=archive.slice();corrupt[corrupt.length-1]^=1;
assert.throws(()=>restoreSynth(candidate,dest,corrupt,true),/CRC/);
assert.deepEqual(exportSynth(dest,true),destBefore);
assert.throws(()=>restoreSynth(dest,dest,archive,true),/isolated/);
const empty=await newCollectionDevice();assert.equal(empty.web_synth_backup_reset(),1);
const emptyFile=exportSynth(empty,false),emptyDest=await newCollectionDevice();restoreSynth(emptyDest,dest,emptyFile);
assert.equal(inspectSynth(exportSynth(emptyDest,false)).samples.length,0);assert.equal(emptyDest.web_synth_project_mask(),0);
// Fill all three physical segments exactly, in non-slot order. Restore
// must not depend on sorted logical slot IDs or previous destination usage.
sample(empty,63,4096);sample(empty,0,32768);sample(empty,12,268*1024);
const full=exportSynth(empty,false),fullDest=await newCollectionDevice();restoreSynth(fullDest,dest,full);
assert.deepEqual(inspectSynth(exportSynth(fullDest,false)).bank,inspectSynth(full).bank);
assert.equal(fullDest.web_synth_slot(0,4)+fullDest.web_synth_slot(12,4)+fullDest.web_synth_slot(63,4),304*1024);
console.log("MSA1 complete collection: sparse and empty banks, full segmented pool, exact saved and working projects, optional preferences, isolated restore and CRC rejection passed");

}

{
    const mix=(await WebAssembly.instantiate(fs.readFileSync("build/emu/felucca.wasm"),{})).instance.exports;
    mix._initialize();mix.web_nor_erase();mix.web_boot();
    const run=ms=>{let n=Math.round(ms*44.1);while(n>0){const f=Math.min(n,128);mix.web_render(f);n-=f;}};
    const tap=b=>{mix.web_buttons(1<<b);run(80);mix.web_buttons(0);run(100);};
    const turn=(r,n)=>{mix.web_enc(r,n);run(150);};
    const v=(t,k)=>mix.web_synth_glo_value(0,t,k);
    const note=(t,k,vel)=>mix.web_midi((vel?0x90:0x80)|(v(t,0)-1),k,vel);
    run(2500);tap(1);
    const first=mix.web_synth_osc_slot(0,0);
    assert.equal(mix.web_synth_osc_slot(1,0),255);
    turn(1,1);turn(3,1);
    assert.equal(mix.web_synth_osc_slot(1,0),0,"ALGORITHM selects T2 for independent patch editing");
    assert.equal(mix.web_synth_osc_slot(0,0),first);
    tap(5);assert.equal(mix.web_synth_glo_page(),0);
    const volume=v(1,1);assert.equal(v(0,3),1);assert.equal(v(1,3),1);
    note(0,60,100);note(1,64,100);run(100);
    assert.ok(mix.web_synth_glo_notes(0)>0);assert.ok(mix.web_synth_glo_notes(1)>0);
    assert.equal(v(0,4),1);assert.equal(v(1,4),1);
    const clears=mix.web_screen_full_clears();
    turn(6,-1);assert.equal(v(1,3),0);assert.equal(v(0,3),1);
    assert.equal(v(1,4),0);assert.equal(v(1,1),volume);
    assert.equal(mix.web_synth_glo_notes(1),0);assert.ok(mix.web_synth_glo_notes(0)>0);
    assert.equal(mix.web_screen_full_clears(),clears,"mute must not clear the full LCD");
    note(1,65,100);run(100);assert.equal(mix.web_synth_glo_notes(1),0);
    note(0,60,0);note(1,64,0);note(1,65,0);run(150);
    // Project save/load keeps mute state and the original level.
    const size=mix.web_synth_resource_export(2,4);
    assert.ok(size);assert.equal(mix.web_synth_resource_import(2,0,size),1);
    turn(6,1);assert.equal(v(1,3),1);note(1,67,100);run(100);
    assert.ok(mix.web_synth_glo_notes(1)>0);note(1,67,0);run(150);
    assert.equal(mix.web_synth_resource_load(0),1);assert.equal(v(1,3),0);assert.equal(v(1,1),volume);
    // The live shortcut must unmute the same state, including the pool gate.
    mix.web_buttons(1<<5);run(1000);
    mix.web_keys(1<<3);run(100);mix.web_keys(0);run(100);
    mix.web_buttons(0);run(150);
    assert.equal(v(1,3),1,"GLO + second black key unmutes T2");
    note(1,69,100);run(100);assert.ok(mix.web_synth_glo_notes(1)>0);
    note(1,69,0);run(100);
    console.log("GLO MIXER: independent T2 patch, K4 ON/MUTE, separate ACT, sibling isolation, persisted state and shortcut synchronization passed");
}
