// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import fs from "node:fs";
const root=new URL("../build/installer/",import.meta.url);
const manifest=JSON.parse(fs.readFileSync(new URL("manifest.json",root),"utf8"));
const page=fs.readFileSync(new URL("index.html",root),"utf8");
const moduleName="fm1ota-"+manifest.commit.slice(0,12)+".js";
assert.ok(page.includes("from './"+moduleName+"'"),"HTML must import the revision-specific installer module");
assert.ok(fs.readFileSync(new URL(moduleName,root),"utf8").includes("./fm1pkg-"+manifest.commit.slice(0,12)+".js"),"Package parser must also be revision-specific");
const {pack7,probeTrialPorts,detectSynthTrial,installSynthTrial,supportsSynthInstall}=await import(new URL(moduleName,root));
assert.equal(typeof detectSynthTrial,"function");
assert.equal(typeof installSynthTrial,"function");
for(const id of ["FM-1_15","FM-1_015","FM-1_917","FM-1_918","FM-1_919","FM-1_920","FM-1_999","FM-1_001","FM-1_1000"])assert.ok(supportsSynthInstall(id),id);
for(const id of ["ota-FM-1_919","ota-FM-1_918","FM-2_919","FM-1","FM-1_","FM-1_abc","FM-1_919x"])assert.ok(!supportsSynthInstall(id),id);
function mock(inputs,outputs,routes){
    const ins=inputs.map((name,i)=>({id:"i"+i,name,state:"connected",open:async()=>{}}));
    const outs=outputs.map((name,j)=>({id:"o"+j,name,state:"connected",open:async()=>{},send(bytes){
        // Detection must never issue UPGRADE or write anything.
        assert.deepEqual(bytes,[0xf0,0,0x32,0x45,0,0,0,0x40,0x7f,0xf7]);
        for(const [out,input,identity] of routes){
            if(out!==j)continue;
            const d=Array(34).fill(0);d[1]=0x59;d[2]=0x11;
            [...identity].forEach((c,k)=>d[6+k]=c.charCodeAt(0));
            ins[input].onmidimessage?.({data:[0xf0,...pack7(d),0xf7]});
        }
    }}));
    return {inputs:new Map(ins.map(i=>[i.id,i])),outputs:new Map(outs.map(o=>[o.id,o]))};
}
const scan=a=>probeTrialPorts(a,()=>{},{hs:5});
let r=await scan(mock([],[],[]));assert.match(r.reason,/No bidirectional/);
r=await scan(mock(["FM-1","Virtual MIDI"],["FM-1","Virtual MIDI"],[[0,0,"FM-1_917"]]));assert.equal(r.device.id.text,"FM-1_917");
r=await scan(mock(["Android MIDI"],["Android MIDI"],[[0,0,"FM-1_917"]]));assert.equal(r.device.id.text,"FM-1_917");
r=await scan(mock(["USB MIDI","USB MIDI"],["USB MIDI","USB MIDI"],[[1,1,"FM-1_917"]]));assert.equal(r.device.input.id,"i1");assert.equal(r.device.output.id,"o1");
r=await scan(mock(["Unknown input"],["Unknown output"],[[0,0,"ota-FM-1_918"]]));assert.equal(r.device.id.text,"ota-FM-1_918");
await assert.rejects(scan(mock(["FM-1 A","FM-1 B"],["FM-1 A","FM-1 B"],[[0,0,"FM-1_917"],[1,1,"FM-1_917"]])),/More than one FM1/);
r=await scan(mock(["Virtual MIDI"],["Virtual MIDI"],[]));assert.match(r.reason,/No FM1 identity/);
r=await scan(mock(["MASHINA DRUMS"],["Scope","MASHINA DRUMS"],[[1,0,"FM-1_919"]]));assert.equal(r.device.id.text,"FM-1_919");assert.ok(supportsSynthInstall(r.device.id.text));assert.equal(r.device.output.name,"MASHINA DRUMS");
r=await scan(mock(["Future FM1 firmware"],["Future FM1 firmware"],[[0,0,"FM-1_1000"]]));assert.ok(supportsSynthInstall(r.device.id.text));
console.log("SYNTH MIDI discovery: zero ports, extra virtual ports, duplicate Android port labels, loader and ambiguous multiple FM1 safeguards passed");
