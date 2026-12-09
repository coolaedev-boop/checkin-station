import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import {stripTypeScriptTypes} from 'node:module';
const code=stripTypeScriptTypes(fs.readFileSync(new URL('../office-scripts/StationWorkbook.ts',import.meta.url),'utf8'));
// Narrow Excel API fake: simulates worksheet/table contents and literal text prefixes.
class Range {
  constructor(ws,r,c,n,m){Object.assign(this,{ws,r,c,n,m});}
  getRowCount(){return this.n;}
  getResizedRange(rows,cols){return new Range(this.ws,this.r,this.c,this.n+rows,this.m+cols); }
  getValues(){(this.ws.book.reads ||= []).push(this.ws.name);return Array.from({length:this.n},(_,r)=>Array.from({length:this.m},(_,c)=>this.ws.cells[this.r+r]?.[this.c+c] ?? ''));}
  getText(){return String(this.getValues()[0][0]);}
  setNumberFormat(){return this;}
  setValues(rows){
    if(this.ws.book.failOn===this.ws.name){this.ws.book.failOn='';throw new Error('Injected workbook write failure');}
    rows.forEach((row,r)=>row.forEach((v,c)=>{(this.ws.cells[this.r+r] ||= [])[this.c+c]=typeof v==='string'&&v.startsWith("'")?v.slice(1):v;}));
  }
  setValue(v){this.setValues([[v]]);}
  clear(){for(let r=this.r;r<this.r+this.n;r++)for(let c=this.c;c<this.c+this.m;c++)if(this.ws.cells[r])this.ws.cells[r][c]='';}
  getUsedRange(){const rows=this.ws.cells.map(row=>Array.from({length:this.m},(_,k)=>row[this.c+k]??'').some(v=>v!==''));let n=rows.length;while(n&&!rows[n-1])n--;return n?new Range(this.ws,0,this.c,n,this.m):undefined;}
}
class Sheet {
  constructor(book,name){Object.assign(this,{book,name,cells:[]});}
  getRange(ref){if(ref==='B1')return new Range(this,0,1,1,1);const m=/^A:([A-Z])$/.exec(ref);return new Range(this,0,0,1048576,m?m[1].charCodeAt(0)-64:1);}
  getRangeByIndexes(r,c,n,m){return new Range(this,r,c,n,m);}
  getUsedRange(){return this.cells.length?new Range(this,0,0,this.cells.length,Math.max(...this.cells.map(r=>r.length))):undefined;}
  setVisibility(){}
  getFreezePanes(){return{freezeRows(){}};}
  addTable(range){const table={name:'',ws:this,range,
    setName:name=>{table.name=name;this.book.tables[name]=table;},
    delete:()=>delete this.book.tables[table.name],
    getHeaderRowRange:()=>new Range(this,0,0,1,range.m),
    getRowCount:()=>range.n-1,
    getRangeBetweenHeaderAndTotal:()=>new Range(this,1,0,range.n-1,range.m)};return table;}
}
function book(){return {sheets:{},tables:{},failOn:'',getWorksheet(n){(this.access ||= []).push(n);return this.sheets[n];},addWorksheet(n){return this.sheets[n]=new Sheet(this,n);},getTable(n){return this.tables[n];}};}
const ctx=vm.createContext({ExcelScript:{SheetVisibility:{hidden:'hidden'},ClearApplyTo:{contents:'contents'}},console});
vm.runInContext(code,ctx);
function run(b,req,role='editor'){
  const out=JSON.parse(ctx.main(b,JSON.stringify(req),role,'owner'));
  // Wrapped replies carry the result as JSON text (what the Executor passes on unchanged).
  if((req.wantCache===true||(role==='maintenance'&&req.method==='cache'))&&out&&typeof out==='object'){assert.equal(typeof out.result,'string');out.result=JSON.parse(out.result);}
  return out;
}
function setup(b){run(b,{method:'setup'},'maintenance');}
const request={method:'saveRecord',requestId:'durable-request-123',args:['items',null,null,{barcode:'00123',name:'=HYPERLINK("bad")',notes:'+literal'},null,'']};
test('workbook setup, literal formula-like strings, leading zeros and replay after interrupted projection',()=>{
  const b=book();setup(b);b.failOn='Changes'; // Items is already rewritten when this fails
  assert.throws(()=>run(b,request),/Injected/);
  assert.equal(b.sheets._Journal.getRange('B1').getText(),'READY');
  const result=run(b,request);assert.equal(result.ok,true);
  assert.equal(b.sheets._Journal.getRange('B1').getText(),'');
  const data=run(b,{method:'getAdminData'});
  assert.equal(data.items.length,1);assert.equal(data.items[0].barcode,'00123');assert.equal(data.items[0].name,'=HYPERLINK("bad")');
  assert.equal(data.items[0].notes,'+literal');assert.equal(b.tables.Station_Changes.getRowCount(),1);
});
test('failed journal write never projects visible mutations',()=>{
  const b=book();setup(b);b.failOn='_Journal';
  assert.throws(()=>run(b,request),/Injected/);assert.equal(b.tables.Station_Items.getRowCount(),0);
  assert.equal(run(b,request).ok,true);assert.equal(b.tables.Station_Items.getRowCount(),1);
});
test('setup refuses to overwrite existing workbook and role authorization survives wrapper',()=>{
  const b=book();setup(b);assert.throws(()=>setup(b),/Already initialized/);
  assert.equal(run(b,request,'viewer').code,'forbidden');assert.equal(b.tables.Station_Items.getRowCount(),0);
});

test('an edit rewrites only the tables it changed, and hand-typed rows round-trip after reconcile',()=>{
  const b=book();setup(b);run(b,request);
  const log=b.tables.Station_Log, items=b.tables.Station_Items;
  run(b,{method:'saveCategories',requestId:'categories-request-1',args:[[{code:'CAM',label:'Cameras'}]]});
  assert.equal(b.tables.Station_Log,log);assert.equal(b.tables.Station_Items,items);assert.equal(b.tables.Station_Categories.getRowCount(),1);
  // Someone types a student straight into Excel (no ID, no Modified) while the flows are paused.
  const roster=b.sheets.Roster;roster.cells[1]=['','AVTF1','0042 Ada','',''];
  const range=roster.getRangeByIndexes(0,0,2,5);delete b.tables.Station_Roster;roster.addTable(range,true).setName('Station_Roster');
  assert.equal(run(b,{method:'reconcile',requestId:'reconcile-hand-edit-1'},'maintenance').ok,true);
  const student=run(b,{method:'getAdminData'}).students[0];
  assert.match(student.id,/^S-/);assert.ok(student.modified);assert.equal(student.name,'0042 Ada');
  assert.deepEqual(run(b,{type:'snapshot',device:'esp32'},'station').roster,[{class:'AVTF1',people:['0042 Ada']}]);
});

const jpg=Buffer.from([255,216,255,192,0,11,8,0,120,0,120,1,1,17,0,255,218,0,2,255,217]).toString('base64');
const withPhoto={...request,args:[...request.args.slice(0,4),jpg,'']};
function contents(ws){return JSON.parse(ctx.readChunks(ws));}
function checkCache(b,cache){
  const snapshot=run(b,{type:'snapshot'},'station');
  assert.equal(cache.snapshot,JSON.stringify(snapshot));
  assert.equal(cache.dashboard,JSON.stringify(run(b,{method:'getDashboard'},'viewer')));
  assert.equal(cache.dataVer,snapshot.dataVer);
}
test('photo staging, cache deltas, no-write envelopes and recovery before READY',()=>{
  const b=book();setup(b);
  const {result,cache}=run(b,{...withPhoto,wantCache:true});
  const hash=result.record.imageHash;
  checkCache(b,cache);assert.deepEqual(cache.photos,{set:[{barcode:'00123',hash,jpg}],removed:[]});
  assert.deepEqual(b.sheets._Photos.cells,[['Hash','Part','Data'],[hash,0,jpg]]);
  for(const ws of [b.sheets._Journal,b.sheets._System]) {
    assert.equal(contents(ws)._Assets,undefined);assert.ok(!ctx.readChunks(ws).includes(jpg));
  }
  const plainRetry=run(b,withPhoto);assert.deepEqual(plainRetry,result);
  assert.deepEqual(run(b,{...withPhoto,wantCache:true}),{result});
  const removal={...withPhoto,requestId:'remove-photo-123',args:['items',result.key,result.modified,request.args[3],'',''],wantCache:true};
  b.failOn='_Journal';assert.throws(()=>run(b,removal),/Injected/);
  assert.equal(run(b,{type:'image',barcode:'00123'},'station').jpg,jpg);
  assert.deepEqual(run(b,removal).cache.photos,{set:[],removed:[hash]});
  assert.equal(run(b,{type:'image',barcode:'00123'},'station').code,'gone');
});
test('cache seed is maintenance only and ordinary reads never open photo storage',()=>{
  const b=book();setup(b);run(b,withPhoto);b.access=[];
  for(const [role,req] of [['maintenance',{method:'cache'}],['viewer',{method:'getDashboard'}],['station',{type:'snapshot'}],['editor',{method:'getAdminData'}]]){
    run(b,req,role);
  }
  assert.ok(!b.access.includes('_Photos'));
  const seed=run(b,{method:'cache'},'maintenance');assert.deepEqual(seed.result,{ok:true});checkCache(b,seed.cache);
  assert.equal(run(b,{method:'cache',args:[{photos:'all'}]},'viewer').code,'forbidden');
  for(const [i,extra] of [{battery:80},{}].entries()){
    const telemetry=run(b,{type:'metrics',requestId:'cache-metrics-'+i,...extra,wantCache:true},'station');
    checkCache(b,telemetry.cache);assert.ok(telemetry.cache.dataVer>seed.cache.dataVer);
  }
  assert.ok(!b.access.includes('_Photos'));
});
test('legacy photo migration survives interruption and old READY journal replay',()=>{
  for(const fromJournal of [false,true]){
    const b=book();setup(b);const result=run(b,request);
    const assets=['+abc','/xyz','=end'].map((Data,Part)=>({Hash:'legacy',Part,Data}));
    if(fromJournal){
      const pending=contents(b.sheets._Journal);
      pending.Items[0].ImageHash='legacy';pending._Assets=assets;
      ctx.writeChunks(b.sheets._Journal,JSON.stringify(pending));b.sheets._Journal.getRange('B1').setValue('READY');
    }else{
      const internal=contents(b.sheets._System);internal._Assets=assets;
      ctx.writeChunks(b.sheets._System,JSON.stringify(internal));
      const items=b.sheets.Items;items.cells[1][items.cells[0].indexOf('ImageHash')]='legacy';
    }
    b.failOn='_System';assert.throws(()=>run(b,{method:'getDashboard'}),/Injected/);
    run(b,{method:'getDashboard'});
    assert.equal(contents(b.sheets._System)._Assets,undefined);
    assert.equal(b.sheets._Photos.cells.length,4);
    assert.equal(run(b,{type:'image',barcode:result.record.barcode},'station').jpg,'+abc/xyz=end');
  }
});
test('large batches return a bounded subset and photo cache offsets cover all items',()=>{
  const b=book();setup(b);
  const large=Buffer.concat([Buffer.from(jpg,'base64').subarray(0,-2),Buffer.alloc(49000,253),Buffer.from([255,217])]).toString('base64');
  const items=Array.from({length:20},(_,i)=>({record:{barcode:'P'+i,name:'Camera'},image:large}));
  const added=run(b,{method:'saveItems',args:[items],requestId:'large-batch'});
  assert.equal(added.results.filter(r=>r.ok).length,20);
  const queries=added.results.map(r=>({barcode:r.record.barcode,hash:r.record.imageHash}));
  const batch=run(b,{method:'getItemImages',args:[queries]});
  assert.ok(Object.keys(batch).length>0 && Object.keys(batch).length<20);
  assert.ok(JSON.stringify(batch).length<=1200000);
  const seen=[];let offset=0;
  do{
    const page=run(b,{method:'cache',args:[{photos:'all',offset}]},'maintenance');
    assert.ok(JSON.stringify(page).length<=1200000);
    for(const r of page.cache.photos.set){assert.equal(r.jpg,large);seen.push(r.barcode);}
    const next=page.cache.photos.nextOffset;assert.ok(next===null || next>offset);offset=next;
  }while(offset!==null);
  assert.deepEqual(seen,items.map(x=>x.record.barcode));
});

test('a snapshot reads each required visible table once',()=>{
  const b=book();setup(b);run(b,request);b.reads=[];
  run(b,{type:'snapshot'},'station');
  assert.deepEqual(b.reads.filter(name=>!name.startsWith('_')).sort(),['Items','Projects','Roster']);
});
