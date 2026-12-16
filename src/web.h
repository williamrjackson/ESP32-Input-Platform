#pragma once
#include <Arduino.h>
const char PAGE[] PROGMEM = R"WEBPAGE(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Input Studio</title>
<style>
:root{font:15px system-ui;color:#e6edf5;background:#10151e}*{box-sizing:border-box}body{margin:0}header,main{max-width:1180px;margin:auto;padding:24px}header{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid #344052}h1{margin:4px 0;font-size:32px}h2{font-size:19px}small,.muted{color:#99a9be}.badge{color:#64e5bb}main{display:grid;grid-template-columns:1.3fr 1fr;gap:24px}section{background:#192230;border:1px solid #344052;border-radius:14px;padding:20px;margin-bottom:18px}button,input,select,textarea{font:inherit;color:inherit;background:#101924;border:1px solid #43536a;border-radius:7px;padding:10px}button{cursor:pointer}button:hover{border-color:#64e5bb}button.primary{background:#64e5bb;color:#10151e;font-weight:700}label{display:block;color:#aebcd0;margin:10px 0}label input:not([type=checkbox]),label select{display:block;width:100%;margin-top:5px}.row{display:flex;gap:10px;flex-wrap:wrap}.row label{flex:1;min-width:90px}.mapping{border-top:1px solid #344052;padding-top:12px;margin-top:20px}.mapping h3{margin:0}.toolbar{display:flex;gap:8px;flex-wrap:wrap}pre{white-space:pre-wrap;overflow-wrap:anywhere;font:13px ui-monospace;max-height:300px;overflow:auto}#notice{min-height:24px;color:#ffce82}textarea{width:100%;height:160px}.sim{display:flex;align-items:center;justify-content:space-between;padding:14px 0;border-bottom:1px solid #344052}.sim button{min-width:64px}a{color:#64e5bb}@media(max-width:800px){main{display:block}header{align-items:flex-start;gap:12px}}
fieldset{border:0;padding:0;margin:0;min-width:0}fieldset:disabled input,fieldset:disabled select{opacity:.75}#edit-mode{margin-bottom:12px}#edit-hint{margin-top:0}#command{max-height:160px;overflow:auto;user-select:text}
</style>
<header><div><small>ESP32-S3 / CONFIGURABLE CONTROLLER</small><h1 id="configuration-title">Input Studio</h1><span class="muted">Wire an input. Give it a voice.</span></div><span class="badge" id="connection">Local preview</span></header>
<main><div><button id="edit-mode" type="button" aria-controls="config-fields expansion-fields" aria-pressed="false">Edit configuration</button><p id="edit-hint" class="muted" role="status">View mode — fields are locked for comfortable scrolling. Tap Edit configuration to make changes.</p><fieldset id="config-fields" aria-label="Configuration editor" disabled><section><h2>Pin assignments</h2><p class="muted">Use GPIO numbers printed on the board. Encoder A/B are a paired input.</p><label><input id="strap" type="checkbox"> Allow strapping pins — I have checked boot levels and board wiring</label><p class="muted" id="board-profile">Conservative S3 profile: GPIO1–13. GPIO3 is a strapping pin. USB GPIO19/20 and flash pins are reserved; verify your exact board.</p><label>Configuration name<input id="config-name" type="text" maxlength="64" placeholder="Input Studio"></label><label>Serial protocol<select id="serial-protocol"><option value="events">Event messages (default)</option><option value="bitmask16">16-button / 16-output state strings</option></select></label><p class="muted">16-channel mode uses input/output array order, reports all held buttons every 20 ms, and accepts 16 binary digits for LEDs. Requires exactly 16 buttons/switches and 16 digital outputs; per-input messages are ignored.</p><label>Host keyboard layout<select id="layout"><option value="us">US QWERTY</option><option value="dvorak">US Dvorak</option></select></label><div id="mappings"></div><button id="add">+ Add input</button><h2>Outputs</h2><p class="muted">Digital outputs, native PWM, or servo signals. Digital/PWM start off; servo pulses start disabled. Use a suitable external driver and power supply for the connected device.</p><div id="lights"></div><button id="add-light">+ Add output</button><div class="toolbar"><button class="primary" id="save">Save configuration</button></div><p id="notice" role="status"></p></section></fieldset><section><h2>Configuration file</h2><div class="toolbar"><button id="export">Export JSON</button><label>Import JSON <input id="import" type="file" accept=".json,application/json"></label></div><details><summary>Serial command for this configuration</summary><pre id="command" aria-label="Serial configuration command"></pre></details></section></div>
<div><section><h2>Control simulator</h2><p class="muted" id="simnote">Preview actions locally. No hardware output.</p><label><input type="checkbox" id="live"> Send simulated events to device outputs</label><div id="simulator"></div></section><section><h2>Event monitor</h2><small>Newest events at the top · physical and simulated inputs</small><pre id="log" aria-live="polite">Ready.</pre><button id="clear">Clear</button></section><section><h2>Message actions</h2><p><code>Hello</code> sends a serial line.<br><code>type:Hello\n</code> types text and Enter.<br><code>ascii:CTRL+a, ENTER</code> sends key combinations.<br>Empty messages produce no output.</p><p class="muted">Select the keyboard layout active on your computer. Live simulation types into the focused application.</p><p class="muted">Connect button/encoder common to GND with pull-up enabled. External inputs must use 3.3 V logic.</p></section></div><section id="expansion-settings" style="grid-column:1 / -1"><details><summary>Supplemental expansion boards (MCP23017)</summary><p class="muted">Optional: up to eight boards, 14 button/switch inputs each. GPA7 and GPB7 are output-only and unavailable for input assignments.</p><fieldset id="expansion-fields" aria-label="Supplemental expansion settings" disabled><label><input id="mcp-enabled" type="checkbox"> Enable MCP23017 expansion</label><div class="row"><label>SDA GPIO<select id="mcp-sda"></select></label><label>SCL GPIO<select id="mcp-scl"></select></label></div><div id="mcp-boards"></div><p class="muted">All boards share SDA/SCL, 3.3 V and GND. Set each board's address jumpers to match its address below. SDA/SCL cannot also be input or light pins. All 16 expander pins support light outputs.</p><button id="save-expansion" class="primary">Save configuration</button></fieldset><pre id="mcp-status" role="status">Hardware status available when connected to the device.</pre></details></section></main>
<script>
const $=id=>document.getElementById(id);
let pins=Array.from({length:13},(_,i)=>i+1);
const defaultProfile={id:'s3',pins:[...pins],bootPins:[3],builtinRgbPin:48,sharedI2c:false};
const touchBoardProfile={id:'touch-s3',pins:[0,43,44,45,46],bootPins:[0,45,46],builtinRgbPin:40,sharedI2c:true};
let selectorStates=[],previewSelector={},selectorReadouts=[];
let boardProfile=defaultProfile,rgbStates=[],rgbDrafts={},previewRgb={};
function rgbItem(i){return ['ws2812','builtinRgb'].includes(i.source)}
function configProfile(c){return online?boardProfile:c.ioProfile==='touch-s3'?touchBoardProfile:boardProfile}
function applyProfile(profile){
 boardProfile=profile;pins=[...profile.pins];
 for(const id of ['mcp-sda','mcp-scl']){const root=$(id);root.replaceChildren();for(const pin of profile.sharedI2c?[id==='mcp-sda'?38:39]:pins){const o=document.createElement('option');o.value=pin;o.textContent='GPIO'+pin;root.append(o)}}
 $('board-profile').textContent=profile.sharedI2c?'Touchscreen hardware: GPIO43/44 (UART connector), GPIO45/46 (expansion), GPIO0 (BOOT button). Display, touch, USB, flash, audio and SD pins are reserved. Expansion shares SDA38/SCL39.':'Super Mini: GPIO1–13. GPIO3 needs boot-pin acknowledgement. USB and flash pins are reserved.';
}

const mcpPins=Array.from({length:16},(_,i)=>i).filter(i=>i!==7&&i!==15).map(i=>({value:i,label:'GP'+(i<8?'A':'B')+(i%8)}));
const lightPins=Array.from({length:16},(_,i)=>({value:i,label:'GP'+(i<8?'A':'B')+(i%8)}));
const MAX_INPUTS=123;
let backlightReadouts=[];
let lightStates=[],previewLights={},pwmStates=[],pwmDrafts={},previewPwm={},lightReadouts=[],servoStates=[],servoDrafts={},previewServo={};
function normalizeConfig(c){
 if(c.outputs!==undefined){if(c.lights!==undefined)throw Error('Use outputs or legacy lights, not both');c.lights=c.outputs;delete c.outputs;}
 const m=c.mcp23017;
 if(m&&!Array.isArray(m)&&m.boards===undefined&&Number.isInteger(m.address)){
  const address=m.address;m.boards=[{address,enabled:true}];delete m.address;
  for(const i of c.inputs||[])if(i.source==='mcp23017'&&i.address===undefined)i.address=address;
 }
 return c;
}
function enabledBoards(){return config.mcp23017?.enabled?(config.mcp23017.boards||[]).filter(b=>b.enabled):[]}
function addressLabel(a){return '0x'+Number(a).toString(16)}
let config={version:1,allowStrapping:false,inputs:[{id:'button1',type:'button',pin:1,pullup:true,activeLow:true,debounce:20,press:'Message One',release:''},{id:'rotaryA',type:'encoder',pin:6,pinB:8,pullup:true,debounce:0,steps:4,cw:'+',ccw:'-'}]}, online=false,seq=0,lines=[];
function log(s){lines.unshift(new Date().toLocaleTimeString()+'  '+s);lines=lines.slice(0,100);$('log').textContent=lines.join('\n')}
function notice(s){$('notice').textContent=s}
function setEditing(enabled){
 const fields=[$('config-fields'),$('expansion-fields')],active=document.activeElement;
 if(!enabled&&active&&fields.some(f=>f.contains(active)))active.blur();
 for(const f of fields)f.disabled=!enabled;
 $('edit-mode').textContent=enabled?'Done editing':'Edit configuration';
 $('edit-mode').setAttribute('aria-pressed',String(enabled));
 $('edit-hint').textContent=enabled?'Editing enabled. Tap a field to edit; Done editing locks fields for scrolling.':'View mode — fields are locked for comfortable scrolling. Tap Edit configuration to make changes.';
}
$('edit-mode').onclick=()=>setEditing($('config-fields').disabled);
window.addEventListener('pageshow',()=>setEditing(false));
function validate(c){
 normalizeConfig(c);
 if(c.name!=null&&(typeof c.name!=='string'||new TextEncoder().encode(c.name).length>64||/[\x00-\x1f\x7f]/.test(c.name)))throw Error('Configuration name must be a single line, at most 64 UTF-8 bytes');
 if(new TextEncoder().encode(JSON.stringify(c)).length>48000)throw Error('Configuration exceeds 48000 bytes');
 if(c.serialProtocol!=null&&!['events','bitmask16'].includes(c.serialProtocol))throw Error('Unsupported serial protocol');
 if(c.serialProtocol==='bitmask16'){
  if(c.inputs.length!==16||!Array.isArray(c.lights)||c.lights.length!==16)throw Error('16-channel mode requires exactly 16 inputs and 16 digital outputs');
  if(c.inputs.some(i=>!['button','switch'].includes(i.type))||c.lights.some(i=>rgbItem(i)||(i.mode??'onoff')!=='onoff'))throw Error('16-channel mode requires buttons/switches and digital outputs');
 }
 for(const i of c.inputs)if(i.touchLatch!=null&&(typeof i.touchLatch!=='boolean'||i.type!=='button'))throw Error('Tap to hold requires a button and boolean value');
 if(!["us","dvorak"].includes(c.keyboardLayout||"us"))throw Error("Unsupported keyboard layout");
 if(c.version!==1||!Array.isArray(c.inputs)||c.inputs.length>MAX_INPUTS)throw Error('Expected version 1 and at most 123 inputs');
 const profile=configProfile(c),allowed=profile.pins;
 const used=new Set(),usedMcp=new Set(),ids=new Set(),boardAddresses=new Set(),activeBoards=new Set();
 if(c.mcp23017!==undefined && (!c.mcp23017 || typeof c.mcp23017!=='object' || Array.isArray(c.mcp23017) || typeof c.mcp23017.enabled!=='boolean'))throw Error('Invalid MCP23017 settings');
 const m=c.mcp23017||{enabled:false};
 if(m.address!==undefined)throw Error('Use boards instead of a single address');
 if(m.boards!==undefined&&!Array.isArray(m.boards))throw Error('MCP23017 boards must be an array');
 if((m.boards||[]).length>8)throw Error('Maximum eight MCP23017 boards');
 for(const b of m.boards||[]){
  if(!b||!Number.isInteger(b.address)||b.address<32||b.address>39||typeof b.enabled!=='boolean')throw Error('Invalid MCP23017 board/address');
  if(boardAddresses.has(b.address))throw Error('Duplicate board address');boardAddresses.add(b.address);
  if(m.enabled&&b.enabled)activeBoards.add(b.address);
 }
 if(m.enabled){
  if(profile.sharedI2c&&(m.sda!==38||m.scl!==39))throw Error('Touchscreen expansion must share SDA38/SCL39');
  for(const p of [m.sda,m.scl]){if(!(profile.sharedI2c?[38,39]:allowed).includes(p)||used.has(p))throw Error('SDA/SCL must be distinct available GPIO pins');if(profile.bootPins.includes(p)&&!c.allowStrapping)throw Error('Boot pin acknowledgement required');used.add(p)}
 }
 for(const i of c.inputs){
  if(!/^[\w-]{1,24}$/.test(i.id)||ids.has(i.id))throw Error('Each input needs a unique ID (letters, digits, _ or -)');ids.add(i.id);
  if(!['button','switch','encoder','selector'].includes(i.type))throw Error('Unknown input type');
  const source=i.source??'gpio';
  if(!['gpio','mcp23017','virtual'].includes(source))throw Error('Unknown input source');
  if(i.type==='selector'){
   if(!Array.isArray(i.positions)||i.positions.length<2||i.positions.length>16)throw Error('Selector requires 2–16 positions');let fallback=0,contacts=0;
   for(const position of i.positions){
    if(!position||typeof position.label!=='string'||!position.label.length||new TextEncoder().encode(position.label).length>24||/[\r\n]/.test(position.label))throw Error('Position labels need 1–24 bytes, single line');
    if(position.message!==undefined&&(typeof position.message!=='string'||new TextEncoder().encode(position.message).length>128||/[\r\n]/.test(position.message)))throw Error('Position messages: max 128 bytes, single line');
    if(source==='virtual')continue;
    if(position.pin===null||position.pin===undefined){fallback++;continue;}
    const pin=position.pin;contacts++;
    if(source==='mcp23017'){
     if(!m.enabled||!activeBoards.has(i.address)||!mcpPins.some(p=>p.value===pin))throw Error('Selector needs enabled MCP23017 and valid input pins');
     const key=i.address+':'+pin;if(usedMcp.has(key))throw Error('Selector pin already assigned');usedMcp.add(key);
    }else {if(!allowed.includes(pin)||used.has(pin))throw Error('Selector GPIO unavailable or assigned');if(profile.bootPins.includes(pin)&&!c.allowStrapping)throw Error('Boot pin acknowledgement required');used.add(pin);}
   }
   if(source!=='virtual'&&(fallback>1||!contacts))throw Error('Selector needs wired contacts and at most one unwired position');
  }else {
  if(source==='mcp23017'){
   if(!m.enabled||i.type==='encoder')throw Error('Enable MCP23017 for button/switch mappings; encoders require ESP32 GPIO');
   if(!Number.isInteger(i.address)||!activeBoards.has(i.address))throw Error('Select an enabled MCP23017 board for each input');
   if(!Number.isInteger(i.pin)||i.pin<0||i.pin>15||i.pin===7||i.pin===15)throw Error('Use GPA0–GPA6 or GPB0–GPB6; GPA7/GPB7 are output-only');
   const key=i.address+':'+i.pin;if(usedMcp.has(key))throw Error('MCP23017 pin already assigned on this board');usedMcp.add(key);
  }else if(source!=='virtual')for(const p of i.type==='encoder'?[i.pin,i.pinB]:[i.pin]){if(!allowed.includes(p)||used.has(p))throw Error('GPIO pin is unavailable, duplicated or reserved for I²C');if(profile.bootPins.includes(p)&&!c.allowStrapping)throw Error('Boot pin acknowledgement required');used.add(p)}
  }
  if(!Number.isInteger(i.debounce)||i.debounce<0||i.debounce>1000)throw Error('Debounce must be 0–1000 ms');
  if(i.type==='encoder'&&![1,2,4].includes(i.steps))throw Error('Steps must be 1, 2 or 4');
  for(const k of ['press','release','cw','ccw'])if(i[k]!==undefined&&(typeof i[k]!=='string'||new TextEncoder().encode(i[k]).length>128||/[\r\n]/.test(i[k])))throw Error('Messages must be a single line, at most 128 bytes');
 }
 validateLights(c,used,usedMcp,activeBoards,profile);
}
function validateLights(c,used,usedMcp,activeBoards,profile){
 const allowed=profile.pins;let strips=0,pixels=0;
 if(c.lights!==undefined&&(!Array.isArray(c.lights)||c.lights.length>139))throw Error('Expected at most 139 outputs');
 const ids=new Set();let pwmCount=0;const frequencyCounts=new Map();
 for(const i of c.lights||[]){
  if(!i||!/^[\w-]{1,24}$/.test(i.id)||ids.has(i.id))throw Error('Each output needs a unique ID');ids.add(i.id);
  if(i.buttonId!=null){
   if(typeof i.buttonId!=='string')throw Error('Backlight association must be a button ID');
   if(i.buttonId){
    if(rgbItem(i)||(i.mode??'onoff')!=='onoff')throw Error('Button backlights require digital outputs');
    if(!c.inputs.some(b=>b.id===i.buttonId&&b.type==='button'))throw Error('Backlight references a missing button');
    if((c.lights||[]).filter(o=>o.buttonId===i.buttonId).length>1)throw Error('A button can have only one backlight');
   }
  }
  if(rgbItem(i)){
   const builtin=i.source==='builtinRgb',pin=builtin?profile.builtinRgbPin:i.pin,count=builtin?1:(i.count??1);
   if(++strips>8||!Number.isInteger(count)||count<1||count>512||(pixels+=count)>1024)throw Error('WS2812 limits: eight strips, 512 pixels each, 1024 total');
   if((!builtin&&!allowed.includes(pin))||used.has(pin))throw Error('WS2812 data pin unavailable or assigned');
   if(builtin&&((i.pin!==undefined&&i.pin!==pin)||(i.count!==undefined&&i.count!==1)))throw Error('Built-in RGB has a fixed pin and one pixel');
   if(i.color!==undefined&&!/^#[0-9a-f]{6}$/i.test(i.color))throw Error('Color must be #RRGGBB');
   if(i.brightness!==undefined&&(!Number.isInteger(i.brightness)||i.brightness<0||i.brightness>100))throw Error('RGB brightness must be 0–100');
   if((i.mode!==undefined&&i.mode!=='rgb')||i.activeLow===true)throw Error('WS2812 requires rgb mode and active-high data');
   if(profile.bootPins.includes(pin)&&!c.allowStrapping)throw Error('Boot pin acknowledgement required');used.add(pin);continue;
  }
  if(!['onoff','pwm','servo'].includes(i.mode??'onoff'))throw Error('Unknown output mode');
  if(i.mode==='pwm'||i.mode==='servo'){
   if(!['gpio','virtual'].includes(i.source??'gpio')||++pwmCount>8)throw Error('PWM/servo support at most eight native outputs');
   const hz=i.mode==='servo'?50:(i.frequency??1000);
   if(!Number.isInteger(hz)||hz<50||hz>40000)throw Error('PWM frequency must be an integer 50–40000 Hz');
   frequencyCounts.set(hz,(frequencyCounts.get(hz)||0)+1);
   if([...frequencyCounts.values()].reduce((sum,n)=>sum+Math.ceil(n/2),0)>4)throw Error('PWM/servo combination exceeds four paired timers');
   if(i.mode==='servo'){
    if(i.frequency!==undefined&&i.frequency!==50)throw Error('Servo frequency is fixed at 50 Hz');
    if(i.activeLow===true)throw Error('Servo signals must be active high');
    const min=i.minUs??1000,max=i.maxUs??2000;
    if(!Number.isInteger(min)||!Number.isInteger(max)||min<500||max>2500||min>=max)throw Error('Servo pulse limits require 500 ≤ minUs < maxUs ≤ 2500');
   }
  }
  if(i.activeLow!==undefined&&typeof i.activeLow!=='boolean')throw Error('Output activeLow must be boolean');
  if(i.source==='virtual')continue;
  if((i.source??'gpio')==='gpio'){
   if(!allowed.includes(i.pin)||used.has(i.pin))throw Error('Output GPIO unavailable or already assigned');
   if(profile.bootPins.includes(i.pin)&&!c.allowStrapping)throw Error('Boot pin acknowledgement required');used.add(i.pin);
  }else if(i.source==='mcp23017'){
   if(!activeBoards.has(i.address)||!Number.isInteger(i.pin)||i.pin<0||i.pin>15)throw Error('Select an enabled board and GPA0–GPB7 for each output');
   const key=i.address+':'+i.pin;if(usedMcp.has(key))throw Error('Output pin already assigned');usedMcp.add(key);
  }else throw Error('Unknown output source');
 }
}
function field(parent,label,key,item,kind='text',options,defaultChecked=true){
 const l=document.createElement('label');l.textContent=label;const e=document.createElement(options?'select':'input');
 if(options)for(const v of options){const o=document.createElement('option');o.value=v.value??v;o.textContent=v.label??v;e.append(o)}else e.type=kind;
 if(kind==='checkbox')e.checked=item[key]??defaultChecked;else if(key==='pin'&&item[key]===null)e.value='none';else e.value=item[key]??(key==='source'?'gpio':key==='mode'?'onoff':'');
 e.onchange=()=>{item[key]=key==='pin'&&e.value==='none'?null:kind==='checkbox'?e.checked:(kind==='number'||key==='pin'||key==='pinB'||key==='steps'?Number(e.value):e.value);if(key==='type'||key==='source'||key==='mode'){if(key==='type'&&item.type!=='button')delete item.touchLatch;if(item.type==='selector'){const choices=pins.filter(p=>!boardProfile.bootPins.includes(p));item.positions??=[{label:'Left',pin:choices[0],message:'LEFT'},{label:'Center',pin:null,message:'CENTER'},{label:'Right',pin:choices[1],message:'RIGHT'}];if(key==='source'){const contacts=item.source==='mcp23017'?mcpPins.map(p=>p.value):choices;let n=0;for(const position of item.positions)if(position.pin!==null)position.pin=contacts[n++];}}if(key==='mode'&&item.mode==='servo'){item.activeLow=false;delete item.frequency;}if(key==='source'){item.pin=item.source==='mcp23017'?0:pins[0];if(rgbItem(item)){item.mode='rgb';item.count=item.source==='builtinRgb'?1:30;item.color??='#64e5bb';item.brightness??=25;delete item.activeLow;if(item.source==='builtinRgb')delete item.pin;}else if(item.mode==='rgb')item.mode='onoff';if(item.source==='mcp23017'){item.address=enabledBoards()[0]?.address??32;if(item.mode==='pwm'||item.mode==='servo')item.mode='onoff';}}if((key==='mode'||key==='source')&&(rgbItem(item)||(item.mode??'onoff')!=='onoff'))delete item.buttonId;if(item.type==='encoder'){if(item.source==='mcp23017'){item.source='gpio';item.pin=pins[0]}item.pinB??=8;item.steps??=4;item.cw??='+';item.ccw??='-'}render()}else simulators();command()};l.append(e);parent.append(l);
}
function updateConfigurationTitle(){const name=config.name||'Input Studio';$('configuration-title').textContent=name;document.title=name;}
$('config-name').oninput=()=>{config.name=$('config-name').value;updateConfigurationTitle();command()};
function command(){$('command').textContent='config:'+JSON.stringify(config)}
function render(){
 normalizeConfig(config);$('config-name').value=config.name||'';updateConfigurationTitle();if(!online&&config.ioProfile==='touch-s3')applyProfile(touchBoardProfile);
 const m=config.mcp23017||{enabled:false,sda:boardProfile.sharedI2c?38:2,scl:boardProfile.sharedI2c?39:4,boards:[]};$('mcp-enabled').checked=m.enabled;$('mcp-sda').value=m.sda??2;$('mcp-scl').value=m.scl??4;
 for(let a=32;a<=39;a++)$('mcp-board-'+a).checked=!!m.boards?.some(b=>b.address===a&&b.enabled);
 $('serial-protocol').value=config.serialProtocol||'events';$('layout').value=config.keyboardLayout||'us';$('strap').checked=config.allowStrapping;const root=$('mappings');root.replaceChildren();
 config.inputs.forEach((i,index)=>{const box=document.createElement('div');box.className='mapping';root.append(box);
 const row=document.createElement('div');row.className='row';box.append(row);field(row,'ID','id',i);field(row,'Type','type',i,'text',['button','switch','encoder','selector']);field(row,'Pin source','source',i,'text',[{value:'gpio',label:'ESP32 GPIO'},{value:'virtual',label:'Virtual / screen only'},...(i.type==='encoder'?[]:[{value:'mcp23017',label:'MCP23017'}])]);
 if(i.source==='mcp23017'){
  const choices=enabledBoards().map(b=>({value:b.address,label:addressLabel(b.address)}));
  if(!choices.some(b=>b.value===i.address))choices.push({value:i.address??32,label:addressLabel(i.address??32)+' (disabled)'});
  field(box,'Expansion board','address',i,'number',choices);
 }
 const r=document.createElement('div');r.className='row';box.append(r);if(i.source!=='virtual'&&i.type!=='selector')field(r,i.type==='encoder'?'GPIO A':(i.source==='mcp23017'?'Expander pin':'GPIO'),'pin',i,'number',i.source==='mcp23017'?mcpPins:pins);if(i.type==='encoder'){if(i.source!=='virtual')field(r,'GPIO B','pinB',i,'number',pins);field(r,'Transitions / detent','steps',i,'number',[1,2,4])}else field(r,'Debounce (ms)','debounce',i,'number');
 if(i.type==='button')field(box,'Touchscreen: tap to hold / tap again to release','touchLatch',i,'checkbox',undefined,false);
 field(box,'Internal pull-up','pullup',i,'checkbox');if(i.type!=='encoder')field(box,'Active low (GND = pressed)','activeLow',i,'checkbox');
 if(i.type!=='selector')for(const k of i.type==='encoder'?['ccw','cw']:['press','release'])field(box,k.toUpperCase()+' message',''+k,i);
 if(i.type==='selector'){
  const positions=document.createElement('div');box.append(positions);
  (i.positions||[]).forEach((position,n)=>{
   const row=document.createElement('div');row.className='row';positions.append(row);field(row,'Position '+n+' label','label',position);field(row,'Message','message',position);
   if(i.source!=='virtual')field(row,'Contact pin','pin',position,'number',[{value:'none',label:'Unwired / center-off'},...(i.source==='mcp23017'?mcpPins:pins)]);
   const remove=document.createElement('button');remove.textContent='Remove position';remove.onclick=()=>{i.positions.splice(n,1);render()};row.append(remove);
  });
  const add=document.createElement('button');add.textContent='+ Add position';add.onclick=()=>{if((i.positions||[]).length>=16)return notice('Maximum 16 positions');i.positions??=[];i.positions.push({label:'Position '+i.positions.length,pin:null,message:''});render()};box.append(add);
 }
 const remove=document.createElement('button');remove.textContent='Remove input';remove.onclick=()=>{config.inputs.splice(index,1);render()};box.append(remove);
 });
 const lights=$('lights');lights.replaceChildren();
 (config.lights||[]).forEach((i,index)=>{
  const box=document.createElement('div');box.className='mapping';lights.append(box);
  field(box,'Output ID','id',i);
  if(!rgbItem(i)&&(i.mode??'onoff')==='onoff')field(box,'Button backlight','buttonId',i,'text',[{value:'',label:'None / separate output'},...config.inputs.filter(b=>b.type==='button').map(b=>({value:b.id,label:b.id}))]);
  field(box,'Pin source','source',i,'text',[{value:'gpio',label:'ESP32 GPIO'},{value:'mcp23017',label:'MCP23017'},{value:'virtual',label:'Virtual / screen only'},{value:'ws2812',label:'WS2812 strip'},{value:'builtinRgb',label:'Built-in RGB LED'}]);
  if(i.source==='mcp23017'){
   const choices=enabledBoards().map(b=>({value:b.address,label:addressLabel(b.address)}));
   if(!choices.some(b=>b.value===i.address))choices.push({value:i.address??32,label:addressLabel(i.address??32)+' (disabled)'});
   field(box,'Expansion board','address',i,'number',choices);
  }
  if(!['virtual','builtinRgb'].includes(i.source))field(box,'Output pin','pin',i,'number',i.source==='mcp23017'?lightPins:pins);
  if(!rgbItem(i)&&i.mode!=='servo')field(box,'Active low (LOW = on)','activeLow',i,'checkbox',undefined,false);
  if(!rgbItem(i)&&i.source!=='mcp23017')field(box,'Output mode','mode',i,'text',[{value:'onoff',label:'Digital (on / off)'},{value:'pwm',label:'PWM (0–100%)'},{value:'servo',label:'Servo (0–180°)'}]);
  if(rgbItem(i)){if(i.source==='ws2812')field(box,'Number of pixels','count',i,'number');field(box,'Default color','color',i,'color');field(box,'On brightness (%)','brightness',i,'number');}
  if(i.mode==='pwm'){i.frequency??=1000;field(box,'PWM frequency (Hz)','frequency',i,'number');}
  if(i.mode==='servo'){i.minUs??=1000;i.maxUs??=2000;field(box,'Pulse at 0° (µs)','minUs',i,'number');field(box,'Pulse at 180° (µs)','maxUs',i,'number');}
  const remove=document.createElement('button');remove.textContent='Remove output';remove.onclick=()=>{config.lights.splice(index,1);render()};box.append(remove);
 });simulators();command();
}
async function api(path,body){const r=await fetch(path,{method:body?'POST':'GET',headers:body?{'Content-Type':'application/json'}:{},body:body?JSON.stringify(body):undefined});const d=await r.json();if(!r.ok)throw Error(d.error||'Request failed');return d}
async function simulate(i,action){try{validate(config);if($('live').checked){if(!online)throw Error('Device not connected');await api('/api/simulate',{id:i.id,action})}else {if(i.type==='selector'){previewSelector[i.id]=Number(action.slice(8));updateSelectorReadouts();}log('PREVIEW '+i.id+' '+action+' → '+JSON.stringify(i.type==='selector'?i.positions[Number(action.slice(8))]?.message||'':i[action]||''))}}catch(e){notice(e.message)}}
async function controlLight(i,on){try{
 validate(config);
 if($('live').checked){if(!online)throw Error('Device not connected');await api('/api/lights',{id:i.id,on});lightStates= (await api('/api/lights')).lights;if(rgbItem(i))rgbStates=(await api('/api/rgb')).rgb;if(i.mode==='pwm')pwmStates=(await api('/api/pwm')).pwm;}
 else {previewLights[i.id]=on;if(rgbItem(i)){previewRgb[i.id]??={color:i.color??'#64e5bb',brightness:i.brightness??25};previewRgb[i.id].on=on;}if(i.mode==='pwm')setPreviewPwm(i.id,on?100:0,0);log('PREVIEW output '+i.id+' '+(on?'on':'off'));}
 simulators();
}catch(e){notice(e.message)}}
function previewPercent(id,now=Date.now()){
 const p=previewPwm[id];if(!p)return 0;
 const elapsed=now-p.started;
 return !p.duration||elapsed>=p.duration?p.target:p.from+(p.target-p.from)*elapsed/p.duration;
}
function updateLightReadouts(){
 for(const {output,dot} of backlightReadouts){const state=lightStates.find(s=>s.id===output.id),on=$('live').checked?state?.available&&state.on:previewLights[output.id];dot.setAttribute('style','display:inline-block;width:10px;height:10px;border-radius:50%;margin-left:8px;background:'+(on?'#ffd166':'#455165'));dot.setAttribute('aria-label',output.id+(on?' on':' off'));}
 for(const {i,name} of lightReadouts){
 const live=$('live').checked,state=lightStates.find(s=>s.id===i.id),pwm=pwmStates.find(s=>s.id===i.id);
 const servo=servoStates.find(s=>s.id===i.id),preview=previewServo[i.id];
 const rgb=rgbStates.find(s=>s.id===i.id),rgbPreview=previewRgb[i.id];
 const value=rgbItem(i)?(live?(rgb?.available?(rgb.on?rgb.brightness+'% / '+rgb.count+' pixel'+(rgb.uniform?'':' / mixed'):'OFF'):'unavailable'):(rgbPreview?.on?rgbPreview.brightness+'%':'OFF')):i.mode==='servo'?(live?(servo?.available?(servo.enabled?servo.angle+'°':'disabled'):'unavailable'):(preview?.enabled?preview.angle+'°':'disabled')):i.mode==='pwm'?(live?(pwm?.available?pwm.percent+'%'+(pwm.fading?' → '+pwm.target+'%':''):'unavailable'):previewPercent(i.id).toFixed(2)+'%'):(live?(state?.available?(state.on?'ON':'OFF'):'unavailable'):(previewLights[i.id]?'ON':'OFF'));
 name.textContent=i.id+' · '+(rgbItem(i)?'RGB ':i.mode==='servo'?'servo ':i.mode==='pwm'?'PWM ':'output ')+value;
}}
function setPreviewPwm(id,percent,seconds){const animation={from:previewPercent(id),target:percent,started:Date.now(),duration:seconds*1000};previewPwm[id]=animation;
 function frame(){if(previewPwm[id]!==animation)return;updateLightReadouts();const p=previewPwm[id];if(p&&Date.now()-p.started<p.duration&&typeof requestAnimationFrame==='function')requestAnimationFrame(frame)}frame();
}
async function controlPwm(i,percent,seconds){try{
 validate(config);
 if(!Number.isFinite(percent)||percent<0||percent>100||!Number.isFinite(seconds)||seconds<0||seconds>86400)throw Error('PWM percent must be 0–100; seconds 0–86400');
 if($('live').checked){if(!online)throw Error('Device not connected');await api('/api/pwm',{id:i.id,percent,seconds});pwmStates=(await api('/api/pwm')).pwm;}
 else {setPreviewPwm(i.id,percent,seconds);log('PREVIEW PWM '+i.id+' → '+percent+'% over '+seconds+'s');}
 updateLightReadouts();
}catch(e){notice(e.message)}}
async function controlServo(i,enabled,angle=0){try{
 validate(config);
 if(enabled&&(!Number.isFinite(angle)||angle<0||angle>180))throw Error('Servo angle must be 0–180');
 if($('live').checked){if(!online)throw Error('Device not connected');await api('/api/servo',{id:i.id,enabled,angle});servoStates=(await api('/api/servo')).servo;}
 else {previewServo[i.id]={enabled,angle};log('PREVIEW servo '+i.id+' '+(enabled?angle+'°':'disabled'));}
 updateLightReadouts();
}catch(e){notice(e.message)}}
async function controlRgb(i,color,brightness,pixel){try{
 validate(config);if(!/^#[0-9a-f]{6}$/i.test(color)||!Number.isInteger(brightness)||brightness<0||brightness>100)throw Error('Invalid RGB color/brightness');
 const count=i.source==='builtinRgb'?1:(i.count??1);if(pixel!==undefined&&(!Number.isInteger(pixel)||pixel<0||pixel>=count))throw Error('Pixel index outside strip');
 if($('live').checked){if(!online)throw Error('Device not connected');const body={id:i.id,red:parseInt(color.slice(1,3),16),green:parseInt(color.slice(3,5),16),blue:parseInt(color.slice(5,7),16)};if(pixel===undefined){body.brightness=brightness;await api('/api/rgb',body)}else{body.index=pixel;await api('/api/pixel',body)}rgbStates=(await api('/api/rgb')).rgb;}
 else {previewRgb[i.id]={color,brightness,on:brightness>0};log('PREVIEW RGB '+i.id+' '+color+' '+brightness+'%'+(pixel===undefined?'':' pixel '+pixel));}
 updateLightReadouts();
}catch(e){notice(e.message)}}
function lightSimulators(root){lightReadouts=[];for(const i of config.lights||[]){
 const row=document.createElement('div');row.className='sim';
 const name=document.createElement('span');row.append(name);lightReadouts.push({i,name});
 const buttons=document.createElement('div');buttons.className='toolbar';row.append(buttons);
 if(i.mode!=='servo')for(const on of [true,false]){const b=document.createElement('button');b.textContent=on?'On':'Off';b.onclick=()=>controlLight(i,on);buttons.append(b)}
 if(rgbItem(i)){
  const draft=rgbDrafts[i.id]??={color:i.color??'#64e5bb',brightness:i.brightness??25,pixel:0};
  for(const [key,label,type] of [['color','Color','color'],['brightness','Brightness %','number'],['pixel','Pixel (zero-based)','number']]){
   const l=document.createElement('label');l.textContent=label;const input=document.createElement('input');input.type=type;input.value=draft[key];if(type==='number'){input.min=0;input.max=key==='brightness'?100:(i.count??1)-1;}input.onchange=()=>{draft[key]=type==='color'?input.value:Number(input.value)};l.append(input);buttons.append(l);
  }
  const all=document.createElement('button');all.textContent='Set strip';all.onclick=()=>controlRgb(i,draft.color,draft.brightness);buttons.append(all);
  const pixel=document.createElement('button');pixel.textContent='Set pixel';pixel.onclick=()=>controlRgb(i,draft.color,draft.brightness,draft.pixel);buttons.append(pixel);
 }
 if(i.mode==='servo'){
  const draft=servoDrafts[i.id]??={angle:90};
  const label=document.createElement('label');label.textContent='Position (degrees)';const input=document.createElement('input');input.type='number';input.min=0;input.max=180;input.step='any';input.value=draft.angle;
  input.onchange=()=>{draft.angle=input.value.trim()===''?NaN:Number(input.value)};label.append(input);buttons.append(label);
  const set=document.createElement('button');set.textContent='Set position';set.onclick=()=>controlServo(i,true,draft.angle);buttons.append(set);
  const off=document.createElement('button');off.textContent='Disable pulses';off.onclick=()=>controlServo(i,false);buttons.append(off);
 }
 if(i.mode==='pwm'){
  const draft=pwmDrafts[i.id]??={percent:50,seconds:0};
  for(const [key,label,max] of [['percent','Target %',100],['seconds','Fade seconds',86400]]){
   const l=document.createElement('label');l.textContent=label;const input=document.createElement('input');input.type='number';input.min=0;input.max=max;input.step='any';input.value=draft[key];
   input.onchange=()=>{draft[key]=input.value.trim()===''?NaN:Number(input.value)};l.append(input);buttons.append(l);
  }
  const apply=document.createElement('button');apply.textContent='Set PWM';apply.onclick=()=>controlPwm(i,draft.percent,draft.seconds);buttons.append(apply);
 }
 root.append(row);
}updateLightReadouts()}
function updateSelectorReadouts(){for(const {i,name} of selectorReadouts){const state=selectorStates.find(s=>s.id===i.id),position=$('live').checked?state?.position:previewSelector[i.id];name.textContent=i.id+' · '+(Number.isInteger(position)&&position>=0?i.positions[position]?.label||'unknown':'unselected');}}
function simulators(){selectorReadouts=[];backlightReadouts=[];const root=$('simulator');root.replaceChildren();for(const i of config.inputs){const row=document.createElement('div');row.className='sim';const name=document.createElement('span');name.textContent=i.id;const backlight=(config.lights||[]).find(o=>o.buttonId===i.id);if(backlight){const dot=document.createElement('span');name.append(dot);backlightReadouts.push({output:backlight,dot})}if(i.type==='selector')selectorReadouts.push({i,name});row.append(name);const buttons=document.createElement('div');buttons.className='toolbar';row.append(buttons);
 const actions=i.type==='selector'?(i.positions||[]).map((position,n)=>({action:'position'+n,label:position.label})): (i.type==='encoder'?['ccw','cw']:['press','release']).map(action=>({action,label:({ccw:'↶ CCW',cw:'↷ CW',press:'Press',release:'Release'})[action]}));
 for(const item of actions){const b=document.createElement('button');b.textContent=item.label;b.onclick=()=>simulate(i,item.action);buttons.append(b)}root.append(row)}lightSimulators(root);updateSelectorReadouts()}
function assignedPins(i){return i.type==='encoder'?[i.pin,i.pinB]:i.type==='selector'?(i.positions||[]).map(p=>p.pin).filter(p=>p!==null&&p!==undefined):[i.pin]}
for(const id of ['mcp-sda','mcp-scl'])for(const pin of pins){const o=document.createElement('option');o.value=pin;o.textContent='GPIO'+pin;$(id).append(o)}
function expansionSettingsChanged(){
 config.mcp23017={enabled:$('mcp-enabled').checked,sda:Number($('mcp-sda').value),scl:Number($('mcp-scl').value),boards:Array.from({length:8},(_,i)=>({address:32+i,enabled:$('mcp-board-'+(32+i)).checked}))};
 render();notice('Expansion settings changed. Save configuration to apply.');
}
for(let a=32;a<=39;a++){
 const label=document.createElement('label'),box=document.createElement('input');box.type='checkbox';box.id='mcp-board-'+a;
 box.onchange=expansionSettingsChanged;label.append(box,document.createTextNode(' Board '+addressLabel(a)));$('mcp-boards').append(label);
}
for(const id of ['mcp-enabled','mcp-sda','mcp-scl'])$(id).onchange=expansionSettingsChanged;
$('serial-protocol').onchange=()=>{config.serialProtocol=$('serial-protocol').value;command()};
$('layout').onchange=()=>{config.keyboardLayout=$('layout').value;command()};
$('strap').onchange=()=>{config.allowStrapping=$('strap').checked;command()};
$('add').onclick=()=>{
 if(config.inputs.length>=MAX_INPUTS)return notice('Maximum 123 inputs');
 const gpio=[...config.inputs,...(config.lights||[])].filter(i=>['gpio','ws2812'].includes(i.source??'gpio'));
 const occupied=gpio.flatMap(assignedPins);
 if(config.mcp23017?.enabled)occupied.push(config.mcp23017.sda,config.mcp23017.scl);
 let source='gpio',address,p=pins.find(p=>!occupied.includes(p)&&!boardProfile.bootPins.includes(p));
 if(p===undefined)for(const b of enabledBoards()){
  const free=mcpPins.map(i=>i.value).find(p=>![...config.inputs,...(config.lights||[])].some(i=>i.source==='mcp23017'&&i.address===b.address&&assignedPins(i).includes(p)));
  if(free!==undefined){source='mcp23017';address=b.address;p=free;break;}
 }
 if(p===undefined){source='virtual';p=undefined;}
 let n=1;while(config.inputs.some(i=>i.id==='input'+n))n++;
 config.inputs.push({id:'input'+n,type:'button',source,...(source==='mcp23017'?{address}:{}),pin:p,pullup:true,activeLow:true,debounce:20,press:'Message',release:''});render()
};
$('add-light').onclick=()=>{
 config.lights??=[];if(config.lights.length>=139)return notice('Maximum 139 outputs');
 const all=[...config.inputs,...config.lights];
 const used=all.filter(i=>['gpio','ws2812'].includes(i.source??'gpio')).flatMap(assignedPins);
 if(config.mcp23017?.enabled)used.push(config.mcp23017.sda,config.mcp23017.scl);
 let source='gpio',address,p=pins.find(p=>!boardProfile.bootPins.includes(p)&&!used.includes(p));
 if(p===undefined)for(const b of enabledBoards()){
  const free=lightPins.find(p=>!all.some(i=>i.source==='mcp23017'&&i.address===b.address&&assignedPins(i).includes(p.value)));
  if(free){source='mcp23017';address=b.address;p=free.value;break;}
 }
 if(p===undefined){source='virtual';p=undefined;}
 let n=1;while(config.lights.some(i=>i.id==='output'+n))n++;
 config.lights.push({id:'output'+n,source,...(source==='mcp23017'?{address}:{}),pin:p,activeLow:false});render();
};
$('save').onclick=async()=>{try{validate(config);if(online){await api('/api/config',config);notice('Saved to device flash.')}else{localStorage.setItem('inputstudio',JSON.stringify(config));notice('Saved in this browser preview. Export JSON to transfer to hardware.')}previewLights={};previewPwm={};previewServo={};previewRgb={};previewSelector={};selectorStates=[];rgbStates=[];lightStates=[];pwmStates=[];servoStates=[];simulators();setEditing(false)}catch(e){notice(e.message)}};
$('save-expansion').onclick=()=>$('save').onclick();
$('live').onchange=()=>{$('simnote').textContent=$('live').checked?'Uses the device’s SAVED configuration. Actions control real outputs and serial/keyboard output.':'Preview uses the editor configuration. No hardware output.';simulators()};
$('export').onclick=()=>{try{validate(config);const u=URL.createObjectURL(new Blob([JSON.stringify(config,null,2)],{type:'application/json'}));const a=document.createElement('a');a.href=u;a.download='input-studio.json';a.click();URL.revokeObjectURL(u)}catch(e){notice(e.message)}};
$('import').onchange=async e=>{try{const c=JSON.parse(await e.target.files[0].text());validate(c);config=c;render();notice('Imported into editor. Save to apply.')}catch(e){notice(e.message)}};
$('clear').onclick=()=>{lines=[];$('log').textContent=''};
function hardwareStatus(m){$('mcp-status').textContent=!m?.enabled?'Saved hardware: expansion disabled':(m.boards||[]).map(b=>addressLabel(b.address)+': '+(!b.enabled?'disabled':b.connected?'connected':'not responding — check power, wiring and address')).join('\n')||'No expansion boards selected';}
let reportedConfigError='';
async function poll(){try{const d=await api('/api/events?after='+seq);if(d.sequence<seq)seq=0;for(const e of d.events)log(e.source+' '+e.id+' '+e.action+' → '+JSON.stringify(e.message));seq=d.sequence;hardwareStatus(d.mcp23017);lightStates=d.lights||[];pwmStates=d.pwm||[];servoStates=d.servo||[];rgbStates=d.rgb||[];selectorStates=d.selectors||[];updateSelectorReadouts();updateLightReadouts();if(d.configError&&reportedConfigError!==d.configError){notice(d.configError);reportedConfigError=d.configError;}$('connection').textContent=d.paused?'Device paused':'Device connected'}catch(e){$('connection').textContent='Connection lost'}setTimeout(poll,600)}
(async()=>{if(location.protocol==='file:'){try{const c=JSON.parse(localStorage.getItem('inputstudio'));if(c){validate(c);config=c}}catch{}}else{try{applyProfile(await api('/api/profile'));config=await api('/api/config');online=true;$('connection').textContent='Device connected';poll()}catch{notice('No device API. Running local preview.')}}render()})();
</script></html>
)WEBPAGE";
