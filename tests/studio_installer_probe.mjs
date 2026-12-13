import assert from "node:assert/strict";
import {chromium} from "playwright";
import {pathToFileURL} from "node:url";
import {createServer} from "node:http";
import {readFileSync,mkdtempSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import path from "node:path";

const dir=path.resolve("build/studio-trial");
const pageHTML=readFileSync(path.join(dir,"index.html"),"utf8");
const manifest=JSON.parse(readFileSync(path.join(dir,"manifest.json"),"utf8"));
const tmp=mkdtempSync(path.join(tmpdir(),"studio-installer-"));
const broken=path.join(tmp,"broken.html");
assert(pageHTML.includes(manifest.sha256));
assert.equal(manifest.product,"FM-1_923");
assert.equal(manifest.version,"ST04-"+manifest.commit.slice(0,7));
writeFileSync(broken,pageHTML.replace(manifest.sha256,"0".repeat(64)));
const server=createServer((req,res)=>{
 if(req.url!=="/"&&req.url!=="/index.html"){res.writeHead(404);res.end();return;}
 res.writeHead(200,{"Content-Type":"text/html; charset=utf-8"});res.end(pageHTML);
});
await new Promise(r=>server.listen(0,"127.0.0.1",r));
const browser=await chromium.launch({headless:true});
try{
 for(const url of [pathToFileURL(path.join(dir,"index.html")).href,"http://127.0.0.1:"+server.address().port+"/"]){
  const page=await browser.newPage();
  const errors=[];let external=0;
  page.on("pageerror",e=>errors.push(e.message));
  page.on("request",r=>{if(r.url()!==url)external++;});
  // Mock only MIDI permission/empty ports, never a physical write.
  await page.addInitScript(()=>{
   window.midiCalls=0;
   Object.defineProperty(navigator,"requestMIDIAccess",{configurable:true,value:async opts=>{
    window.midiCalls++;if(!opts.sysex)throw Error("SysEx expected");
    return {inputs:new Map(),outputs:new Map()};
   }});
  });
  await page.goto(url);
  await page.waitForFunction(()=>document.querySelector("#status").textContent.startsWith("Verified STUDIO"),{},{timeout:10000});
  assert((await page.locator("#status").textContent()).includes(manifest.version));
  assert.equal(await page.locator("#detect").isEnabled(),true);
  assert.equal(await page.locator("#install").isEnabled(),false);
  assert.equal(await page.locator("#resume").isEnabled(),false);
  await page.locator("#confirm").check();
  assert.equal(await page.locator("#install").isEnabled(),true);
  assert.equal(await page.locator("#resume").isEnabled(),true);
  await page.locator("#detect").click();
  await page.waitForFunction(()=>document.querySelector("#status").textContent.includes("No bidirectional MIDI ports"));
  assert.equal(await page.evaluate(()=>window.midiCalls),1);
  assert.equal(await page.locator("#detect").isEnabled(),true);
  assert.equal(await page.locator("#install").isEnabled(),true);
  assert.deepEqual(errors,[]);assert.equal(external,0);
  await page.close();
 }
 const invalid=await browser.newPage();
 await invalid.goto(pathToFileURL(broken).href);
 await invalid.waitForFunction(()=>document.querySelector("#status").textContent.includes("integrity verification failed"));
 assert.equal(await invalid.locator("#install").isEnabled(),false);
 assert.equal(await invalid.locator("#detect").isEnabled(),false);
 await invalid.close();
 const noMIDI=await browser.newPage();
 await noMIDI.addInitScript(()=>Object.defineProperty(navigator,"requestMIDIAccess",{value:undefined,configurable:true}));
 await noMIDI.goto(pathToFileURL(path.join(dir,"index.html")).href);
 await noMIDI.waitForFunction(()=>document.querySelector("#status").textContent.includes("Web MIDI unavailable"));
 assert.equal(await noMIDI.locator("#detect").isEnabled(),false);
 console.log("PASS: actual STUDIO installer offline file and localhost startup, embedded package hash/identity, confirmation gating, non-writing MIDI detection, no-MIDI guidance and corrupt package rejection");
}finally{await browser.close();await new Promise(r=>server.close(r));rmSync(tmp,{recursive:true,force:true});}
