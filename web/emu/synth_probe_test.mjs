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
assert.equal(gv(4,0,0),0);assert.equal(gv(6,0,1),1,"INIT PROJECT preserves device preferences");
turn(0,-1);turn(4,1);tap(13);assert.equal(gv(4,0,0),eqSaved);assert.equal(gv(2,0,1),fineSaved);
turn(0,1);
turn(3,1);tap(12);assert.equal(ex.web_synth_osc_slot(0,0),0,"cancel init");
turn(3,1);tap(13);assert.equal(ex.web_synth_osc_slot(0,0),255);
turn(0,-1);turn(4,1);tap(13);assert.equal(ex.web_synth_osc_slot(0,0),0);assert.equal(ex.web_synth_osc_slot(1,0),255);
turn(3,1);turn(6,1);tap(13);assert.equal(ex.web_synth_project_mask(),3);
turn(5,1);tap(13);assert.equal(ex.web_synth_project_mask(),1);
console.log("SAVE panel: save/load/copy/init/cancel/erase; sibling preservation passed");

assert.equal(ex.web_synth_ready(),1);
assert.equal(Array.from({length:64},(_,k)=>ex.web_synth_slot(k,0)).filter(Boolean).length,16);
const used=()=>Array.from({length:64},(_,k)=>ex.web_synth_slot(k,4)).reduce((a,b)=>a+b,0);
assert.equal(used(),20);
const buf=new Uint8Array(ex.memory.buffer,ex.web_synth_buffer(),ex.web_synth_capacity());
buf.fill(0,0,4098);
assert.equal(ex.web_synth_import(16,2049,22050,0,0),1);
assert.equal(ex.web_synth_slot(16,4),2);
assert.equal(ex.web_synth_slot(16,1),22050);
assert.equal(ex.web_synth_delete(0),0,"active PATCH reference must lock slot");
assert.equal(ex.web_synth_delete(16),1);
assert.equal(used(),20);
assert.equal(ex.web_synth_import(63,2049,22050,0,0),1);
const bankLen=ex.web_synth_export();
assert.ok(bankLen>0);
const bank=buf.slice(0,bankLen);
assert.equal(String.fromCharCode(...bank.subarray(0,4)),"MSU2");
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
assert.equal(fresh.web_synth_slot(63,4),2);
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
const before=saved2.slice();transfer.fill(0,0,274432);
assert.equal(fresh.web_synth_import(21,137216,44100,0,0),0);
assert.deepEqual(saved2,before);
const {parseWav}=await import("./synth-sample-pool.mjs");
const wav=new ArrayBuffer(48),v=new DataView(wav),u=new Uint8Array(wav);
u.set([82,73,70,70],0);v.setUint32(4,40,true);u.set([87,65,86,69,102,109,116,32],8);
v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);v.setUint32(24,22050,true);v.setUint32(28,44100,true);v.setUint16(32,2,true);v.setUint16(34,16,true);
u.set([100,97,116,97],36);v.setUint32(40,4,true);v.setInt16(44,-32768,true);v.setInt16(46,32767,true);
const parsed=parseWav(wav);assert.equal(parsed.rate,22050);assert.deepEqual(Array.from(parsed.bytes),[0,128,255,127]);
assert.throws(()=>parseWav(wav.slice(0,46)));
console.log("MSU2 import, raw audition, capacity rejection and WAV rate/PCM validation passed");
