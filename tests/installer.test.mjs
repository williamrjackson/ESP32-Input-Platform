import assert from 'node:assert/strict';
import fs from 'node:fs';
import {webcrypto} from 'node:crypto';
import {startInstaller,validatePackage,validateCatalog,BOARDS} from '../installer/app.js';
const root=new URL('../_site/',import.meta.url),base='https://williamrjackson.github.io/ESP32-Input-Platform/';
const json=path=>JSON.parse(fs.readFileSync(new URL(path,root))),clone=v=>JSON.parse(JSON.stringify(v));
const catalog=json('boards.json'),releases={},manifests={};
validateCatalog(catalog,base);
for(const entry of catalog.boards){releases[entry.id]=json(entry.release);manifests[entry.id]=json(releases[entry.id].manifest);}
for(const boardId of Object.keys(BOARDS)){
 const release=releases[boardId],manifest=manifests[boardId];validatePackage(release,manifest,base,boardId);
 for(const change of [r=>r.boardId='unknown',r=>r.chipFamily='ESP32-C3',r=>r.flashSizeMB=2,
  r=>r.manifest='https://elsewhere.example/manifest.json',r=>r.manifest='../manifest.json',
  r=>r.download='https://elsewhere.example/fw.zip',r=>r.files[0].size=0x10000,
  r=>r.files[3].size=BOARDS[boardId].appSize+1,r=>r.files[1].offset=0x9000,
  r=>r.files[3].sha256='not a hash',r=>r.files.pop()]){
  const r=clone(release);change(r);assert.throws(()=>validatePackage(r,manifest,base,boardId));
 }
 for(const change of [m=>m.new_install_prompt_erase=false,m=>m.new_install_improv_wait_time=10,
  m=>m.name='Wrong board',m=>m.builds[0].chipFamily='ESP32',m=>m.builds[0].parts[0].offset=0x1000,
  m=>m.builds[0].parts[0].path='https://elsewhere.example/boot.bin']){
  const m=clone(manifest);change(m);assert.throws(()=>validatePackage(release,m,base,boardId));
 }
 const other=boardId==='s3'?'touch-s3':'s3';
 assert.throws(()=>validatePackage(release,manifest,base,other));
 assert.throws(()=>validatePackage(release,manifests[other],base,boardId));
}
for(const change of [c=>c.boards.pop(),c=>c.boards[1]=clone(c.boards[0]),c=>c.boards[1].flashSizeMB=4,
 c=>c.boards[1].release='https://elsewhere.example/release.json',c=>c.boards[1].release=c.boards[0].release]){
 const c=clone(catalog);change(c);assert.throws(()=>validateCatalog(c,base));
}
class Element{hidden=true;disabled=false;textContent='';href='';value='';removeAttribute(key){delete this[key];}}
async function exercise({serial=true,secure=true,badHash=false,missing=false,libraryFail=false,board='s3'}={}){
 const elements=new Map();let toolsLoaded=0,portRequests=0,dialogCallback;
 const control={holdBoard:null,gate:null,onHeld:null,rejectHeld:false};
 const document={getElementById(id){if(!elements.has(id))elements.set(id,new Element());return elements.get(id)}};
 const navigator=serial?{serial:{requestPort(){portRequests++;}}}:{};
 const fetch=async url=>{
  const relative=new URL(String(url)).pathname.slice(new URL(base).pathname.length);
  if(control.holdBoard&&relative===releases[control.holdBoard].files[3].path){control.onHeld?.();await control.gate;if(control.rejectHeld)return {ok:false,status:404};}
  const path=new URL(relative,root),ok=fs.existsSync(path)&&!missing;
  return {ok,status:ok?200:404,json:async()=>json(relative),arrayBuffer:async()=>{
   const bytes=fs.readFileSync(path);if(badHash)bytes[0]^=1;return bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength);
  }};
 };
 const controller=await startInstaller({document,navigator,secureContext:secure,base:base+'?board='+board,fetch,crypto:webcrypto,
  observeDialog:callback=>{dialogCallback=callback;},loadTools:async()=>{toolsLoaded++;if(libraryFail)throw Error('Library unavailable');}});
 assert.equal(portRequests,0,'Page loading or board selection must not request USB access');
 return {elements,controller,control,setDialog:dialogCallback,get toolsLoaded(){return toolsLoaded;},get portRequests(){return portRequests;}};
}
let result=await exercise();
assert.equal(result.elements.get('connect').disabled,false);assert.equal(result.elements.get('installer').hidden,false);
assert.equal(result.elements.get('installer').manifest,new URL(releases.s3.manifest,base).href);
assert.equal(result.elements.get('download').href,new URL(releases.s3.download,base).href);assert.equal(result.toolsLoaded,1);
await result.controller.selectBoard('touch-s3');
assert.equal(result.elements.get('installer').manifest,new URL(releases['touch-s3'].manifest,base).href);
assert.equal(result.elements.get('download').href,new URL(releases['touch-s3'].download,base).href);
assert.match(result.elements.get('target').textContent,/16 MB/);assert.match(result.elements.get('restart').textContent,/disconnect/i);
assert.match(result.elements.get('compatibility').textContent,/larger screens/);assert.equal(result.toolsLoaded,1);
await result.controller.selectBoard('s3');assert.match(result.elements.get('target').textContent,/4 MB/);assert.equal(result.portRequests,0);
result.setDialog(true);assert.equal(result.elements.get('board').disabled,true);
await result.controller.selectBoard('touch-s3');assert.equal(result.elements.get('installer').manifest,new URL(releases.s3.manifest,base).href);
result.setDialog(false);assert.equal(result.elements.get('board').disabled,false);
// A slower previous selection, whether successful or failed, cannot replace the selected board.
for(const fail of [false,true]){
 result=await exercise();let releaseGate,held;
 result.control.holdBoard='s3';result.control.rejectHeld=fail;
 result.control.gate=new Promise(resolve=>releaseGate=resolve);const waiting=new Promise(resolve=>held=resolve);result.control.onHeld=held;
 const stale=result.controller.selectBoard('s3');await waiting;
 assert.equal(result.elements.get('connect').disabled,true);assert.equal(result.elements.get('download').hidden,true);
 await result.controller.selectBoard('touch-s3');releaseGate();await stale;
 assert.equal(result.elements.get('installer').manifest,new URL(releases['touch-s3'].manifest,base).href);
 assert.equal(result.elements.get('connect').disabled,false);assert.match(result.elements.get('status').textContent,/Ready for ES3C35P/);
}
for(const board of ['s3','touch-s3']){
 result=await exercise({serial:false,board});assert.equal(result.toolsLoaded,0);assert.equal(result.elements.get('connect').disabled,true);
 assert.match(result.elements.get('status').textContent,/Chrome or Edge/);assert.equal(result.elements.get('download').hidden,false);
 result=await exercise({secure:false,board});assert.equal(result.toolsLoaded,0);assert.match(result.elements.get('status').textContent,/HTTPS/);
 result=await exercise({badHash:true,board});assert.equal(result.toolsLoaded,0);assert.equal(result.elements.get('connect').disabled,true);assert.match(result.elements.get('status').textContent,/integrity/);assert.equal(result.elements.get('download').hidden,true);
 result=await exercise({libraryFail:true,board});assert.equal(result.elements.get('connect').disabled,true);assert.equal(result.elements.get('download').hidden,false);
}
result=await exercise({missing:true});assert.equal(result.elements.get('connect').disabled,true);assert.match(result.elements.get('status').textContent,/404/);
result=await exercise({board:'touch-s3'});assert.equal(result.elements.get('installer').manifest,new URL(releases['touch-s3'].manifest,base).href);
result=await exercise({board:'__proto__'});assert.equal(result.elements.get('connect').disabled,true);assert.match(result.elements.get('status').textContent,/Unsupported board/);
await result.controller.selectBoard('s3');assert.equal(result.elements.get('connect').disabled,false);
console.log('PASS: two-board selection, manifest/flash limits, protected storage, stale-load races, dialog lock, downloads, integrity and no automatic USB access');
