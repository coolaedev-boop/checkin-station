import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {emptyState,execute} from '../office-scripts/engine.ts';
const load=name=>JSON.parse(fs.readFileSync(new URL('../power-automate/'+name,import.meta.url),'utf8'));
const defs=load('workflow-definitions.json').flows, examples=load('examples.json'), schema=load('request.schema.json');
const text=JSON.stringify(load('workflow-definitions.json'))+JSON.stringify(load('flows.json'))+JSON.stringify(examples);
test('one serialized executor is the only Excel caller and never auto-retries or auto-unlocks',()=>{
  const excel=Object.entries(defs).filter(([,f])=>JSON.stringify(f.definition).includes('shared_excelonlinebusiness')).map(([n])=>n);
  assert.deepEqual(excel,['Station Workbook Executor']);
  const d=defs['Station Workbook Executor'].definition;
  assert.equal(d.triggers.manual.runtimeConfiguration.concurrency.runs,1);
  assert.equal(d.actions.Run_script.inputs.retryPolicy.type,'none');
  assert.deepEqual(d.actions.Release_guard.runAfter,{Run_script:['Succeeded']});
  assert.deepEqual(d.actions.Return_result.runAfter,{Release_guard:['Succeeded']});
  const setsReady=Object.values(d.actions).filter(a=>a.inputs?.parameters?.['item/State']==='Ready');assert.equal(setsReady.length,1);
  assert.equal(d.triggers.manual.kind,'Button','executor has no HTTP or Power Pages trigger');
});
test('entry flows assign constant roles and never forward client role or the device token',()=>{
  const body=name=>{const a=defs[name].definition.actions;return (a.Run_executor||a.Is_this_station.actions.Run_executor).inputs.body;};
  assert.equal(body('Station Viewer').text_1,'viewer');assert.equal(body('Station Editor').text_1,'editor');assert.equal(body('Station Device').text_1,'station');
  for(const n of ['Station Viewer','Station Editor','Station Device']) {
    assert.doesNotMatch(body(n).text_1+body(n).text_2,/@|triggerBody/,n+' role/actor are literals');
    assert.equal(defs[n].definition.actions.Run_executor?.inputs.host.workflowReferenceName ?? defs[n].definition.actions.Is_this_station.actions.Run_executor.inputs.host.workflowReferenceName,'<EXECUTOR_WORKFLOW_ID>');
  }
  assert.match(body('Station Device').text,/removeProperty\(triggerBody\(\), 'token'\)/);
  for(const n of ['Station Viewer','Station Editor']) assert.equal(defs[n].definition.triggers.manual.kind,'PowerPages');
});
test('device ingress: 403 for bad auth, 503 for transient failure, 200 only with the committed result',()=>{
  const gate=defs['Station Device'].definition.actions.Is_this_station;
  assert.equal(gate.else.actions.Respond_forbidden.inputs.statusCode,403);
  assert.equal(gate.actions.Respond_unavailable.inputs.statusCode,503);
  assert.deepEqual(gate.actions.Respond_unavailable.runAfter.Run_executor,['Failed','TimedOut','Skipped']);
  assert.equal(gate.actions.Is_workbook_full.actions.Respond_try_later.inputs.statusCode,503);
  const ok=gate.actions.Is_workbook_full.else.actions.Respond_with_result;assert.equal(ok.inputs.statusCode,200);assert.match(ok.inputs.body,/^@json\(/);
  const codes=JSON.stringify(gate).match(/"statusCode":\d+/g).map(s=>s.slice(13));assert.ok(!codes.includes('202'));
});
test('examples run through the engine and match the documented responses; no secrets in flow files',()=>{
  let state=emptyState();
  const run=(req,role)=>{const r={...req};delete r.token;const o=execute(state,r,role,'REPLACE_DEVICE_ID','2026-11-12T15:00:00.000Z');state=o.state;return o.result;};
  assert.equal(run(examples.portalEdit,'editor').ok,true);
  assert.deepEqual(run(examples.deviceEvent,'station'),examples.responses.event);
  assert.deepEqual(run(examples.deviceProject,'station'),examples.responses.project);
  assert.deepEqual(Object.keys(run(examples.deviceMetrics,'station')).sort(),Object.keys(examples.responses.metrics).sort());
  assert.deepEqual(Object.keys(run(examples.deviceSnapshot,'station')).sort(),Object.keys(examples.responses.snapshot).sort());
  assert.deepEqual(Object.keys(run(examples.portalRead,'viewer')).sort(),Object.keys(JSON.parse(examples.responses.portalFlowReturn.result)).sort());
  for(const k of ['deviceSnapshot','deviceEvent','deviceMetrics','deviceProject']) { for(const f of schema.required) assert.ok(f in examples[k],k+'.'+f); assert.ok(schema.properties.type.enum.includes(examples[k].type)); }
  assert.doesNotMatch(text,/sig=|sv=1\.0|AKfyc|script\.google|[A-Za-z0-9+/%@$^#]{40,}=/);
});
