#pragma once
#include <Arduino.h>
const char PAGE[] PROGMEM = R"WEBPAGE(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Input Studio</title>
<style>
:root{font:15px system-ui;color:#e6edf5;background:#10151e}*{box-sizing:border-box}body{margin:0}header,main{max-width:1180px;margin:auto;padding:24px}header{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid #344052}h1{margin:4px 0;font-size:32px}h2{font-size:19px}small,.muted{color:#99a9be}.badge{color:#64e5bb}main{display:grid;grid-template-columns:1.3fr 1fr;gap:24px}section{background:#192230;border:1px solid #344052;border-radius:14px;padding:20px;margin-bottom:18px}button,input,select,textarea{font:inherit;color:inherit;background:#101924;border:1px solid #43536a;border-radius:7px;padding:10px}button{cursor:pointer}button:hover{border-color:#64e5bb}button.primary{background:#64e5bb;color:#10151e;font-weight:700}label{display:block;color:#aebcd0;margin:10px 0}label input:not([type=checkbox]),label select{display:block;width:100%;margin-top:5px}.row{display:flex;gap:10px;flex-wrap:wrap}.row label{flex:1;min-width:90px}.mapping{border-top:1px solid #344052;padding-top:12px;margin-top:20px}.mapping h3{margin:0}.toolbar{display:flex;gap:8px;flex-wrap:wrap}pre{white-space:pre-wrap;overflow-wrap:anywhere;font:13px ui-monospace;max-height:300px;overflow:auto}#notice{min-height:24px;color:#ffce82}textarea{width:100%;height:160px}.sim{display:flex;align-items:center;justify-content:space-between;padding:14px 0;border-bottom:1px solid #344052}.sim button{min-width:64px}a{color:#64e5bb}@media(max-width:800px){main{display:block}header{align-items:flex-start;gap:12px}}
</style>
<header><div><small>ESP32-S3 / CONFIGURABLE CONTROLLER</small><h1>Input Studio</h1><span class="muted">Wire an input. Give it a voice.</span></div><span class="badge" id="connection">Local preview</span></header>
<main><div><section><h2>Pin assignments</h2><p class="muted">Use GPIO numbers printed on the board. Encoder A/B are a paired input.</p><label><input id="strap" type="checkbox"> Allow GPIO3 — I have checked boot levels and board wiring</label><p class="muted">Conservative S3 profile: GPIO1–13. GPIO3 is a strapping pin. USB GPIO19/20 and flash pins are reserved; verify your exact board.</p><label>Host keyboard layout<select id="layout"><option value="us">US QWERTY</option><option value="dvorak">US Dvorak</option></select></label><div id="mappings"></div><div class="toolbar"><button id="add">+ Add input</button><button class="primary" id="save">Save configuration</button></div><p id="notice" role="status"></p></section><section><h2>Configuration file</h2><div class="toolbar"><button id="export">Export JSON</button><label>Import JSON <input id="import" type="file" accept=".json,application/json"></label></div><details><summary>Serial command for this configuration</summary><textarea id="command" readonly></textarea></details></section></div>
<div><section><h2>Control simulator</h2><p class="muted" id="simnote">Preview actions locally. No hardware output.</p><label><input type="checkbox" id="live"> Send simulated events to device outputs</label><div id="simulator"></div></section><section><h2>Event monitor</h2><small>Newest events at the top · physical and simulated inputs</small><pre id="log" aria-live="polite">Ready.</pre><button id="clear">Clear</button></section><section><h2>Message actions</h2><p><code>Hello</code> sends a serial line.<br><code>type:Hello\n</code> types text and Enter.<br><code>ascii:CTRL+a, ENTER</code> sends key combinations.<br>Empty messages produce no output.</p><p class="muted">Select the keyboard layout active on your computer. Live simulation types into the focused application.</p><p class="muted">Connect button/encoder common to GND with pull-up enabled. External inputs must use 3.3 V logic.</p></section></div></main>
<script>
const $=id=>document.getElementById(id);
const pins=Array.from({length:13},(_,i)=>i+1);
let config={version:1,allowStrapping:false,inputs:[{id:'button1',type:'button',pin:1,pullup:true,activeLow:true,debounce:20,press:'Message One',release:''},{id:'rotaryA',type:'encoder',pin:6,pinB:8,pullup:true,debounce:0,steps:4,cw:'+',ccw:'-'}]}, online=false,seq=0,lines=[];
function log(s){lines.unshift(new Date().toLocaleTimeString()+'  '+s);lines=lines.slice(0,100);$('log').textContent=lines.join('\n')}
function notice(s){$('notice').textContent=s}
function validate(c){
 if(!["us","dvorak"].includes(c.keyboardLayout||"us"))throw Error("Unsupported keyboard layout");
 if(c.version!==1||!Array.isArray(c.inputs)||c.inputs.length>12)throw Error('Expected version 1 and at most 12 inputs');
 const used=new Set(),ids=new Set();
 for(const i of c.inputs){
  if(!/^[\w-]{1,24}$/.test(i.id)||ids.has(i.id))throw Error('Each input needs a unique ID (letters, digits, _ or -)');ids.add(i.id);
  if(!['button','switch','encoder'].includes(i.type))throw Error('Unknown input type');
  for(const p of i.type==='encoder'?[i.pin,i.pinB]:[i.pin]){if(!pins.includes(p)||used.has(p))throw Error('Pins must be available and unique');if([3].includes(p)&&!c.allowStrapping)throw Error('Boot pin acknowledgement required');used.add(p)}
  if(!Number.isInteger(i.debounce)||i.debounce<0||i.debounce>1000)throw Error('Debounce must be 0–1000 ms');
  if(i.type==='encoder'&&![1,2,4].includes(i.steps))throw Error('Steps must be 1, 2 or 4');
  for(const k of ['press','release','cw','ccw'])if(i[k]!==undefined&&(typeof i[k]!=='string'||new TextEncoder().encode(i[k]).length>128||/[\r\n]/.test(i[k])))throw Error('Messages must be a single line, at most 128 bytes');
 }
}
function field(parent,label,key,item,kind='text',options){
 const l=document.createElement('label');l.textContent=label;const e=document.createElement(options?'select':'input');
 if(options)for(const v of options){const o=document.createElement('option');o.value=v;o.textContent=v;e.append(o)}else e.type=kind;
 if(kind==='checkbox')e.checked=item[key]??true;else e.value=item[key]??'';
 e.onchange=()=>{item[key]=kind==='checkbox'?e.checked:(kind==='number'||key==='pin'||key==='pinB'||key==='steps'?Number(e.value):e.value);if(key==='type'){if(item.type==='encoder'){item.pinB??=8;item.steps??=4;item.cw??='+';item.ccw??='-'}render()}else simulators();command()};l.append(e);parent.append(l);
}
function command(){$('command').value='config:'+JSON.stringify(config)}
function render(){
 $('layout').value=config.keyboardLayout||'us';$('strap').checked=config.allowStrapping;const root=$('mappings');root.replaceChildren();
 config.inputs.forEach((i,index)=>{const box=document.createElement('div');box.className='mapping';root.append(box);
 const row=document.createElement('div');row.className='row';box.append(row);field(row,'ID','id',i);field(row,'Type','type',i,'text',['button','switch','encoder']);
 const r=document.createElement('div');r.className='row';box.append(r);field(r,i.type==='encoder'?'GPIO A':'GPIO','pin',i,'number',pins);if(i.type==='encoder'){field(r,'GPIO B','pinB',i,'number',pins);field(r,'Transitions / detent','steps',i,'number',[1,2,4])}else field(r,'Debounce (ms)','debounce',i,'number');
 field(box,'Internal pull-up','pullup',i,'checkbox');if(i.type!=='encoder')field(box,'Active low (GND = pressed)','activeLow',i,'checkbox');
 for(const k of i.type==='encoder'?['ccw','cw']:['press','release'])field(box,k.toUpperCase()+' message',''+k,i);
 const remove=document.createElement('button');remove.textContent='Remove input';remove.onclick=()=>{config.inputs.splice(index,1);render()};box.append(remove);
 });simulators();command();
}
async function api(path,body){const r=await fetch(path,{method:body?'POST':'GET',headers:body?{'Content-Type':'application/json'}:{},body:body?JSON.stringify(body):undefined});const d=await r.json();if(!r.ok)throw Error(d.error||'Request failed');return d}
async function simulate(i,action){try{validate(config);if($('live').checked){if(!online)throw Error('Device not connected');await api('/api/simulate',{id:i.id,action})}else log('PREVIEW '+i.id+' '+action+' → '+JSON.stringify(i[action]||''))}catch(e){notice(e.message)}}
function simulators(){const root=$('simulator');root.replaceChildren();for(const i of config.inputs){const row=document.createElement('div');row.className='sim';const name=document.createElement('span');name.textContent=i.id;row.append(name);const buttons=document.createElement('div');buttons.className='toolbar';row.append(buttons);for(const a of i.type==='encoder'?['ccw','cw']:['press','release']){const b=document.createElement('button');b.textContent=({ccw:'↶ CCW',cw:'↷ CW',press:'Press',release:'Release'})[a];b.onclick=()=>simulate(i,a);buttons.append(b)}root.append(row)}}
$('layout').onchange=()=>{config.keyboardLayout=$('layout').value;command()};
$('strap').onchange=()=>{config.allowStrapping=$('strap').checked;command()};
$('add').onclick=()=>{if(config.inputs.length>=12)return notice('Maximum 12 inputs');const occupied=config.inputs.flatMap(i=>i.type==='encoder'?[i.pin,i.pinB]:[i.pin]);const p=pins.find(p=>!occupied.includes(p)&&![3].includes(p));if(p===undefined)return notice('No unused non-boot pins');let n=1;while(config.inputs.some(i=>i.id==='input'+n))n++;config.inputs.push({id:'input'+n,type:'button',pin:p,pullup:true,activeLow:true,debounce:20,press:'Message',release:''});render()};
$('save').onclick=async()=>{try{validate(config);if(online){await api('/api/config',config);notice('Saved to device flash.')}else{localStorage.setItem('inputstudio',JSON.stringify(config));notice('Saved in this browser preview. Export JSON to transfer to hardware.')}}catch(e){notice(e.message)}};
$('live').onchange=()=>{$('simnote').textContent=$('live').checked?'Uses the device’s SAVED configuration. Actions emit real serial or keyboard output.':'Preview uses the editor configuration. No hardware output.'};
$('export').onclick=()=>{try{validate(config);const u=URL.createObjectURL(new Blob([JSON.stringify(config,null,2)],{type:'application/json'}));const a=document.createElement('a');a.href=u;a.download='input-studio.json';a.click();URL.revokeObjectURL(u)}catch(e){notice(e.message)}};
$('import').onchange=async e=>{try{const c=JSON.parse(await e.target.files[0].text());validate(c);config=c;render();notice('Imported into editor. Save to apply.')}catch(e){notice(e.message)}};
$('clear').onclick=()=>{lines=[];$('log').textContent=''};
async function poll(){try{const d=await api('/api/events?after='+seq);if(d.sequence<seq)seq=0;for(const e of d.events)log(e.source+' '+e.id+' '+e.action+' → '+JSON.stringify(e.message));seq=d.sequence;$('connection').textContent=d.paused?'Device paused':'Device connected'}catch(e){$('connection').textContent='Connection lost'}setTimeout(poll,600)}
(async()=>{if(location.protocol==='file:'){try{const c=JSON.parse(localStorage.getItem('inputstudio'));if(c){validate(c);config=c}}catch{}}else{try{config=await api('/api/config');online=true;$('connection').textContent='Device connected';poll()}catch{notice('No device API. Running local preview.')}}render()})();
</script></html>
)WEBPAGE";
