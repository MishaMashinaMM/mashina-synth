import assert from "node:assert/strict";
import fs from "node:fs";
const events=[];let rects=0,texts=0,w;
const {instance}=await WebAssembly.instantiate(fs.readFileSync("build/studio-emulator/studio.wasm"),{env:{
 rect(x,y,ww,h,c){assert(x>=0&&y>=0&&ww>0&&h>0&&x+ww<=240&&y+h<=240);rects++},
 text(x,y,p,c){assert(x>=0&&y>=0&&y<=233);texts++},
 note(tick,t,ch,p,v,tok){assert(t>=0&&t<6&&ch>=1&&ch<=16&&p>=0&&p<128&&tok>0);events.push({tick,t,ch,p,v,tok})}
}});
w=instance.exports;
const key=(k,h=0)=>{let rc=w.studio_key(k,h);w.studio_draw();return rc};
const knob=(k,d)=>{let rc=w.studio_knob(k,d);w.studio_draw();return rc};
const ok=(x)=>assert.equal(x,0);
ok(w.studio_boot(1));w.studio_draw();assert.equal(w.studio_id(),1);
let gen=w.studio_generation();
ok(key(2));assert.equal(w.studio_page(),1);assert.equal(w.studio_song_length(),4);
ok(knob(5,4));ok(knob(7,1));ok(key(7));assert.equal(w.studio_song_length(),5);assert.equal(w.studio_dirty(),1);
assert.equal(w.studio_generation(),gen);
ok(key(6));for(let i=0;i<10;i++)ok(w.studio_elapsed(1000000));assert.equal(w.studio_running(),0);
assert(events.some(e=>e.t===0&&e.v&&e.tick===7680));
assert(events.some(e=>e.t===5&&e.v));
assert.equal(w.studio_generation(),gen);
ok(key(4));ok(key(7));assert.equal(w.studio_dirty(),0);assert.notEqual(w.studio_generation(),gen);
ok(key(1));ok(knob(7,3));assert.equal(w.studio_id(),4);assert.equal(w.studio_notes(),0);
ok(key(7));assert.equal(w.studio_notes(),1);gen=w.studio_generation();events.length=0;
ok(key(6));ok(w.studio_elapsed(1000000));ok(key(6));assert(events.some(e=>e.v&&e.p===60));assert.equal(w.studio_generation(),gen);
assert.equal(key(3),-5);assert.equal(w.studio_modal(),1);
ok(knob(5,-1));ok(key(7));assert.equal(w.studio_page(),2);assert.equal(w.studio_record_state(),0);
ok(knob(4,1));ok(key(3));ok(key(6));assert.equal(w.studio_record_state(),2);
ok(w.studio_input(1,1,64,100));ok(w.studio_elapsed(100000));ok(w.studio_input(1,1,64,0));
ok(key(6));assert.equal(w.studio_record_state(),3);assert.equal(w.studio_take_count(),1);
ok(key(7));assert.equal(w.studio_page(),0);assert.equal(w.studio_notes(),1);assert.equal(w.studio_dirty(),1);
ok(key(4));ok(key(7));assert.equal(w.studio_dirty(),0);
ok(key(1));assert.equal(w.studio_page(),3);ok(key(5));assert.equal(w.studio_page(),7);ok(knob(5,1));assert.equal(w.studio_page(),5);ok(knob(5,1));assert.equal(w.studio_page(),17);
const bytes=new Uint8Array(w.memory.buffer,w.studio_media(),w.studio_media_size()).slice();
ok(w.studio_boot(0));ok(key(1,1));ok(knob(7,3));ok(key(7));assert.equal(w.studio_id(),4);assert.equal(w.studio_notes(),1);
assert.deepEqual(bytes,new Uint8Array(w.memory.buffer,w.studio_media(),w.studio_media_size()));
assert(rects>100&&texts>100);
console.log("PASS: actual WASM screen routing, unsaved song/motif playback, dirty discard, recording review, save, catalog and NOR reload",rects,texts,events.length);

const d=(await WebAssembly.instantiate(fs.readFileSync("build/studio-emulator/studio-dsp.wasm"),{})).instance.exports;
ok(d.studio_dsp_init());assert.equal(d.studio_dsp_frames(),64);
let energy=0,hash=2166136261;
function render(blocks){let e=0;for(let i=0;i<blocks;i++){const ptr=d.studio_dsp_render(),a=new Int32Array(d.memory.buffer,ptr,128);for(const x of a){assert(Number.isFinite(x));e+=Math.abs(x);hash=Math.imul(hash^x,16777619)}}return e}
for(let t=0;t<5;t++){ok(d.studio_dsp_preset(t,t));ok(d.studio_dsp_set(t,7,0));ok(d.studio_dsp_set(t,9,127));for(let n=0;n<4;n++)d.studio_dsp_note(t,36+t*5+n*3,100)}
for(const p of [36,38,42,49]){d.studio_dsp_note(5,p,100);d.studio_dsp_note(5,p,0)}
assert.equal(d.studio_dsp_voices(),24);energy=render(64);assert(energy>0);assert.equal(d.studio_dsp_steals(),0);
ok(d.studio_dsp_set(0,4,20));const h=hash;assert(render(32)>0&&hash!==h);
d.studio_dsp_panic();render(32);assert.equal(d.studio_dsp_voices(),0);
assert.equal(d.studio_dsp_set(0,0,5),-1);assert.equal(d.studio_dsp_set(5,0,0),-1);
console.log("PASS: actual inherited ANALOG + percussion WASM stereo PCM, 24 logical voices, no steals, editable cutoff, panic",energy,hash>>>0);
