import {inspectSynth,MAX_SYNTH_BYTES} from "./synth-collection.mjs";
// SPDX-License-Identifier: GPL-3.0-only
// WAV import preserves supported source rates; stereo is downmixed.
export function parseWav(input,allowResample=false) {
  const d=new DataView(input), tag=o=>String.fromCharCode(...new Uint8Array(input,o,4));
  if(d.byteLength<12||tag(0)!=="RIFF"||tag(8)!=="WAVE")throw Error("Expected RIFF/WAVE");
  const limit=d.getUint32(4,true)+8;
  if(limit>input.byteLength||limit<12)throw Error("Truncated WAV");
  let fmt=null, data=null, loopStart=0,loopEnd=0;
  for(let o=12;o+8<=limit;) {
    const kind=tag(o),len=d.getUint32(o+4,true),p=o+8;
    if(len>limit-p)throw Error("Truncated WAV chunk");
    if(kind==="fmt "&&len>=16)fmt={format:d.getUint16(p,true),channels:d.getUint16(p+2,true),rate:d.getUint32(p+4,true),align:d.getUint16(p+12,true),bits:d.getUint16(p+14,true)};
    if(kind==="data")data={p,len};
    if(kind==="smpl"&&len>=60&&d.getUint32(p+28,true)&&d.getUint32(p+40,true)===0){
      loopStart=d.getUint32(p+44,true);loopEnd=d.getUint32(p+48,true)+1;
    }
    o=p+len+(len&1);
  }
  if(!fmt||!data)throw Error("WAV lacks format or data");
  const {format,channels,rate,align,bits}=fmt;
  if(![1,2].includes(channels)||rate<8000||rate>(allowResample?192000:44100)||
      !((format===1&&[8,16,24,32].includes(bits))||(format===3&&[32,64].includes(bits)))||
      align!==channels*bits/8||data.len%align)throw Error("Use mono/stereo PCM or float WAV at 8–44.1 kHz");
  const n=data.len/align;if(!n||n*2>(allowResample?32*1024*1024:319488))throw Error("Sample too long; trim it or select a lower import rate");
  if(loopEnd>n||loopStart>=loopEnd){loopStart=0;loopEnd=0;}
  const bytes=new Uint8Array(n*2),out=new DataView(bytes.buffer);
  function read(p) {
    if(format===3)return bits===32?d.getFloat32(p,true):d.getFloat64(p,true);
    if(bits===8)return (d.getUint8(p)-128)/128;
    if(bits===16)return d.getInt16(p,true)/32768;
    if(bits===24){const v=d.getUint8(p)|d.getUint8(p+1)<<8|d.getUint8(p+2)<<16;return ((v<<8)>>8)/8388608;}
    return d.getInt32(p,true)/2147483648;
  }
  for(let i=0;i<n;i++){
    let v=0;for(let c=0;c<channels;c++){const x=read(data.p+i*align+c*bits/8);if(!Number.isFinite(x))throw Error("Invalid float sample");v+=x/channels;}
    out.setInt16(i*2,Math.max(-32768,Math.min(32767,Math.round(v*32768))),true);
  }
  return {bytes,rate,loopStart,loopEnd};
}

// Web Audio's offline resampler filters the input rather than dropping frames.
export function encodeDepth(sample,depth=16) {
  depth=Number(depth);if(depth!==8&&depth!==16)throw Error('Invalid PCM depth');
  if(depth===16)return {...sample,depth};
  const d=new DataView(sample.bytes.buffer,sample.bytes.byteOffset,sample.bytes.byteLength),bytes=new Uint8Array(sample.bytes.length/2);
  for(let i=0;i<bytes.length;i++)bytes[i]=Math.max(-128,Math.min(127,Math.round(d.getInt16(i*2,true)/256)))&255;
  return {...sample,bytes,depth};
}
export async function prepareWav(file,rateChoice,depth=16) {
  if(file.size>32*1024*1024)throw Error("Audio file exceeds 32 MiB");
  const target=Number(rateChoice);
  depth=Number(depth);if(depth!==8&&depth!==16)throw Error('Invalid PCM depth');
  const maxBytes=274432; // largest physically contiguous segment
  const s=parseWav(await file.arrayBuffer(),true);
  if(!target||target===s.rate){if(s.rate>44100)throw Error('Select an import rate no higher than 44.1 kHz');const out=encodeDepth(s,depth);if(out.bytes.length>maxBytes)throw Error('Sample exceeds the largest contiguous extent');return out;}
  if(![8000,11025,16000,22050,32000,44100].includes(target))throw Error("Invalid target rate");
  const frames=Math.max(1,Math.round(s.bytes.length/2*target/s.rate));
  if(frames*(depth/8)>maxBytes)throw Error("Sample exceeds the pool at this rate; trim it or select a lower rate");
  const ctx=new OfflineAudioContext(1,frames,target);
  const buf=ctx.createBuffer(1,s.bytes.length/2,s.rate), samples=buf.getChannelData(0),d=new DataView(s.bytes.buffer,s.bytes.byteOffset,s.bytes.byteLength);
  for(let i=0;i<samples.length;i++)samples[i]=d.getInt16(i*2,true)/32768;
  const src=ctx.createBufferSource();src.buffer=buf;src.connect(ctx.destination);src.start();
  const mono=(await ctx.startRendering()).getChannelData(0),bytes=new Uint8Array(frames*2),out=new DataView(bytes.buffer);
  for(let i=0;i<frames;i++)out.setInt16(i*2,Math.max(-32768,Math.min(32767,Math.round(mono[i]*32768))),true);
  let loopStart=Math.min(frames,Math.round(s.loopStart*target/s.rate)),loopEnd=Math.min(frames,Math.round(s.loopEnd*target/s.rate));
  if(loopStart>=loopEnd)loopStart=loopEnd=0;
  return encodeDepth({bytes,rate:target,loopStart,loopEnd},depth);
}
// Portable headers advertise logical slot dependencies, not waveform identity.
export function inspectResource(bytes,kind){
  const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  const expected=kind===1?"MSK1":kind===2?"MSJ1":"";
  if(!expected||bytes.length<20||String.fromCharCode(...bytes.subarray(0,4))!==expected||
     d.getUint32(4,true)!==bytes.length-20)throw Error("Wrong resource format or version");
  let crc=0xffffffff;
  for(let i=0;i<bytes.length;i++){if(i>=16&&i<20)continue;crc^=bytes[i];for(let j=0;j<8;j++)crc=(crc>>>1)^((crc&1)?0xedb88320:0);}
  if((~crc>>>0)!==d.getUint32(16,true))throw Error("Resource CRC mismatch");
  const slots=[];for(let k=0;k<64;k++)if(bytes[8+(k>>3)]&(1<<(k&7)))slots.push(k);
  return slots;
}
export function createSynthPool(root){
  root.innerHTML=`<style>#synth-pool{background:#1d1d1f;color:#eee;border-color:#555}#synth-pool h2{color:#FFD430;margin:0}#synth-pool p{color:#ddd}#synth-pool .sp-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:6px;margin:12px 0}#synth-pool button{color:inherit;background:#2f2f32;border:1px solid #777;border-radius:4px}#synth-pool .sp-grid button{text-align:left;min-height:48px}#synth-pool button.selected{border-color:#FFD430;outline:1px solid #FFD430}#synth-pool button:disabled{opacity:.45}#synth-pool .sp-actions{display:flex;flex-wrap:wrap;gap:8px}#synth-pool progress{width:100%;accent-color:#FFD430}</style>
    <h2>COMPLETE COLLECTION</h2>
    <p>One .SYNTH file includes every sample, saved project and current working project. Import replaces the collection, including empty slots.</p>
    <div class="sp-actions"><label><input type="checkbox" class="sp-prefs" checked> Include / restore device preferences</label><button data-a="collection-export">Export all .SYNTH</button><button data-a="collection-import">Import all .SYNTH</button></div>
    <input hidden type="file" class="sp-collection" accept=".synth"><hr>
    <h2>SAMPLE POOL</h2><p>64 slots · PCM8 / PCM16 mono · 304 KiB · 16-byte allocation</p>
    <progress max="311296" value="0"></progress><p class="sp-cap">Switch on to inspect the pool.</p>
    <div class="sp-grid"></div><p class="sp-detail">Select a slot.</p>
    <div class="sp-actions"><label>Import rate <select class="sp-rate"><option value="0">Original</option><option value="44100">44.1 kHz</option><option value="32000">32 kHz</option><option value="22050">22.05 kHz</option><option value="16000">16 kHz</option><option value="11025">11.025 kHz</option><option value="8000">8 kHz</option></select></label><label>Format <select class="sp-depth"><option value="16">PCM16 (default)</option><option value="8">PCM8 (half size)</option></select></label><button data-a="wav">Import WAV</button><button data-a="audition">Audition</button><button data-a="delete">Delete</button><button data-a="bank">Import .SMP</button><button data-a="export">Export .SMP</button><button data-a="refresh">Refresh</button></div>
    <input hidden type="file" class="sp-wav" accept=".wav,audio/wav"><input hidden type="file" class="sp-bank" accept=".smp">
    <hr><h2>PATCHES</h2>
    <p>Export an editable synthesis patch from a working track. Import replaces only that track's synthesis settings and selects SYNTH; routing, FX and arpeggiator settings stay.</p>
    <div class="sp-actions"><label>Track <select class="sp-track"><option value="0">T1</option><option value="1">T2</option><option value="2">T3</option><option value="3">T4</option></select></label><button data-a="patch-export">Export .PATCH</button><button data-a="patch-import">Import .PATCH</button></div>
    <hr><h2>PROJECTS</h2><p class="sp-projects">Saved slots A–D.</p>
    <div class="sp-actions"><label>Export source <select class="sp-project-source"><option value="4">Working project</option><option value="0">A</option><option value="1">B</option><option value="2">C</option><option value="3">D</option></select></label><button data-a="project-export">Export .PROJECT</button></div>
    <div class="sp-actions"><label>Destination <select class="sp-project-dest"><option value="0">A</option><option value="1">B</option><option value="2">C</option><option value="3">D</option></select></label><button data-a="project-import">Import .PROJECT</button><button data-a="project-load">Recall slot</button></div>
    <input hidden type="file" class="sp-resource" accept=".patch,.project"><p class="sp-deps">Patch and project files reference sample slots. Use Export all .SYNTH for a complete backup.</p>
    <p role="status" class="sp-status">Switch on the emulator first.</p><p class="sp-persist">Samples are saved in this browser. Export a bank for backup. Sample changes stop all notes. Referenced slots may be replaced; incompatible oscillators stay suspended until a suitable sample is available. Bank import merges the listed slots.</p>`;
  const q=s=>root.querySelector(s), grid=q(".sp-grid"), status=q(".sp-status"), cap=q(".sp-cap"),detail=q(".sp-detail");
  let port=null,ac=null,selected=0,slots=Array.from({length:64},()=>[0,0,0,0,0,0]),busy=false,id=0,pending=null,source=null,selectionAtPicker=0,capacity=304*1024,projects=0,active=255,resourcePicker=null,downloadName="";
  const buttons=Array.from({length:64},(_,k)=>{const b=document.createElement("button");b.type="button";b.addEventListener("click",()=>{selected=k;render();request("list");});grid.append(b);return b;});
  const label=k=>"S"+String(k+1).padStart(2,"0");
  function render(){
    const used=slots.reduce((n,s)=>n+s[4],0);q("progress").max=capacity;q("progress").value=used;
    cap.textContent=port?`${(used/1024).toFixed(2)} / ${capacity/1024} KiB allocated · ${((capacity-used)/1024).toFixed(2)} KiB free · ${slots.filter(s=>s[0]).length}/64 populated`:"Switch on to inspect the pool.";
    slots.forEach((s,k)=>{buttons[k].textContent=label(k)+(s[0]?` · ${s[6]||"SAMPLE"} · ${Math.round(s[0]/s[1]*1000)} ms · ${s[1]} Hz · PCM${s[7]||16}`:" · EMPTY");buttons[k].classList.toggle("selected",k===selected);buttons[k].disabled=!port||busy;});
    const s=slots[selected];detail.textContent=s[0]?`${label(selected)} · ${s[6]||"SAMPLE"} · ${s[0]} frames · ${s[1]} Hz · PCM${s[7]||16} · ${s[0]*(s[7]||16)/8} bytes · ${s[4]} bytes allocated · ${s[3]?("loop "+s[2]+"–"+s[3]+" (end exclusive)"):"one-shot"}${s[5]?" · IN USE":""}`:`${label(selected)} · EMPTY`;
    q(".sp-projects").textContent=Array.from({length:4},(_,i)=>String.fromCharCode(65+i)+": "+(projects&(1<<i)?"SAVED":"EMPTY")+(active===i?" (active)":"")).join(" · ");
    root.querySelectorAll("[data-a]").forEach(b=>{let a=b.dataset.a;b.disabled=!port||busy||((a==="audition"||a==="delete")&&!s[0])||(a==="export"&&!used);});
  }
  function request(action,extra={}){
    if(!port||busy)return;busy=true;pending=action;render();port.postMessage({type:"synth-pool",id:++id,action,slot:selected,...extra});
  }
  root.addEventListener("click",e=>{
    const a=e.target.closest("[data-a]")?.dataset.a;if(!a||busy||!port)return;
    if(a==="wav"){selectionAtPicker=selected;q(".sp-wav").click();}
    else if(a==="bank")q(".sp-bank").click();
    else if(a==="collection-export")request(a,{includePrefs:q(".sp-prefs").checked});
    else if(a==="collection-import")q(".sp-collection").click();
    else if(a==="delete"){if(confirm("Delete "+label(selected)+"?"))request("delete");}
    else if(a==="patch-export"||a==="project-export"){
      const kind=a==="patch-export"?1:2,source=Number(q(kind===1?".sp-track":".sp-project-source").value);
      downloadName=kind===1?"SYNTH-T"+(source+1)+".PATCH":"SYNTH-"+(source===4?"WORKING":String.fromCharCode(65+source))+".PROJECT";
      request("resource-export",{kind,source});
    }else if(a==="patch-import"||a==="project-import"){
      const kind=a==="patch-import"?1:2,dest=Number(q(kind===1?".sp-track":".sp-project-dest").value);
      resourcePicker={kind,dest};q(".sp-resource").accept=kind===1?".patch":".project";q(".sp-resource").click();
    }else if(a==="project-load"){
      const dest=Number(q(".sp-project-dest").value);
      if(confirm("Recall project "+String.fromCharCode(65+dest)+"? Unsaved working edits will be discarded."))request("resource-load",{dest});
    }else request(a==="refresh"?"list":a);
  });
  q(".sp-wav").addEventListener("change",async e=>{
    const f=e.target.files[0];e.target.value="";if(!f)return;
    try{const sample=await prepareWav(f,q(".sp-rate").value,q(".sp-depth").value);if(busy)throw Error("Another operation is active");if(slots[selectionAtPicker][0]&&!confirm("Replace "+label(selectionAtPicker)+"?"))return;request("import",{slot:selectionAtPicker,name:f.name.replace(/\.wav$/i,""),...sample});}
    catch(err){status.textContent=err.message;}
  });
  q(".sp-bank").addEventListener("change",async e=>{
    const f=e.target.files[0];e.target.value="";if(!f||!confirm("Merge this sample bank into the sample pool? Listed slots may be replaced."))return;
    try{const bytes=new Uint8Array(await f.arrayBuffer());if(busy)throw Error("Another operation is active");request("bank",{bytes});}catch(err){status.textContent=err.message;}
  });
  q(".sp-collection").addEventListener("change",async e=>{
    const f=e.target.files[0];e.target.value="";if(!f)return;
    try{
      if(f.size>MAX_SYNTH_BYTES)throw Error("Collection too large");
      const bytes=new Uint8Array(await f.arrayBuffer()),a=inspectSynth(bytes);
      const restorePrefs=q(".sp-prefs").checked&&!!a.prefs;
      const summary=a.samples.length+" samples, "+a.saved.filter(Boolean).length+" saved projects and working project."+
        (a.missing.length?"\nMissing referenced slots: "+a.missing.map(label).join(", ")+" (preserved as missing).":"")+
        "\nDevice preferences: "+(restorePrefs?"restore from file":"keep current")+".";
      if(busy)throw Error("Another operation is active");
      if(confirm("Replace ALL samples and projects, including unsaved edits? Export your current collection first.\n"+summary))request("collection-import",{bytes,restorePrefs});
    }catch(err){status.textContent=err.message;}
  });
  q(".sp-resource").addEventListener("change",async e=>{
    const f=e.target.files[0],target=resourcePicker;resourcePicker=null;e.target.value="";if(!f||!target)return;
    try{
      if(f.size>4096)throw Error("Resource file too large");
      const bytes=new Uint8Array(await f.arrayBuffer()),deps=inspectResource(bytes,target.kind);
      const missing=deps.filter(k=>!slots[k][0]);
      const info="Required slots: "+(deps.map(label).join(", ")||"none")+(missing.length?"\nMissing: "+missing.map(label).join(", ")+" (affected sources will be silent)":"");
      q(".sp-deps").textContent=info;
      const action=target.kind===1?"Replace the working patch on T"+(target.dest+1)+"?":"Replace saved project "+String.fromCharCode(65+target.dest)+"? The working project will not be recalled.";
      if(busy)throw Error("Another operation is active");
      if(confirm(action+"\n"+info+"\nSample identities are not verified; restore the matching bank for the original sound."))request("resource-import",{...target,bytes});
    }catch(err){status.textContent=err.message;}
  });
  render();
  return {
    connect(p,a){port=p;ac=a;busy=false;request("list");},
    receive(m){
      if(m.id!==id)return;busy=false;slots=m.slots;capacity=m.capacity||capacity;projects=m.projects||0;active=m.active??255;const a=pending;pending=null;render();
      if(m.error){status.textContent=m.error;return;}
      status.textContent=a==="list"?"Sample pool ready.":a+" complete.";
      if(a==="collection-export"&&m.data){
        const url=URL.createObjectURL(new Blob([m.data],{type:"application/octet-stream"}));const link=document.createElement("a");link.href=url;link.download="MASHINA.SYNTH";link.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
      }
      if(a==="collection-import"){if(source)try{source.stop();}catch{}status.textContent="Collection restored and verified. Working edits are live; save a project to retain them on restart.";}
      if(a==="export"&&m.data){const url=URL.createObjectURL(new Blob([m.data],{type:"application/octet-stream"}));const link=document.createElement("a");link.href=url;link.download="MASHINA-SYNTH.SMP";link.click();setTimeout(()=>URL.revokeObjectURL(url),1000);}
      if(a==="resource-export"&&m.data){
        const deps=inspectResource(m.data,downloadName.endsWith(".PATCH")?1:2);
        q(".sp-deps").textContent="Referenced sample slots: "+(deps.map(label).join(", ")||"none")+". Export the matching sample bank separately.";
        const url=URL.createObjectURL(new Blob([m.data],{type:"application/octet-stream"}));const link=document.createElement("a");link.href=url;link.download=downloadName;link.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
      }
      if(a==="audition"&&m.data){if(source)try{source.stop();}catch{}const d=new DataView(m.data.buffer,m.data.byteOffset,m.data.byteLength);const stride=(m.depth||16)/8,buf=ac.createBuffer(1,m.data.length/stride,m.rate),out=buf.getChannelData(0);for(let i=0;i<out.length;i++)out[i]=stride===1?d.getInt8(i)/128:d.getInt16(i*2,true)/32768;source=ac.createBufferSource();source.buffer=buf;source.connect(ac.destination);source.start();}
    },
    refresh(){request("list");},
    persistenceWarning(){q(".sp-persist").textContent="Browser storage unavailable. Export a .SYNTH collection before closing this page.";}
  };
}
