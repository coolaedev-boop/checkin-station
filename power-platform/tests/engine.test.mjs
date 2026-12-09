import test from 'node:test';
import assert from 'node:assert/strict';
import {emptyState,execute,authorized} from '../office-scripts/engine.ts';
const now='2026-11-12T15:00:00.000Z';
function client() {
  let state=emptyState(), n=0;
  return {get state(){return state;}, run(method,args=[],role='editor',extra={}) {
    const req=role==='station'?{type:method,...extra}:{method,args,...extra};
    req.requestId ||= 'request-'+(++n);
    const out=execute(state,req,role,'test',now);state=out.state;return out.result;
  }};
}
function add(c,barcode='00123') { return c.run('saveRecord',['items',null,null,{name:'Camera',barcode},null,'']); }
test('Excel/portal/device round trip, leading zeros and event idempotency',()=>{
  const c=client(), item=add(c);assert.equal(item.record.barcode,'00123');
  c.run('saveStudents',['AVTF1',['Ada','Ada','Grace']]);
  const event={requestId:'station-event-123',barcode:'00123',action:'checkout',person:'Ada',class:'AVTF1',project:'Film',device:'esp32',ts:1794495600000};
  assert.equal(c.run('event',[],'station',event).ok,true);
  assert.equal(c.run('event',[],'station',event).ok,true);assert.equal(c.state.Log.length,1);
  const dash=c.run('getDashboard',[],'viewer');assert.equal(dash.out[0].holder,'Ada (AVTF1)');
  const snap=c.run('snapshot',[],'station');assert.equal(snap.items[0].out,true);assert.deepEqual(snap.roster[0].people,['Ada','Grace']);
  assert.equal(c.run('setArchived',['items',item.key,true]).ok,false);
  assert.equal(c.run('checkInItem',['00123']).ok,true);
  assert.equal(c.run('setArchived',['items',item.key,true]).ok,true);
  assert.equal(c.run('snapshot',[],'station').items.length,0);
});
test('role spoofing and mutation allowlists',()=>{
  const c=client();
  for(const role of ['viewer','station','anonymous']) {
    const out=execute(c.state,{method:'saveRecord',type:'saveRecord',role:'editor',requestId:'request-auth',args:['items',null,null,{name:'X',barcode:'X'}]},role,'test',now);
    assert.equal(out.result.code,'forbidden');assert.equal(out.write,false);
  }
  assert.equal(authorized('viewer','getAdminData'),false);
  assert.equal(c.run('unlockStation',['000000']).code,'unsupported');
});
test('stale editors, duplicate barcode and request-ID reuse rejected',()=>{
  const c=client(), a=add(c);
  const args=['items',a.key,a.modified,{name:'New name',barcode:'00123'},null,''];
  assert.equal(c.run('saveRecord',args).ok,true);
  assert.equal(c.run('saveRecord',args).code,'conflict');
  assert.equal(add(c).ok,false);
  c.run('saveStudents',['X',['A']],'editor',{requestId:'reused-id-123'});
  assert.equal(c.run('saveStudents',['X',['B']],'editor',{requestId:'reused-id-123'}).code,'conflict');
});
test('batch partial success, persistent barcode sequence, categories and reset',()=>{
  const c=client();
  const r=c.run('saveItems',[[{record:{name:'A'},prefix:'AVTF-'},{record:{name:'B'},prefix:'AVTF-'},{record:{name:'Duplicate',barcode:'AVTF-001'}}]]);
  assert.deepEqual(r.results.map(x=>x.ok),[true,true,false]);
  c.state.Items.splice(1,1);
  assert.equal(c.run('saveItems',[[{record:{name:'C'},prefix:'AVTF-'}]]).results[0].record.barcode,'AVTF-003');
  assert.equal(c.run('saveCategories',[[{code:'CAM',label:'Cameras'}]]).ok,true);
  assert.equal(c.run('getAdminData').categories[0].label,'Cameras');
  c.run('event',[],'station',{requestId:'out-for-reset',barcode:'AVTF-001',action:'checkout',person:'A',class:'X'});
  const reset=c.run('startNewYear',[{archiveLog:true,checkInAll:true,archiveItems:true}]);
  assert.equal(reset.done.logRows,1);assert.equal(reset.done.items,2);assert.equal(c.state.ArchiveLog.length,1);
});
test('reconcile detects invalid hand edits and invalidates old editor revisions',()=>{
  const c=client(), a=add(c);c.state.Items[0].Name='Changed in Excel';
  const req={method:'reconcile',requestId:'maintenance-123'};
  const out=execute(c.state,req,'maintenance','owner',now);assert.equal(out.result.ok,true);
  assert.notEqual(out.state.Items[0].Modified,a.modified);
  out.state.Items.push({...out.state.Items[0]});
  assert.equal(execute(out.state,{...req,requestId:'maintenance-124'},'maintenance','owner',now).result.ok,false);
});
test('invalid input rolls back, retryable capacity refusal, and secret stripping',()=>{
  const c=client();
  assert.equal(c.run('event',[],'station',{requestId:'invalid-event',action:'borrow',barcode:'001',person:'A',class:'X'}).ok,false);
  assert.equal(c.state.Items.length,0);
  c.run('metrics',[],'station',{requestId:'metric-secret',token:'NEVER_PERSIST',device:'esp32',heap_free:123});
  assert.equal(JSON.stringify(c.state).includes('NEVER_PERSIST'),false);
  c.state.ArchiveLog.push({Details:'x'.repeat(1200000)});
  assert.equal(add(c).code,'capacity');assert.equal(c.state.Items.length,0);
});
test('photos validate baseline JPEG, use bounded cell chunks and resolve by barcode',()=>{
  const c=client();
  // Minimal SOF0+SOS fixture for structural validation (not a decoder test).
  const jpeg=Buffer.from([255,216,255,192,0,11,8,0,120,0,120,1,1,17,0,255,218,0,2,255,217]).toString('base64');
  const r=c.run('saveRecord',['items',null,null,{name:'Camera',barcode:'PHOTO'},jpeg,'']);
  assert.equal(r.ok,true);
  assert.equal(c.run('getItemImage',['PHOTO',r.record.imageHash],'viewer'),'data:image/jpeg;base64,'+jpeg);
  assert.equal(c.run('getItemImages',[[{barcode:'PHOTO',hash:r.record.imageHash}]],'viewer').PHOTO,'data:image/jpeg;base64,'+jpeg);
  assert.equal(c.run('saveRecord',['items',r.key,r.modified,{name:'Camera',barcode:'PHOTO'},'invalid','']).ok,false);
  assert.equal(c.state._Assets[0].Data,jpeg);
});
test('telemetry receipts are bounded without evicting event receipts',()=>{
  const c=client();add(c);
  c.run('event',[],'station',{requestId:'keep-event-receipt',barcode:'00123',action:'checkin'});
  for(let i=0;i<290;i++) c.run('metrics',[],'station',{requestId:'metrics-bounded-'+i,device:'esp32',pending:0});
  assert.equal(c.state._Receipts.filter(r=>r.Kind==='metrics').length,288);
  assert.ok(c.state._Receipts.some(r=>r.Key.endsWith('keep-event-receipt')));
  for(let i=0;i<1005;i++) c.run('event',[],'station',{requestId:'event-bounded-'+i,barcode:'00123',action:i%2?'checkin':'checkout',person:'A',class:'X'});
  assert.equal(c.state._Receipts.filter(r=>r.Kind==='event').length,1000);
});

test('wire shapes match the Google station and dashboard contracts',()=>{
  const c=client(), item=add(c);
  c.run('saveStudents',['AVTF1',['Ada']]);c.run('saveRecord',['projects',null,null,{name:'Film',class:'AVTF1',notes:'n'},null,'']);
  const ver=c.run('snapshot',[],'station').dataVer;
  assert.deepEqual(c.run('event',[],'station',{requestId:'shape-event-1',barcode:'00123',action:'checkout',person:'Ada',class:'AVTF1',project:'Film',device:'esp32',ts:1794495600000}),{ok:true});
  const snap=c.run('snapshot',[],'station');
  assert.deepEqual(Object.keys(snap).sort(),['dataVer','items','ok','projectInfo','projects','roster']);
  assert.deepEqual(snap.items,[{barcode:'00123',name:'Camera',out:true,holder:'Ada (AVTF1)',desc:'',img:''}]);
  assert.deepEqual(snap.roster,[{class:'AVTF1',people:['Ada']}]);assert.deepEqual(snap.projects,['Film']);assert.deepEqual(snap.projectInfo,[{name:'Film',class:'AVTF1'}]);
  assert.equal(snap.dataVer,ver+1);
  assert.equal(c.state.Items[0].Modified,item.modified,'a scan does not invalidate an open editor form');
  assert.deepEqual(c.run('metrics',[],'station',{requestId:'shape-metrics-1',device:'esp32',heap_free:1234,fw_version:'1.10'}),{ok:true,dataVer:ver+2,fw:null});
  const dash=c.run('getDashboard',[],'viewer');
  assert.deepEqual(Object.keys(dash).sort(),['logCount','ok','out','recent','station','totalItems']);
  assert.deepEqual(dash.out,[{barcode:'00123',name:'Camera',out:true,holder:'Ada (AVTF1)',updated:'2026-11-12T15:00:00.000Z',imageHash:''}]);
  assert.deepEqual(dash.recent[0],{time:'2026-11-12T15:00:00.000Z',action:'checkout',barcode:'00123',item:'Camera',cls:'AVTF1',person:'Ada',project:'Film'});
  assert.equal(dash.station.heap_free,1234);assert.equal(dash.station.fw_version,'1.10');
  // Text cells come back from Excel as strings: numeric telemetry is restored, versions are not.
  c.state.Metrics[0].heap_free='1234';c.state.Metrics[0].rssi='-61';
  assert.equal(c.run('getDashboard',[],'viewer').station.heap_free,1234);assert.equal(c.run('getDashboard',[],'viewer').station.rssi,-61);
  const admin=c.run('getAdminData');
  assert.deepEqual(Object.keys(admin).sort(),['barcodeSeq','categories','classes','dataVer','firmware','items','ok','projects','students']);
  assert.deepEqual(Object.keys(admin.items[0]).sort(),['active','barcode','description','holder','id','imageHash','modified','name','notes','out','updated']);
  assert.deepEqual(Object.keys(admin.students[0]).sort(),['active','class','id','modified','name']);
  assert.deepEqual(Object.keys(admin.projects[0]).sort(),['active','class','createdBy','id','modified','name','notes']);
  assert.deepEqual(admin.classes,['AVTF1']);assert.deepEqual(admin.firmware,[]);
  const checkedIn=c.run('checkInItem',['00123']);assert.equal(checkedIn.record.out,false);
  assert.equal(c.state.Log[1].Device,'dashboard');assert.ok(c.run('snapshot',[],'station').dataVer>ver,'a dashboard check-in reaches the station');
});
test('scans are never refused for unknown or archived items, and a bad clock falls back to server time',()=>{
  const c=client(), item=add(c);c.run('setArchived',['items',item.key,true]);
  assert.equal(c.run('event',[],'station',{requestId:'archived-scan-1',barcode:'00123',action:'checkout',person:'A',class:'X',ts:'bad'}).ok,true);
  assert.equal(c.state.Log[0].Timestamp,now);
  assert.equal(c.run('event',[],'station',{requestId:'unknown-scan-1',barcode:'weird code/1',action:'checkout'}).ok,true);
  const unknown=c.state.Items.find(r=>r.Barcode==='weird code/1');assert.equal(unknown.Name,'Unknown item');assert.ok(unknown.ID);
  // The editor can then name it without changing the odd barcode, but cannot type a new odd one.
  const rec=c.run('getAdminData').items.find(r=>r.barcode==='weird code/1');
  assert.equal(c.run('saveRecord',['items',rec.id,rec.modified,{name:'Tripod',barcode:'weird code/1'},null,'']).ok,true);
  assert.equal(c.run('saveRecord',['items',null,null,{name:'Bad',barcode:'no spaces!'},null,'']).ok,false);
});
test('station project endpoint, no-op edits, archive rules and category cleanup',()=>{
  const c=client();
  assert.deepEqual(c.run('project',[],'station',{requestId:'project-0001',name:' Short  film ',class:'AVTF1',by:'Ada'}),{ok:true});
  assert.equal(c.state.Projects[0].Project,'Short film');assert.equal(c.state.Projects[0]['Created by'],'Ada, station');
  const receipts=c.state._Receipts.length;
  assert.deepEqual(c.run('project',[],'station',{requestId:'project-0002',name:'short FILM'}),{ok:true});
  assert.equal(c.state.Projects.length,1);assert.equal(c.state._Receipts.length,receipts,'a no-op writes nothing');
  const p=c.run('getAdminData').projects[0];
  assert.equal(c.run('setArchived',['projects',p.id,true]).ok,true);
  assert.deepEqual(c.run('project',[],'station',{requestId:'project-0003',name:'Short film'}),{ok:true});
  assert.equal(c.run('getAdminData').projects[0].active,true);
  assert.equal(c.run('project',[],'station',{requestId:'project-0004',name:''}).ok,false);
  const a=add(c), same=c.run('saveRecord',['items',a.key,a.modified,{name:'Camera',barcode:'00123'},null,'']);
  assert.equal(same.modified,a.modified,'saving without changes keeps the revision');
  assert.equal(c.run('setArchived',['items',a.key,false]).modified,a.modified,'restoring an active record is a no-op');
  assert.equal(c.run('setArchived',['items','I-missing',true]).code,'gone');
  const many=c.run('setArchivedMany',['items',[a.key,'I-missing'],true]);assert.deepEqual(many.results.map(r=>r.ok),[true,false]);
  c.run('saveStudents',['X',['Ada']]);const s1=c.run('getAdminData').students[0];c.run('setArchived',['students',s1.id,true]);
  c.run('saveStudents',['X',['ada']]);assert.equal(c.run('setArchived',['students',s1.id,false]).ok,false,'restore cannot create a duplicate');
  const cats=c.run('saveCategories',[[{code:'cam',label:' Cameras '},{code:'cam',label:'Again'},{code:'',label:'x'},{code:'AUD',label:'Audio'}]]);
  assert.deepEqual(cats.categories,[{code:'CAM',label:'Cameras'},{code:'AUD',label:'Audio'}]);
  assert.equal(c.run('saveCategories',[[{code:'A-B',label:'x'}]]).ok,false);
  assert.match(c.state.Changes.find(r=>r.Action==='create'&&r.Table==='items').Details,/Barcode: "00123"/);
});
test('Rev D metrics keep the battery and parts columns; an S3 row leaves them out',()=>{
  const c=client();
  c.run('metrics',[],'station',{requestId:'metrics-revd-0001',device:'80F1B2D5F47A',heap_free:1,battery:62,battery_v:3.912,battery_state:'On battery',low_power:false,camera:'none',orientation:'Portrait',token:'NEVER_PERSIST',junk:'x'});
  c.run('metrics',[],'station',{requestId:'metrics-s3-0001',device:'F8C3DBA172E0',heap_free:2});
  const [revd,s3]=c.state.Metrics;
  assert.equal(revd.battery,62);assert.equal(revd.battery_v,3.912);assert.equal(revd.battery_state,'On battery');
  assert.equal(revd.low_power,false);assert.equal(revd.orientation,'Portrait');
  assert.equal('junk' in revd,false);assert.equal('token' in revd,false);
  assert.equal('battery' in s3,false);
});

test('receipt digests accept legacy retries and compact legacy fingerprints on write',()=>{
  const state=emptyState(), req={method:'saveStudents',args:['A',['Ann']],requestId:'legacy-id'};
  const invoke=(s,r)=>execute(s,r,'editor','test',now);
  const first=invoke(state,req);
  assert.match(first.state._Receipts[0].Fingerprint,/^h:[0-9a-f]{28}$/);
  first.state._Receipts[0].Fingerprint=JSON.stringify(req);
  const retry=invoke(first.state,{...req,wantCache:true});
  assert.equal(retry.write,false);assert.deepEqual(retry.result,first.result);
  const different={...req,args:['A',['Beth']]};
  assert.equal(invoke(first.state,different).result.code,'conflict');
  const second=invoke(first.state,{...different,requestId:'another-id'});
  assert.match(second.state._Receipts[0].Fingerprint,/^h:/);
  assert.equal(invoke(second.state,different).result.code,'conflict');
  assert.deepEqual(invoke(second.state,req).result,first.result);
});

test('photo data has its own capacity budget',()=>{
  const c=client();
  c.state._Assets.push({Hash:'large',Part:0,Data:'a'.repeat(1200001)});
  assert.equal(add(c).ok,true);
  c.state._Assets.push({Hash:'large',Part:1,Data:'b'.repeat(2300000)});
  const result=add(c,'002');assert.equal(result.code,'capacity');assert.match(result.error,/Photo storage/);
});
