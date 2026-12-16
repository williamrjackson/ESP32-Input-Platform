const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
class Element {
 constructor(){this.children=[];this.value='';this.checked=false;this.textContent='';this.attributes={}}
 append(...nodes){this.children.push(...nodes)}
 replaceChildren(){this.children=[]}
 setAttribute(k,v){this.attributes[k]=v}
 set id(v){this._id=v;elements.set(v,this)}
 get id(){return this._id}
 contains(node){return this===node||this.children.some(child=>child.contains?.(node))}
}
const elements=new Map();
const document={getElementById(id){if(!elements.has(id))elements.set(id,new Element());return elements.get(id)},createElement(){return new Element()},createTextNode(text){const e=new Element();e.textContent=text;return e}};
const pageEvents={};
const window={addEventListener(name,fn){pageEvents[name]=fn}};
const context=vm.createContext({document,window,TextEncoder,Date,console});
const html=fs.readFileSync(__dirname+'/../web/index.html','utf8');
const js=html.split('<script>')[1].split('</script>')[0].split('(async()=>')[0];
vm.runInContext(js,context);
const run=s=>vm.runInContext(s,context);
run('validate(config);render()');
assert.equal(elements.get('simulator').children.length,2);
assert.match(elements.get('command').textContent,/^config:/);
for(const mutation of [
 'c.inputs[1].pin=1',
 'c.inputs[1].id="button1"',
 'c.inputs[0].pin=19',
 'c.inputs[0].pin=3',
 'c.inputs[0].debounce=-1',
 'c.inputs[0].press="a".repeat(129)',
 'c.inputs[0].press="bad\\nline"',
 'c.inputs[1].steps=3'
]) assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));${mutation};validate(c)}`),mutation);
run('{const c=JSON.parse(JSON.stringify(config));c.allowStrapping=true;c.inputs[0].pin=3;validate(c)}');
run('{const c=JSON.parse(JSON.stringify(config));c.keyboardLayout="dvorak";validate(c)}');
assert.throws(()=>run('{const c=JSON.parse(JSON.stringify(config));c.keyboardLayout="unknown";validate(c)}'));
run('simulate(config.inputs[1],"ccw")');
assert.match(elements.get('log').textContent,/PREVIEW rotaryA ccw → "-"/);
run('config.inputs[0].id="<script>";render()');
assert.equal(elements.get('simulator').children[0].children[0].textContent,'<script>');
// All eight boards and 112 usable inputs, plus a local button.
run(`config={version:1,inputs:[{id:'local',type:'button',pin:1,debounce:20,press:'Local'}],mcp23017:{enabled:true,sda:2,scl:4,boards:Array.from({length:8},(_,i)=>({address:32+i,enabled:true}))}};
for(let a=32;a<=39;a++)for(const pin of mcpPins)config.inputs.push({id:'mcp'+a+'_'+pin.value,type:pin.value%2?'switch':'button',source:'mcp23017',address:a,pin:pin.value,pullup:true,activeLow:true,debounce:20,press:'ON',release:'OFF'});
validate(config);render()`);
assert.equal(elements.get('simulator').children.length,113);
assert.equal(elements.get('mcp-boards').children.length,8);
assert.match(elements.get('command').textContent,/"address":39/);
assert.equal(run('mcpPins.length'),14);
for(const mutation of [
 'c.mcp23017.enabled=false',
 'c.mcp23017.boards[0].address=31',
 'c.mcp23017.boards[0].address=40',
 'c.mcp23017.boards[0].address="0x20"',
 'c.mcp23017.boards[0].address=33',
 'c.mcp23017.boards[0].enabled=false',
 'c.mcp23017.boards.push({address:32,enabled:true})',
 'c.mcp23017.sda=4',
 'c.mcp23017.sda=19',
 'c.mcp23017.sda=3',
 'c.inputs[0].pin=2',
 'c.inputs[1].pin=16',
 'c.inputs[1].pin=-1',
 'c.inputs[1].pin=1.5',
 'c.inputs[1].pin=7',
 'c.inputs[1].pin=15',
 'c.inputs[2].pin=0',
 'delete c.inputs[1].address',
 'c.inputs[1].address=40',
 'c.inputs[1].source="unknown"',
 'c.inputs[1].type="encoder"',
 'c.mcp23017=[]'
])assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));${mutation};validate(c)}`),mutation);
run('simulate(config.inputs.at(-1),"release")');
assert.match(elements.get('log').textContent,/PREVIEW mcp39_14 release → "OFF"/);
run('hardwareStatus({enabled:true,boards:[{address:32,enabled:true,connected:false},{address:33,enabled:true,connected:true}]})');
assert.match(elements.get('mcp-status').textContent,/0x20: not responding/);
assert.match(elements.get('mcp-status').textContent,/0x21: connected/);
// Legacy single-board migration retains board and pin identities.
run(`{const old={version:1,inputs:[{id:'old',type:'button',source:'mcp23017',pin:14,debounce:20}],mcp23017:{enabled:true,sda:2,scl:4,address:35}};validate(old);if(old.inputs[0].address!==35||old.mcp23017.address!==undefined||old.mcp23017.boards[0].address!==35)throw Error('Migration failed')}`);
assert.throws(()=>run(`validate({version:1,inputs:[{id:'old',type:'button',source:'mcp23017',pin:15,debounce:20}],mcp23017:{enabled:true,sda:2,scl:4,address:32}})`));
// Add input rolls over to the next board once all local and board-0 pins fill.
run(`config.inputs=config.inputs.filter(i=>i.source!=='mcp23017'||i.address===32);
for(const p of [5,6,7,8,9,10,11,12,13])config.inputs.push({id:'local'+p,type:'button',pin:p,debounce:20});
$('add').onclick();validate(config);`);
assert.equal(run('config.inputs.at(-1).source'),'mcp23017');
assert.equal(run('config.inputs.at(-1).address'),33);
assert.equal(run('config.inputs.at(-1).pin'),0);
run('render()');
const lastMapping=elements.get('mappings').children.at(-1);
const sourceSelector=lastMapping.children[0].children[2].children[0];
assert.equal(sourceSelector.value,'mcp23017');
const boardSelector=lastMapping.children[1].children[0];
assert.equal(boardSelector.children.length,8);
assert.equal(lastMapping.children[2].children[0].children[0].children.at(-1).textContent,'GPB6');
sourceSelector.value='gpio';sourceSelector.onchange();
assert.equal(run('config.inputs.at(-1).source'),'gpio');
assert.ok(html.indexOf('id="expansion-settings"')>html.indexOf('<h2>Configuration file</h2>'));
assert.ok(html.indexOf('id="expansion-settings"')>html.indexOf('<h2>Message actions</h2>'));
// The captive portal starts locked in markup (before JS/network loads) and
// pageshow clears editing on browser restoration without focusing any field.
assert.match(html,/<fieldset id="config-fields"[^>]* disabled>/);
assert.doesNotMatch(html,/\bautofocus\b/);
assert.match(html,/<pre id="command"/);
pageEvents.pageshow();
assert.equal(elements.get('config-fields').disabled,true);assert.equal(elements.get('expansion-fields').disabled,true);
elements.get('edit-mode').onclick();
assert.equal(elements.get('config-fields').disabled,false);
assert.equal(elements.get('edit-mode').attributes['aria-pressed'],'true');
let blurred=0;
const editor=new Element();editor.blur=()=>{blurred++;document.activeElement=null};
elements.get('config-fields').append(editor);document.activeElement=editor;
elements.get('edit-mode').onclick();
assert.equal(blurred,1);assert.equal(elements.get('config-fields').disabled,true);assert.equal(elements.get('expansion-fields').disabled,true);
assert.equal(elements.get('edit-mode').attributes['aria-pressed'],'false');
run('setEditing(true)');pageEvents.pageshow();
assert.equal(elements.get('config-fields').disabled,true);assert.equal(elements.get('expansion-fields').disabled,true);
console.log('PASS: focus-safe view/edit mode;  legacy editor and MCP23017 mappings, eight boards/112 inputs, reserved pins, legacy migration, bus conflicts, bounds, rendering, preview and hardware status');

run(`config={version:1,inputs:[{id:'button',type:'button',pin:1,debounce:20}],lights:[{id:'button',pin:5}],mcp23017:{enabled:true,sda:2,scl:4,boards:[{address:32,enabled:true}]}};validate(config);render()`);
assert.equal(elements.get('lights').children.length,1);
assert.equal(elements.get('simulator').children.length,2);
for(const mutation of ['c.lights[0].pin=1','c.lights[0].pin=2','c.lights[0].activeLow="false"','c.lights.push({...c.lights[0]})'])assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));${mutation};validate(c)}`));
run(`config.lights.push({id:'expanded',source:'mcp23017',address:32,pin:15,activeLow:true});validate(config);render()`);
assert.equal(elements.get('lights').children[1].children.find(e=>e.textContent==='Output pin').children[0].children.length,16);
run('controlLight(config.lights[0],true)');
assert.match(elements.get('simulator').children[1].children[0].textContent,/output ON/);
run('controlLight(config.lights[0],false)');
assert.match(elements.get('simulator').children[1].children[0].textContent,/output OFF/);
assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));c.mcp23017.boards[0].enabled=false;validate(c)}`));
console.log('PASS: light editor, preview on/off, all 16 expander output pins, polarity and shared pin validation');

run(`config={version:1,inputs:[],lights:[{id:'dimmer',pin:5,mode:'pwm'}]};validate(config);render()`);
assert.equal(elements.get('simulator').children[0].children[1].children.length,5);
run('controlPwm(config.lights[0],37.5,0)');
assert.match(elements.get('simulator').children[0].children[0].textContent,/37.50%/);
run('controlPwm(config.lights[0],101,0)');assert.match(elements.get('notice').textContent,/0–100/);
assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));c.lights[0].source='mcp23017';validate(c)}`));
assert.throws(()=>run(`{const c={version:1,allowStrapping:true,inputs:[],lights:Array.from({length:9},(_,n)=>({id:'p'+n,pin:n+1,mode:'pwm'}))};validate(c)}`));
assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));c.lights[0].mode='bad';validate(c)}`));
run(`pwmStates=[{id:'dimmer',available:true,percent:25,target:75,fading:true}];$('live').checked=true;updateLightReadouts()`);
assert.match(elements.get('simulator').children[0].children[0].textContent,/25%.*75%/);
console.log('PASS: PWM configuration, channel limit, preview percentage, status and bounds');

run(`$('live').checked=false;config={version:1,inputs:[],outputs:[{id:'axis',pin:5,mode:'servo'}]};validate(config);render()`);
assert.match(html,/<h2>Outputs<\/h2>/);
assert.equal(run('config.lights[0].mode'),'servo');
assert.equal(elements.get('simulator').children[0].children[1].children.length,3);
assert.match(elements.get('simulator').children[0].children[0].textContent,/disabled/);
run('controlServo(config.lights[0],true,90)');assert.match(elements.get('simulator').children[0].children[0].textContent,/90°/);
run('controlServo(config.lights[0],false)');assert.match(elements.get('simulator').children[0].children[0].textContent,/disabled/);
run('controlServo(config.lights[0],true,181)');assert.match(elements.get('notice').textContent,/0–180/);
for(const mutation of ['c.lights[0].activeLow=true','c.lights[0].minUs=499','c.lights[0].maxUs=999','c.lights[0].frequency=1000','c.outputs=[]'])assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));${mutation};validate(c)}`));
run(`config={version:1,inputs:[],lights:[{id:'fan',pin:5,mode:'pwm',frequency:25000},{id:'axis',pin:6,mode:'servo'}]};validate(config);render()`);
assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));c.lights[0].frequency=40001;validate(c)}`));
assert.throws(()=>run(`{const c={version:1,inputs:[],lights:[50,1000,2000,25000,40000].map((frequency,n)=>({id:'o'+n,pin:n+4,mode:'pwm',frequency}))};validate(c)}`));
console.log('PASS: outputs alias, servo preview/disable, pulse bounds and mixed-frequency timer validation');

run(`$('live').checked=false;applyProfile(touchBoardProfile);config={version:1,ioProfile:'touch-s3',inputs:[{id:'mode',type:'selector',source:'gpio',debounce:20,positions:[{label:'Left',pin:43,message:'LEFT'},{label:'Center',pin:null,message:'CENTER'},{label:'Right',pin:44,message:'RIGHT'}]}],lights:[{id:'boardLed',source:'builtinRgb',mode:'rgb',brightness:25,color:'#ff0000'}]};validate(config);render()`);
assert.equal(elements.get('simulator').children[0].children[1].children.length,3);
run('simulate(config.inputs[0],"position1")');assert.match(elements.get('log').textContent,/CENTER/);
run('controlRgb(config.lights[0],"#00ff00",50)');assert.match(elements.get('simulator').children[1].children[0].textContent,/50%/);
for(const mutation of ['c.inputs[0].positions[2].pin=43','c.inputs[0].positions[2].pin=null','c.inputs[0].positions[0].pin=10','c.lights[0].brightness=101','c.lights[0].count=2'])assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));${mutation};validate(c)}`));
run(`config.inputs[0].source='virtual';config.lights.push({id:'strip',source:'ws2812',mode:'rgb',pin:43,count:300});validate(config);render()`);
assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));c.lights[1].count=513;validate(c)}`));
run(`applyProfile(defaultProfile);config={version:1,inputs:[],lights:[{id:'strip',source:'ws2812',mode:'rgb',pin:5,count:300}]};validate(config);render()`);
assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(config));c.inputs=[{id:'button',type:'button',pin:5,debounce:20}];validate(c)}`));
console.log('PASS: native/virtual/selector/RGB sources, both board profiles, reserved pins, strip limits and preview controls');

run(`config={version:1,inputs:[],name:'Train Symphony'};validate(config);render()`);
assert.equal(elements.get('configuration-title').textContent,'Train Symphony');
assert.equal(elements.get('config-name').value,'Train Symphony');
assert.equal(document.title,'Train Symphony');
elements.get('config-name').value='Exhibit <2>';elements.get('config-name').oninput();
assert.equal(elements.get('configuration-title').textContent,'Exhibit <2>');assert.match(elements.get('command').textContent,/Exhibit <2>/);
for(const value of [42,'a'.repeat(65),'bad\nname','bad\0name','é'.repeat(33)])assert.throws(()=>run(`validate({version:1,inputs:[],name:${JSON.stringify(value)}})`));
run(`config.name='';render()`);assert.equal(elements.get('configuration-title').textContent,'Input Studio');
run(`delete config.name;render()`);assert.equal(elements.get('configuration-title').textContent,'Input Studio');
console.log('PASS: configuration name editor, safe titles, serialization, UTF-8 bounds and legacy fallback');

// Legacy state-string mode preserves its settings through the editor.
const legacy=JSON.parse(fs.readFileSync(__dirname+'/../examples/16-button-simulator.json','utf8'));
context.legacy=legacy;run('config=JSON.parse(JSON.stringify(legacy));validate(config);render()');
assert.equal(elements.get('serial-protocol').value,'bitmask16');
assert.match(elements.get('command').textContent,/"touchLatch":true/);
for(const mutation of ['c.inputs.pop()','c.outputs.pop()','c.inputs[0].type="encoder"','c.outputs[0].mode="pwm"','c.serialProtocol="invalid"','c.inputs[0].touchLatch="true"']){
 assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(legacy));${mutation};validate(c)}`),mutation);
}

assert.equal(run('backlightReadouts.length'),16);
for(const mutation of ['c.outputs[0].buttonId="missing"','c.outputs[1].buttonId=c.outputs[0].buttonId','c.outputs[0].buttonId=2'])assert.throws(()=>run(`{const c=JSON.parse(JSON.stringify(legacy));${mutation};validate(c)}`));
run('previewLights.led1=true;updateLightReadouts()');
assert.match(run('backlightReadouts[0].dot.attributes.style'),/#ffd166/);
assert.match(run('backlightReadouts[1].dot.attributes.style'),/#455165/);
