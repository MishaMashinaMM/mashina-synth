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
