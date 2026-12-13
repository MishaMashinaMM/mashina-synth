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
ok(key(1));assert.equal(w.studio_page(),3);ok(key(5));assert.equal(w.studio_page(),5);
const bytes=new Uint8Array(w.memory.buffer,w.studio_media(),w.studio_media_size()).slice();
ok(w.studio_boot(0));ok(key(1,1));ok(knob(7,3));ok(key(7));assert.equal(w.studio_id(),4);assert.equal(w.studio_notes(),1);
assert.deepEqual(bytes,new Uint8Array(w.memory.buffer,w.studio_media(),w.studio_media_size()));
assert(rects>100&&texts>100);
console.log("PASS: actual WASM screen routing, unsaved song/motif playback, dirty discard, recording review, save, catalog and NOR reload",rects,texts,events.length);
