// SPDX-License-Identifier: GPL-3.0-only
// RAM-only emulator probe: no persistence, installer or legacy preset claims.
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
assert.equal(fresh.web_synth_slot(63,4),2);
assert.equal(fresh.web_synth_slot(16,0),0);
assert.equal(fresh.web_synth_export(),bankLen);
assert.deepEqual(new Uint8Array(fresh.memory.buffer,fresh.web_synth_buffer(),bankLen),bank);
console.log("SYNTH starter bank, sector accounting, locks, delete, MSU2 export and NOR restore passed");
