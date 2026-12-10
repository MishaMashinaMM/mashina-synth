import fs from 'node:fs';
import assert from 'node:assert/strict';
const {instance:{exports:x}}=await WebAssembly.instantiate(fs.readFileSync('build/emu/felucca.wasm'));
x._initialize();x.web_nor_erase();x.web_boot();assert.equal(x.web_synth_ready(),1);
assert.equal(x.web_synth_slot_count(),16);
const n=x.web_synth_export_bank();assert.ok(n>0);
fs.mkdirSync('build/factory',{recursive:true});
fs.writeFileSync('build/factory/factory.nor',new Uint8Array(x.memory.buffer,x.web_nor(),0x100000));
fs.writeFileSync('build/factory/factory.smp',new Uint8Array(x.memory.buffer,x.web_synth_buffer(),n));
