import fs from 'node:fs';
import assert from 'node:assert/strict';
const {instance:{exports:x}}=await WebAssembly.instantiate(fs.readFileSync('build/emu/felucca.wasm'),{});
x._initialize();x.web_nor_erase();x.web_boot();assert.equal(x.web_synth_ready(),1);
assert.equal(Array.from({length:64},(_,i)=>x.web_synth_slot(i,0)).filter(Boolean).length,16);
const n=x.web_synth_export();assert.ok(n>0);
fs.mkdirSync('build/factory',{recursive:true});
fs.writeFileSync('build/factory/factory.nor',new Uint8Array(x.memory.buffer,x.web_nor(),x.web_nor_size()));
fs.writeFileSync('build/factory/factory.smp',new Uint8Array(x.memory.buffer,x.web_synth_buffer(),n));
