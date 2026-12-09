const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
class Element {
 constructor(){this.children=[];this.value='';this.checked=false;this.textContent=''}
 append(...nodes){this.children.push(...nodes)}
 replaceChildren(){this.children=[]}
}
const elements=new Map();
const document={getElementById(id){if(!elements.has(id))elements.set(id,new Element());return elements.get(id)},createElement(){return new Element()}};
const context=vm.createContext({document,TextEncoder,Date,console});
const html=fs.readFileSync(__dirname+'/../web/index.html','utf8');
const js=html.split('<script>')[1].split('</script>')[0].split('(async()=>')[0];
vm.runInContext(js,context);
const run=s=>vm.runInContext(s,context);
run('validate(config);render()');
assert.equal(elements.get('simulator').children.length,2);
assert.match(elements.get('command').value,/^config:/);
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
console.log('PASS: rendering, serial export, pin conflicts, boot acknowledgement, bounds, preview output, safe labels');
