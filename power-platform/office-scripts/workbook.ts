// Build prepends engine.ts. Paste the generated StationWorkbook.ts into Excel Automate.
// The flow supplies role/actor from trusted configuration, never from requestJson.
function main(workbook: ExcelScript.Workbook, requestJson: string, role: string, actor: string): string {
  const request = JSON.parse(requestJson) as Obj;
  if (!actor || !['viewer','editor','station','maintenance'].includes(role)) throw new Error('Trusted role and actor required.');
  if (role === 'maintenance' && request.method === 'setup') {
    if (workbook.getWorksheet('_System')) throw new Error('Already initialized. Use reconcile, never setup again.');
    for (const name of [...TABLES.filter(t => !t.startsWith('_')),'_System','_Journal']) {
      if (workbook.getWorksheet(name)?.getUsedRange()) throw new Error('Setup requires empty reserved worksheets: '+name);
    }
    projectState(workbook,emptyState());
    sheet(workbook,'_Journal').setVisibility(ExcelScript.SheetVisibility.hidden);
    return JSON.stringify({ok:true,message:'Workbook initialized. Add data, then run reconcile.'});
  }
  if (!workbook.getWorksheet('_System')) throw new Error('Run setup on an empty workbook first.');
  const journal = sheet(workbook,'_Journal');
  // READY is written only after the entire journal. Replaying is idempotent.
  if (journal.getRange('B1').getText() === 'READY') {
    const pending = JSON.parse(readChunks(journal)) as State;
    projectState(workbook,pending);
    journal.getRange('B1').setValue('');
  }
  const state = readState(workbook);
  const outcome = execute(state,request,role,actor,new Date().toISOString());
  const response = JSON.stringify(outcome.result);
  if (response.length > CAPACITY) throw new Error('Response capacity exceeded. Reduce the requested image batch.');
  if (outcome.write) {
    writeChunks(journal,JSON.stringify(outcome.state));
    journal.getRange('B1').setValue('READY');
    // Only tables whose rows changed are rewritten; a replay after interruption rewrites all.
    projectState(workbook,outcome.state,state);
    journal.getRange('B1').setValue('');
  }
  return response;
}
function sheet(w: ExcelScript.Workbook, name: string): ExcelScript.Worksheet { return w.getWorksheet(name) || w.addWorksheet(name); }
function readChunks(ws: ExcelScript.Worksheet): string {
  const used = ws.getRange('A:A').getUsedRange(true);
  if (!used) return '';
  return used.getValues().map(r => String(r[0])).join('');
}
function writeChunks(ws: ExcelScript.Worksheet, text: string): void {
  ws.getUsedRange()?.clear(ExcelScript.ClearApplyTo.contents);
  const parts: string[][] = []; for (let i=0;i<text.length;i+=30000) parts.push([String(safeCell(text.slice(i,i+30000)))]);
  if (parts.length) { const range=ws.getRangeByIndexes(0,0,parts.length,1);range.setNumberFormat('@');range.setValues(parts); }
  ws.setVisibility(ExcelScript.SheetVisibility.hidden);
}
function readState(w: ExcelScript.Workbook): State {
  const state=emptyState(); const internal=JSON.parse(readChunks(sheet(w,'_System'))) as State;
  TABLES.filter(t => t.startsWith('_')).forEach(t => { state[t]=internal[t] || []; });
  for (const t of TABLES.filter(name => !name.startsWith('_'))) {
    const table=w.getTable('Station_'+t); if (!table) throw new Error('Missing table Station_'+t+'. Restore the workbook structure.');
    const headers=table.getHeaderRowRange().getValues()[0].map(v => String(v));
    if (HEADERS[t].some(h => !headers.includes(h))) throw new Error('Missing required column in '+t);
    if (!table.getRowCount()) continue;
    const values=table.getRangeBetweenHeaderAndTotal().getValues();
    state[t]=values.filter(row => row.some(v => v !== '')).map(row => {
      const r: Obj={};headers.forEach((h,i) => { r[h]=row[i]; });return r;
    });
  }
  return state;
}
function safeCell(v: Value | undefined): string | number | boolean {
  if (typeof v === 'number' || typeof v === 'boolean') return v;
  const value=v === undefined || v === null ? '' : String(v);
  if (value.length > 30000) throw new Error('Cell capacity exceeded.');
  // Excel strips the text prefix; the stored value stays literal, including leading zeros.
  return /^[=+\-@']/.test(value) ? "'"+value : value;
}
function projectState(w: ExcelScript.Workbook, s: State, before?: State): void {
  // Validate sizes before the first visible write. Unknown user columns are retained.
  for (const t of TABLES.filter(name => !name.startsWith('_'))) s[t].forEach(r => Object.keys(r).forEach(k => { safeCell(r[k]); }));
  for (const t of TABLES.filter(name => !name.startsWith('_'))) {
    const ws=sheet(w,t), existing=w.getTable('Station_'+t);
    if (before && existing && JSON.stringify(before[t]) === JSON.stringify(s[t])) continue;
    const headers=HEADERS[t].slice();s[t].forEach(r => Object.keys(r).forEach(k => { if (!headers.includes(k)) headers.push(k); }));
    if (existing) existing.delete();
    ws.getUsedRange()?.clear(ExcelScript.ClearApplyTo.contents);
    const values:(string|number|boolean)[][]=[headers,...s[t].map(r => headers.map(h => safeCell(r[h])))];
    const range=ws.getRangeByIndexes(0,0,values.length,headers.length);range.setNumberFormat('@');range.setValues(values);
    ws.addTable(range,true).setName('Station_'+t);
    ws.getFreezePanes().freezeRows(1);
  }
  const internal: State={};TABLES.filter(t => t.startsWith('_')).forEach(t => { internal[t]=s[t]; });
  writeChunks(sheet(w,'_System'),JSON.stringify(internal));
}
