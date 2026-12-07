import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
const code=fs.readFileSync(new URL('../power-pages/station-platform.js',import.meta.url),'utf8');
function portal(){
  const calls=[],config={viewerFlow:'11111111-1111-1111-1111-111111111111',editorFlow:'22222222-2222-2222-2222-222222222222',canEdit:'true',email:'a@example.invalid'};
  let sequence=0;
  const window={crypto:{randomUUID:()=>`00000000-0000-0000-0000-${String(++sequence).padStart(12,'0')}`},history:{pushState(){}},location:{hash:''},addEventListener(){},
    shell:{ajaxSafePost(options){const call={options};calls.push(call);const pending={done(fn){call.success=fn;return pending;},fail(fn){call.failure=fn;return pending;}};return pending;}}};
  vm.runInNewContext(code,{window,document:{getElementById:()=>({dataset:config})},console});
  function rpc(method,...args){return new Promise((resolve,reject)=>window.stationPlatform.run.withSuccessHandler(resolve).withFailureHandler(reject)[method](...args));}
  return {calls,rpc};
}
const tick=()=>new Promise(resolve=>setImmediate(resolve));
function respond(c,value){c.success({result:JSON.stringify(value)});}
test('portal uses native CSRF-aware flow API, role-specific endpoints and result envelope',async()=>{
  const p=portal(),session=await p.rpc('getSession');assert.equal(session.canEdit,true);assert.equal(p.calls.length,0);
  const read=p.rpc('getDashboard');await tick();assert.match(p.calls[0].options.url,/11111111/);assert.equal(p.calls[0].options.type,'POST');
  const event=JSON.parse(p.calls[0].options.data.eventData);assert.equal(JSON.parse(event.request).method,'getDashboard');assert.equal(event.token,undefined);
  respond(p.calls[0],{ok:true,out:[]});assert.equal((await read).ok,true);
  const edit=p.rpc('saveStudents','X',['A']);await tick();assert.match(p.calls[1].options.url,/22222222/);respond(p.calls[1],{ok:true,added:1});assert.equal((await edit).added,1);
});
test('overlapping reads coalesce and an ambiguous mutation retry keeps requestId',async()=>{
  const p=portal(),one=p.rpc('getDashboard'),two=p.rpc('getDashboard');await tick();assert.equal(p.calls.length,1);respond(p.calls[0],{ok:true});await Promise.all([one,two]);
  const first=p.rpc('saveStudents','X',['A']);const failure=assert.rejects(first,/did not confirm/);await tick();p.calls[1].failure({status:504});await failure;
  const again=p.rpc('saveStudents','X',['A']);await tick();
  const envelope=c=>JSON.parse(JSON.parse(c.options.data.eventData).request);
  assert.equal(envelope(p.calls[1]).requestId,envelope(p.calls[2]).requestId);
  respond(p.calls[2],{ok:true});await again;
});
test('generated dashboard has no Google runtime and all RPC methods are routed',()=>{
  const html=fs.readFileSync(new URL('../power-pages/Dashboard.webtemplate.html',import.meta.url),'utf8');
  assert.doesNotMatch(html,/google\.script/);assert.match(html,/300000/);assert.match(html,/Station Configuration/);assert.doesNotMatch(html,/<\/?(?:html|body|head)[ >]/i);
  const engine=fs.readFileSync(new URL('../office-scripts/engine.ts',import.meta.url),'utf8');
  const old=fs.readFileSync(new URL('../../apps-script/dashboard/Code.gs',import.meta.url),'utf8');
  const methods=[...old.matchAll(/^function (\w+)\(/gm)].map(m=>m[1]).filter(n=>!n.endsWith('_')&&!['doGet','getSession','testConnection','testAdmin'].includes(n));
  methods.forEach(m=>assert.ok(engine.includes("'"+m+"'"),m+' has an engine route'));
  for(const script of html.matchAll(/<script(?:\s[^>]*)?>([\s\S]*?)<\/script>/g)) new vm.Script(script[1]);
});
