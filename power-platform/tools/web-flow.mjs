// Builds the two cloud flows that host the dashboard without Power Pages:
//   "Station Web"      GET  <page url>  -> the dashboard page (web/Dashboard.web.html)
//   "Station Web API"  POST <api url>   -> the dashboard API, gated by an access code (viewer or editor)
// (A trigger with no method only accepts POST, so page and API cannot share one flow.)
// Both trigger URLs live on the same host, so the page calls the API without CORS.
// Codes and the API URL are injected from files outside the repository; never written to the repo.
// Usage: node tools/web-flow.mjs <editor-code-file> <viewer-code-file> <api-url-file> <out-dir>
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
const EXECUTOR='3d2e3897-72df-f111-84e7-6045bd058330'; // "Station Workbook Executor" child flow in this tenant
const SCHEMA='https://schema.management.azure.com/providers/Microsoft.Logic/schemas/2016-06-01/workflowdefinition.json#';
const PARAMS={$connections:{defaultValue:{},type:'Object'},$authentication:{defaultValue:{},type:'SecureObject'}};
const quote=s=>String(s).replace(/'/g,"''");

export function apiFlowDefinition({editorCode,viewerCode}){
  for(const c of [editorCode,viewerCode]) if(!/^[A-Z2-9]{4}(-[A-Z2-9]{4}){3}$/.test(c)) throw new Error('Access codes must look like ABCD-EFGH-JKLM-NPQR.');
  if(editorCode===viewerCode) throw new Error('Viewer and editor codes must differ.');
  const code="coalesce(triggerBody()?['code'],'')";
  const json={'Content-Type':'application/json','Cache-Control':'no-store'};
  return {$schema:SCHEMA,contentVersion:'1.0.0.0',parameters:PARAMS,
    triggers:{manual:{type:'Request',kind:'Http',inputs:{method:'POST',triggerAuthenticationType:'All'},
      runtimeConfiguration:{secureData:{properties:['inputs','outputs']}}}},
    actions:{
      Role:{type:'Compose',runAfter:{},runtimeConfiguration:{secureData:{properties:['inputs']}},
        inputs:`@if(equals(${code},'${quote(editorCode)}'),'editor',if(equals(${code},'${quote(viewerCode)}'),'viewer','none'))`},
      Check_role:{type:'If',runAfter:{Role:['Succeeded']},expression:{not:{equals:["@outputs('Role')",'none']}},
        actions:{
          Run_executor:{type:'Workflow',runAfter:{},inputs:{host:{workflowReferenceName:EXECUTOR},body:{
            text:"@string(removeProperty(removeProperty(triggerBody(),'code'),'name'))",
            text_1:"@outputs('Role')",
            text_2:"@concat('web-',outputs('Role'),':',take(coalesce(triggerBody()?['name'],''),40))"}}},
          Capacity_check:{type:'If',runAfter:{Run_executor:['Succeeded']},
            expression:{contains:["@body('Run_executor')?['result']",'"code":"capacity"']},
            actions:{Respond_capacity:{type:'Response',kind:'Http',runAfter:{},inputs:{statusCode:503,headers:json,
              body:{ok:false,code:'capacity',error:'Workbook is full; an administrator must archive data'}}}},
            else:{actions:{Respond_result:{type:'Response',kind:'Http',runAfter:{},inputs:{statusCode:200,headers:json,
              body:{role:"@{outputs('Role')}",result:"@{body('Run_executor')?['result']}"}}}}}},
          Respond_unavailable:{type:'Response',kind:'Http',runAfter:{Run_executor:['Failed','TimedOut']},
            inputs:{statusCode:503,headers:json,body:{ok:false,code:'retry',error:'Service temporarily unavailable'}}}},
        else:{actions:{Respond_forbidden:{type:'Response',kind:'Http',runAfter:{},inputs:{statusCode:403,headers:json,body:{ok:false,error:'forbidden'}}}}}}}};
}
export function pageFlowDefinition({html}){
  if(/^@|@\{/.test(html)) throw new Error('HTML would be read as a flow expression; escape it.');
  return {$schema:SCHEMA,contentVersion:'1.0.0.0',parameters:PARAMS,
    triggers:{manual:{type:'Request',kind:'Http',inputs:{method:'GET',triggerAuthenticationType:'All',schema:{}}}},
    actions:{Respond_page:{type:'Response',kind:'Http',runAfter:{},inputs:{statusCode:200,
      // no-referrer keeps this URL (which carries the trigger signature) away from the fonts/CDN hosts the page loads.
      headers:{'Content-Type':'text/html; charset=utf-8','Cache-Control':'no-store','Referrer-Policy':'no-referrer'},body:html}}}};
}
export const wrap=definition=>({properties:{connectionReferences:{},definition,templateName:null},schemaVersion:'1.0.0.0'});
export function withApiUrl(html,apiUrl){
  if(!/^https:\/\/[a-z0-9.-]+(:\d+)?\/[^\s'"<>\\]+$/i.test(apiUrl)) throw new Error('API URL must be an https URL with no quotes or spaces.');
  if(!html.includes('__STATION_API_URL__')) throw new Error('Dashboard has no API URL placeholder.');
  return html.replace('__STATION_API_URL__',()=>apiUrl);
}
if(process.argv[1]===fileURLToPath(import.meta.url)){
  const [editorFile,viewerFile,apiFile,outDir]=process.argv.slice(2);
  if(!outDir) throw new Error('Usage: node tools/web-flow.mjs <editor-code-file> <viewer-code-file> <api-url-file> <out-dir>');
  const rd=f=>fs.readFileSync(f,'utf8').trim();
  const html=withApiUrl(fs.readFileSync(path.join(root,'web/Dashboard.web.html'),'utf8'),rd(apiFile));
  fs.mkdirSync(outDir,{recursive:true});
  fs.writeFileSync(path.join(outDir,'api_flow.json'),JSON.stringify(wrap(apiFlowDefinition({editorCode:rd(editorFile),viewerCode:rd(viewerFile)}))),{mode:0o600});
  fs.writeFileSync(path.join(outDir,'page_flow.json'),JSON.stringify(wrap(pageFlowDefinition({html}))),{mode:0o600});
  console.log('wrote api_flow.json and page_flow.json to '+outDir);
}
