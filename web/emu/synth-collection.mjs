// SPDX-License-Identifier: GPL-3.0-only
// MSA1 portable collection. Logical resources, not a raw NOR image.
export const MAX_SYNTH_BYTES=330*1024;
const HEAD=32, ORDER=64, PREFS=10, PROJECT=1924;
const NONE=255, limits=[2,1,1,2,3,4,5,5,1,1];
const equal=(a,b)=>a.length===b.length&&a.every((v,i)=>v===b[i]);
const tag=b=>String.fromCharCode(...b.subarray(0,4));
const dv=b=>new DataView(b.buffer,b.byteOffset,b.byteLength);
function require(ok,msg){if(!ok)throw Error(msg);}
function crc(b,skip=-1,start=0){
  let c=0xffffffff;
  for(let i=start;i<b.length;i++){
    if(i>=skip&&i<skip+4&&skip>=0)continue;
    c^=b[i];for(let j=0;j<8;j++)c=(c>>>1)^((c&1)?0xedb88320:0);
  }
  return (~c)>>>0;
}
function parseProject(b){
  require(b.length===PROJECT&&tag(b)==="MSJ1"&&dv(b).getUint32(4,true)===PROJECT-20&&dv(b).getUint32(16,true)===crc(b,16),"Invalid PROJECT record");
  return Array.from({length:64},(_,k)=>k).filter(k=>b[8+(k>>3)]&(1<<(k&7)));
}
function parseBank(b){
  if(!b.length)return [];
  const d=dv(b),n=b.length>=16?d.getUint32(12,true):0;
  require(tag(b)==="MSU4"&&n>=1&&n<=64&&16+32*n<=b.length&&d.getUint32(4,true)===b.length&&d.getUint32(8,true)===crc(b,-1,16),"Invalid MSU4 sample bank");
  let p=16+32*n,last=-1,used=0;
  const out=[];
  for(let i=0;i<n;i++){
    const off=16+i*32,t=d.getUint32(off,true),slot=t&255,rate=(t>>>8)&65535,fmt=t>>>24,frames=d.getUint32(off+4,true),lo=d.getUint32(off+8,true),hi=d.getUint32(off+12,true),size=frames*(fmt===1?1:2);
    require(slot>last&&slot<64&&rate>=8000&&rate<=44100&&fmt<=1&&frames&&size<=268*1024&&size<=b.length-p&&(!hi?lo===0:lo<hi&&hi<=frames),"Invalid sample geometry");
    const name=b.subarray(off+16,off+32),end=name.indexOf(0);
    require(end>0&&end<=15&&name.subarray(0,end).every(c=>c>=32&&c<=126)&&name.subarray(end).every(c=>c===0),"Invalid sample name");
    out.push({slot,rate,depth:fmt?8:16,frames,lo,hi,name:name.slice(),bytes:b.subarray(p,p+size)});
    used+=Math.ceil(size/16)*16;p+=size;last=slot;
  }
  require(p===b.length&&used<=304*1024,"Sample bank exceeds pool");
  return out;
}
export function inspectSynth(input){
  const b=input instanceof Uint8Array?input:new Uint8Array(input);
  require(b.length>=HEAD+ORDER+PREFS+PROJECT&&b.length<=MAX_SYNTH_BYTES,"Invalid .SYNTH size");
  const d=dv(b),mask=b[16],active=b[17],last=b[18],flags=b[19],bn=d.getUint32(12,true);
  require(tag(b)==="MSA1"&&d.getUint32(4,true)===b.length&&d.getUint32(8,true)===crc(b,8)&&mask<16&&flags<=1&&b.subarray(20,HEAD).every(v=>!v),"Invalid .SYNTH header or CRC");
  require([active,last].every(k=>k===NONE||(k<4&&!!(mask&(1<<k)))),"Invalid active project reference");
  const count=[0,1,2,3].filter(k=>mask&(1<<k)).length;
  require(HEAD+ORDER+PREFS+bn+PROJECT*(count+1)===b.length,"Invalid collection lengths");
  const prefs=b.subarray(HEAD+ORDER,HEAD+ORDER+PREFS);
  require(prefs.every((v,i)=>flags?v<=limits[i]:v===0),"Invalid device preferences");
  let p=HEAD+ORDER+PREFS;
  const bank=b.subarray(p,p+bn),samples=parseBank(bank);p+=bn;
  const order=Array.from(b.subarray(HEAD,HEAD+ORDER)),present=new Set(samples.map(s=>s.slot));
  require(order.slice(samples.length).every(v=>v===NONE)&&new Set(order.slice(0,samples.length)).size===samples.length&&order.slice(0,samples.length).every(k=>present.has(k)),"Invalid sample restore order");
  const saved=Array(4).fill(null),missing=new Set();
  const check=r=>parseProject(r).forEach(k=>{if(!present.has(k))missing.add(k);});
  for(let k=0;k<4;k++)if(mask&(1<<k)){saved[k]=b.subarray(p,p+PROJECT);check(saved[k]);p+=PROJECT;}
  const working=b.subarray(p);check(working);
  return {bank,samples,order:order.slice(0,samples.length),saved,working,prefs:flags?prefs:null,active,last,mask,missing:[...missing].sort((a,b)=>a-b)};
}
function buffer(ex,n){require(n<=ex.web_synth_capacity(),"Transfer exceeds buffer");return new Uint8Array(ex.memory.buffer,ex.web_synth_buffer(),n);}
function resource(ex,slot){const n=ex.web_synth_resource_export(2,slot);require(n===PROJECT,"Cannot capture project "+slot);return buffer(ex,n).slice();}
function bankBytes(ex){const count=Array.from({length:64},(_,k)=>ex.web_synth_slot(k,0)).filter(Boolean).length;if(!count)return new Uint8Array();const n=ex.web_synth_export();require(n>0,"Cannot capture sample bank");return buffer(ex,n).slice();}
function prefsOf(ex){return Uint8Array.from({length:PREFS},(_,k)=>ex.web_synth_backup_pref(k));}
export function exportSynth(ex,includePrefs=true){
  require(ex.web_synth_ready()&&!ex.web_synth_render_busy(),"Firmware not ready or rendering");
  const mask=ex.web_synth_project_mask(),active=ex.web_synth_active_project(),last=ex.web_synth_backup_last();
  const bank=bankBytes(ex),samples=parseBank(bank),order=samples.map(s=>s.slot).sort((a,b)=>ex.web_synth_backup_order(a)-ex.web_synth_backup_order(b)||a-b);
  const projects=[];for(let k=0;k<4;k++)if(mask&(1<<k))projects.push(resource(ex,k));
  projects.push(resource(ex,4));
  const b=new Uint8Array(HEAD+ORDER+PREFS+bank.length+projects.length*PROJECT),d=dv(b);
  b.set([77,83,65,49]);d.setUint32(4,b.length,true);d.setUint32(12,bank.length,true);
  b.set([mask,active,last,includePrefs?1:0],16);b.fill(NONE,HEAD,HEAD+ORDER);b.set(order,HEAD);
  if(includePrefs)b.set(prefsOf(ex),HEAD+ORDER);
  let p=HEAD+ORDER+PREFS;b.set(bank,p);p+=bank.length;for(const r of projects){b.set(r,p);p+=r.length;}
  d.setUint32(8,crc(b,8),true);inspectSynth(b);return b;
}
// Candidate must be a NEW emulator instance, never the active instance.
// Throwing discards the candidate; live NOR and working project remain intact.
export function restoreSynth(candidate,live,input,restorePrefs=false){
  require(candidate!==live,"Restore requires isolated emulator");
  require(!live.web_synth_render_busy(),"Stop rendering before importing");
  const a=inspectSynth(input),prefs=restorePrefs&&a.prefs?a.prefs:prefsOf(live);
  require(candidate.web_synth_backup_reset(),"Could not initialize empty candidate");
  const bySlot=new Map(a.samples.map(s=>[s.slot,s]));
  for(const k of a.order){
    const s=bySlot.get(k);
    buffer(candidate,s.bytes.length).set(s.bytes);
    for(let i=0;i<15;i++)candidate.web_synth_set_name_char(i,s.name[i]);
    require(candidate.web_synth_import_format(k,s.frames,s.rate,s.lo,s.hi,s.depth),"Sample restore refused at S"+(k+1));
  }
  require(equal(bankBytes(candidate),a.bank),"Sample readback mismatch");
  for(let k=0;k<4;k++)if(a.saved[k]){
    buffer(candidate,PROJECT).set(a.saved[k]);
    require(candidate.web_synth_resource_import(2,k,PROJECT),"Project restore refused at "+String.fromCharCode(65+k));
    require(equal(resource(candidate,k),a.saved[k]),"Saved project readback mismatch");
  }
  const transfer=buffer(candidate,PROJECT+PREFS);transfer.set(a.working);transfer.set(prefs,PROJECT);
  require(candidate.web_synth_backup_finish(a.active,a.last,transfer.length),"Working project or preferences refused");
  require(candidate.web_synth_project_mask()===a.mask&&candidate.web_synth_active_project()===a.active&&candidate.web_synth_backup_last()===a.last&&equal(resource(candidate,4),a.working)&&equal(prefsOf(candidate),prefs),"Collection readback mismatch");
  return a;
}
