import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {apiFlowDefinition,pageFlowDefinition,withApiUrl} from '../tools/web-flow.mjs';
const read=p=>fs.readFileSync(new URL(p,import.meta.url),'utf8');

test('Excel script avoids Set spread, which the Office Scripts runtime rejects ("Invalid array length")',()=>{
  const code=read('../office-scripts/StationWorkbook.ts');
  assert.doesNotMatch(code,/\[\.\.\.new Set|Array\.from\(new Set|\[\.\.\.[A-Za-z_]*[sS]et\b/);
});

test('standalone web page: no Liquid, no flow expressions, no Power Pages shell, adapter inlined',()=>{
  const html=read('../web/Dashboard.web.html');
  assert.doesNotMatch(html,/\{%|\{\{|@\{|STATION_PLATFORM|\/station-platform\.js|shell\.ajaxSafePost/);
  assert.match(html,/station\.access\.v1/);
  assert.match(html,/the editor access code/);
});

test('API flow: access codes pick the role, executor is the only Excel caller, codes never reach it',()=>{
  const def=apiFlowDefinition({editorCode:'AAAA-BBBB-CCCC-DDDD',viewerCode:'EEEE-FFFF-GGGG-HHHH'});
  const s=JSON.stringify(def);
  assert.equal((s.match(/workflowReferenceName/g)||[]).length,1);
  assert.match(s,/removeProperty\(removeProperty\(triggerBody\(\),'code'\),'name'\)/);
  assert.match(s,/"statusCode":403/);
  assert.equal(def.triggers.manual.inputs.method,'POST');
  assert.equal(def.actions.Role.runtimeConfiguration.secureData.properties[0],'inputs');
  assert.throws(()=>apiFlowDefinition({editorCode:'AAAA-BBBB-CCCC-DDDD',viewerCode:'AAAA-BBBB-CCCC-DDDD'}),/differ/);
  assert.throws(()=>apiFlowDefinition({editorCode:'weak',viewerCode:'EEEE-FFFF-GGGG-HHHH'}),/Access codes/);
});
test('page flow serves HTML on GET without leaking its URL; API URL is injected and validated',()=>{
  const def=pageFlowDefinition({html:'<p>hi</p>'});
  assert.equal(def.triggers.manual.inputs.method,'GET');
  assert.equal(def.actions.Respond_page.inputs.headers['Referrer-Policy'],'no-referrer');
  assert.throws(()=>pageFlowDefinition({html:'@{bad}'}),/expression/);
  const html=read('../web/Dashboard.web.html');
  assert.match(html,/__STATION_API_URL__/);
  const out=withApiUrl(html,'https://example.invalid/api/x?sig=abc');
  assert.doesNotMatch(out,/__STATION_API_URL__/);
  assert.throws(()=>withApiUrl(html,"http://x/'"),/https URL/);
});
