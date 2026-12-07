import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import {stripTypeScriptTypes} from 'node:module';
const code=stripTypeScriptTypes(fs.readFileSync(new URL('../office-scripts/StationWorkbook.ts',import.meta.url),'utf8'));
// Narrow Excel API fake: simulates worksheet/table contents and literal text prefixes.
class Range {
  constructor(ws,r,c,n,m){Object.assign(this,{ws,r,c,n,m});}
  getValues(){return Array.from({length:this.n},(_,r)=>Array.from({length:this.m},(_,c)=>this.ws.cells[this.r+r]?.[this.c+c] ?? ''));}
  getText(){return String(this.getValues()[0][0]);}
  setNumberFormat(){return this;}
  setValues(rows){
    if(this.ws.book.failOn===this.ws.name){this.ws.book.failOn='';throw new Error('Injected workbook write failure');}
    rows.forEach((row,r)=>row.forEach((v,c)=>{(this.ws.cells[this.r+r] ||= [])[this.c+c]=typeof v==='string'&&v.startsWith("'")?v.slice(1):v;}));
  }
  setValue(v){this.setValues([[v]]);}
  clear(){for(let r=this.r;r<this.r+this.n;r++)for(let c=this.c;c<this.c+this.m;c++)if(this.ws.cells[r])this.ws.cells[r][c]='';}
  getUsedRange(){const rows=this.ws.cells.map(row=>row[this.c]??'');let n=rows.length;while(n&&!rows[n-1])n--;return n?new Range(this.ws,0,this.c,n,1):undefined;}
}
class Sheet {
  constructor(book,name){Object.assign(this,{book,name,cells:[]});}
  getRange(ref){return ref==='B1'?new Range(this,0,1,1,1):new Range(this,0,0,1048576,1);}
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
function book(){return {sheets:{},tables:{},failOn:'',getWorksheet(n){return this.sheets[n];},addWorksheet(n){return this.sheets[n]=new Sheet(this,n);},getTable(n){return this.tables[n];}};}
const ctx=vm.createContext({ExcelScript:{SheetVisibility:{hidden:'hidden'},ClearApplyTo:{contents:'contents'}},console});
vm.runInContext(code,ctx);
function run(b,req,role='editor'){return JSON.parse(ctx.main(b,JSON.stringify(req),role,'owner'));}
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
