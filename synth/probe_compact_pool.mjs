// SPDX-License-Identifier: GPL-3.0-only
// Standalone design probe; no firmware or physical flash writes.
// Run: node synth/probe_compact_pool.mjs
// Assumes durable target invalidation before preparation; does not model directory commits,
// arbitrary corruption, actual HAL timing, or physical NOR failure patterns.
function compactPoolProbe() {
  const S=4096, U=16, DATA=3, SCRATCH=3, JOURNAL=4;
  const check=(ok,msg)=>{if(!ok)throw Error(msg)};
  const crc=(a)=>{let c=0xffffffff;for(const b of a){c^=b;for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (~c)>>>0};
  const equal=(a,b)=>a.length===b.length&&a.every((v,i)=>v===b[i]);
  const erased=a=>a.every(v=>v===255);
  const magic=0x3150434d, marker=0x434f4d54;
  const cutError={};
  class Nor {
    constructor(bytes,cut=-1,fraction=1){this.bytes=bytes.slice();this.cut=cut;this.fraction=fraction;this.ops=0;}
    read(off,n){check(off>=0&&off+n<=this.bytes.length,"read range");return this.bytes.slice(off,off+n);}
    change(off,n,fn){check(off>=0&&off+n<=this.bytes.length,"write range");let stop=this.ops++===this.cut;let m=stop?Math.floor(n*this.fraction):n;for(let i=0;i<m;i++)this.bytes[off+i]=fn(this.bytes[off+i],i);if(stop)throw cutError;}
    erase(sector){check(sector>=0&&sector<=JOURNAL,"erase range");this.change(sector*S,S,()=>255);}
    program(off,a){check(a.length&&Math.floor(off/256)===Math.floor((off+a.length-1)/256),"page boundary");this.change(off,a.length,(old,i)=>{check((old&a[i])===a[i],"NOR 0->1");return old&a[i]});}
    pages(off,a){for(let i=0;i<a.length;){let n=Math.min(a.length-i,256-((off+i)%256));this.program(off+i,a.slice(i,i+n));i+=n;}}
  }
  function record(target,image){
    const a=new Uint8Array(20),v=new DataView(a.buffer);
    v.setUint32(0,magic,true);v.setUint32(4,target,true);v.setUint32(8,crc(image),true);v.setUint32(12,crc(a.slice(0,12)),true);v.setUint32(16,marker,true);return a;
  }
  function active(n){
    const a=n.read(JOURNAL*S,20),v=new DataView(a.buffer);
    if(v.getUint32(0,true)!==magic||v.getUint32(16,true)!==marker||v.getUint32(12,true)!==crc(a.slice(0,12)))return null;
    const target=v.getUint32(4,true),image=n.read(SCRATCH*S,S);
    check(target<DATA&&crc(image)===v.getUint32(8,true),"valid journal but damaged image: fail closed");
    return {target,image};
  }
  function recover(n){
    const r=active(n);
    if(r){n.erase(r.target);n.pages(r.target*S,r.image);check(equal(n.read(r.target*S,S),r.image),"restore verify");}
    if(!erased(n.read(JOURNAL*S,S))){n.erase(JOURNAL);check(erased(n.read(JOURNAL*S,S)),"journal clear verify");}
  }
  function prepare(n,off,len){
    check(off%U===0&&len%U===0&&off>=0&&off+len<=DATA*S,"extent bounds");
    check(erased(n.read(JOURNAL*S,S)),"journal not clean");
    for(let sec=Math.floor(off/S);sec<=Math.floor((off+len-1)/S);sec++){
      let lo=Math.max(off,sec*S)-sec*S,hi=Math.min(off+len,(sec+1)*S)-sec*S;
      if(lo===0&&hi===S){n.erase(sec);check(erased(n.read(sec*S,S)),"full erase verify");continue;}
      let image=n.read(sec*S,S);image.fill(255,lo,hi);
      n.erase(SCRATCH);n.pages(SCRATCH*S,image);check(equal(n.read(SCRATCH*S,S),image),"scratch verify");
      const r=record(sec,image);n.program(JOURNAL*S,r.slice(0,16));n.program(JOURNAL*S+16,r.slice(16));
      check(active(n)?.target===sec,"journal verify");
      recover(n);
    }
  }
  function attempt(n,off,len,payload){
    // Abstract contract: durable directory has already removed target slot.
    prepare(n,off,len);n.pages(off,payload);
    check(equal(n.read(off,payload.length),payload),"payload verify");
    check(erased(n.read(JOURNAL*S,S)),"commit requires clean journal");
    // Real implementation commits new directory entry only here.
  }
  const base=new Uint8Array((JOURNAL+1)*S).fill(255);
  for(let i=0;i<DATA*S;i++)base[i]=(i*41+(i>>>4)*13)&255;
  let cases=0,recoveryCases=0;
  const fractions=[0,0.01,0.25,0.5,0.99,1];
  for(const [off,len] of [[336,352],[S-128,512],[S-128,S+512],[S, S],[0,16],[DATA*S-16,16]]){
    const payload=new Uint8Array(len-3).fill(0x5a);
    const neighbors=n=>{check(equal(n.read(0,off),base.slice(0,off)),"left neighbour changed");check(equal(n.read(off+len,DATA*S-off-len),base.slice(off+len,DATA*S)),"right neighbour changed");};
    const normal=new Nor(base);attempt(normal,off,len,payload);neighbors(normal);
    for(let cut=0;cut<normal.ops;cut++)for(const f of fractions){
      const n=new Nor(base,cut,f);
      try{attempt(n,off,len,payload);throw Error("expected cut");}catch(e){if(e!==cutError)throw e;}
      const boot=new Nor(n.bytes);recover(boot);neighbors(boot);check(erased(boot.read(JOURNAL*S,S)),"journal still active");
      // A subsequent attempt must be safe regardless of stale bytes.
      attempt(boot,off,len,payload);neighbors(boot);
      cases++;
      if(active(n)){
        const probe=new Nor(n.bytes);recover(probe);
        for(let rc=0;rc<probe.ops;rc++)for(const rf of [0,0.5,1]){
          const interrupted=new Nor(n.bytes,rc,rf);
          try{recover(interrupted);throw Error("expected recovery cut");}catch(e){if(e!==cutError)throw e;}
          const again=new Nor(interrupted.bytes);recover(again);neighbors(again);
          check(erased(again.read(JOURNAL*S,S)),"repeat recovery did not clear");recoveryCases++;
        }
      }
    }
  }
  // Geometry test: 67/8/1 sectors, scratch and journal outside allocator.
  const segments=[67*S/U,8*S/U,1*S/U],total=segments.reduce((a,b)=>a+b,0);
  check(total===19456&&total<65536,"directory geometry");
  function plan(extents,bytes){
    const count=Math.ceil(bytes/U),sorted=extents.slice().sort((a,b)=>a[0]-b[0]);let start=0,best=null;
    for(const size of segments){let end=start+size,p=start;for(const [lo,n] of sorted){if(lo<start||lo>=end)continue;check(lo>=p&&lo+n<=end,"invalid existing extent");if(lo-p>=count&&(!best||lo-p<best.gap))best={first:p,count,gap:lo-p};p=lo+n;}if(end-p>=count&&(!best||end-p<best.gap))best={first:p,count,gap:end-p};start=end;}return best;
  }
  check(plan([],268*1024)?.count===17152,"maximum contiguous allocation");
  check(!plan([],268*1024+1),"cross segment allocation");
  let extents=[];for(let i=0;i<64;i++){const r=plan(extents,336);check(r,"64 short samples");extents.push([r.first,r.count]);}
  check(extents.reduce((s,e)=>s+e[1]*U,0)===21504,"short sample allocation");
  return {mutationPowerCuts:cases,recoveryPowerCuts:recoveryCases,usableKiB:total*U/1024,shortSampleBytes:336*64,allocatedShortSampleBytes:21504};
}
console.log(JSON.stringify(compactPoolProbe(),null,2));
