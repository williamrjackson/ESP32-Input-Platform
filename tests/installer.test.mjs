import assert from 'node:assert/strict';
import fs from 'node:fs';
import {webcrypto} from 'node:crypto';
import {startInstaller,validatePackage} from '../installer/app.js';

const root=new URL('../_site/',import.meta.url);
const release=JSON.parse(fs.readFileSync(new URL('release.json',root)));
const manifest=JSON.parse(fs.readFileSync(new URL(release.manifest,root)));
const base='https://williamrjackson.github.io/ESP32-Input-Platform/';
const clone=v=>JSON.parse(JSON.stringify(v));
validatePackage(release,manifest,base);
for(const change of [
 r=>r.chipFamily='ESP32-C3',r=>r.flashSizeMB=2,
 r=>r.manifest='https://elsewhere.example/manifest.json',
 r=>r.manifest='../manifest.json',r=>r.download='https://elsewhere.example/fw.zip',
 r=>r.files[0].size=0x10000,r=>r.files[3].size=0x300000,
 r=>r.files[1].offset=0x9000,r=>r.files[3].sha256='not a hash',
 r=>r.files.pop()
]){const r=clone(release);change(r);assert.throws(()=>validatePackage(r,manifest,base));}
for(const change of [m=>m.new_install_prompt_erase=false,m=>m.new_install_improv_wait_time=10,
 m=>m.builds[0].chipFamily='ESP32',m=>m.builds[0].parts[0].offset=0x1000,
 m=>m.builds[0].parts[0].path='https://elsewhere.example/boot.bin']){
 const m=clone(manifest);change(m);assert.throws(()=>validatePackage(release,m,base));
}

class Element{hidden=true;disabled=false;textContent='';href='';}
async function exercise({serial=true,secure=true,badHash=false,missing=false,libraryFail=false}={}){
 const elements=new Map();let toolsLoaded=0,portRequests=0;
 const document={getElementById(id){if(!elements.has(id))elements.set(id,new Element());return elements.get(id)}};
 const navigator=serial?{serial:{requestPort(){portRequests++;}}}:{};
 const fetch=async url=>{
  const relative=new URL(String(url)).pathname.slice(new URL(base).pathname.length);
  const path=new URL(relative,root);
  const ok=fs.existsSync(path)&&!missing;
  return {ok,status:ok?200:404,json:async()=>JSON.parse(fs.readFileSync(path)),arrayBuffer:async()=>{
   const b=fs.readFileSync(path);if(badHash)b[0]^=1;return b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength);
  }};
 };
 await startInstaller({document,navigator,secureContext:secure,base,fetch,crypto:webcrypto,
  loadTools:async()=>{toolsLoaded++;if(libraryFail)throw Error('Library unavailable')}});
 assert.equal(portRequests,0,'Loading the page must not request a serial port');
 return {elements,toolsLoaded};
}
let result=await exercise();
assert.equal(result.elements.get('connect').disabled,false);
assert.equal(result.elements.get('installer').hidden,false);
assert.equal(result.elements.get('installer').manifest,new URL(release.manifest,base).href);
assert.equal(result.toolsLoaded,1);
result=await exercise({serial:false});assert.equal(result.toolsLoaded,0);assert.equal(result.elements.get('connect').disabled,true);
assert.match(result.elements.get('status').textContent,/Chrome or Edge/);
assert.equal(result.elements.get('download').hidden,false);
result=await exercise({secure:false});assert.equal(result.toolsLoaded,0);assert.match(result.elements.get('status').textContent,/HTTPS/);
result=await exercise({badHash:true});assert.equal(result.toolsLoaded,0);assert.equal(result.elements.get('connect').disabled,true);
assert.match(result.elements.get('status').textContent,/integrity/);
result=await exercise({missing:true});assert.equal(result.elements.get('connect').disabled,true);assert.match(result.elements.get('status').textContent,/404/);
result=await exercise({libraryFail:true});assert.equal(result.elements.get('connect').disabled,true);assert.equal(result.elements.get('download').hidden,false);
console.log('PASS: installer readiness, project paths, target/offset validation, integrity failures, unsupported browsers and no automatic USB access');
