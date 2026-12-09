// Build prepends engine.ts. Paste the generated StationWorkbook.ts into Excel Automate.
// The flow supplies role/actor from trusted configuration, never from requestJson.
function main(workbook: ExcelScript.Workbook, requestJson: string, role: string, actor: string): string {
  const request = JSON.parse(requestJson) as Obj;
  if (!actor || !['viewer','editor','station','maintenance'].includes(role)) throw new Error('Trusted role and actor required.');
  if (role === 'maintenance' && request.method === 'setup') {
    if (workbook.getWorksheet('_System')) throw new Error('Already initialized. Use reconcile, never setup again.');
    for (const name of [...TABLES.filter(t => !t.startsWith('_')),'_System','_Journal','_Photos']) {
      if (workbook.getWorksheet(name)?.getUsedRange()) throw new Error('Setup requires empty reserved worksheets: '+name);
    }
    projectState(workbook,emptyState());
    sheet(workbook,'_Journal').setVisibility(ExcelScript.SheetVisibility.hidden);
    const result = {ok:true,message:'Workbook initialized. Add data, then run reconcile.'};
    return JSON.stringify(request.wantCache === true ? {result:JSON.stringify(result),cache:cachePayload(emptyState())} : result);
  }
  const internalSheet = workbook.getWorksheet('_System');
  if (!internalSheet) throw new Error('Run setup on an empty workbook first.');
  const journal = sheet(workbook,'_Journal');
  // READY is written only after the entire journal. Replaying is idempotent.
  if (journal.getRange('B1').getText() === 'READY') {
    const pending = JSON.parse(readChunks(journal)) as State;
    const legacyJournal = Boolean(pending._Assets);
    if (legacyJournal) { migratePhotos(workbook,pending); compactReceipts(pending); }
    projectState(workbook,pending);
    journal.getRange('B1').setValue('');
    if (legacyJournal) journal.getUsedRange()?.clear(ExcelScript.ClearApplyTo.contents);
  }
  const internal = JSON.parse(readChunks(internalSheet)) as State;
  if (internal._Assets) {
    migratePhotos(workbook,internal);
    compactReceipts(internal);
    writeChunks(internalSheet,JSON.stringify(internal));
  }
  const method = str(role === 'station' ? request.type : request.method);
  const seed = role === 'maintenance' && method === 'cache';
  const options = obj(arr(request.args)[0]);
  const allPhotos = seed && options.photos === 'all';
  const loadPhotos = allPhotos || (authorized(role,method) && ['getItemImage','getItemImages','image','saveRecord','saveItems'].includes(method));
  const state = readState(workbook,internal,method);
  if (loadPhotos) {
    const hashes = new Set(state.Items.map(r => str(r.ImageHash)));
    state._Assets = readPhotos(workbook).filter(r => hashes.has(str(r.Hash)));
  }
  const outcome = seed ? {state,result:{ok:true},write:false} : execute(state,request,role,actor,new Date().toISOString());
  const wrapped = seed || request.wantCache === true;
  // Wrapped replies carry the result as JSON text: the Executor flow hands it to its callers as
  // their `result` string unchanged (a flow expression cannot JSON-encode a bare string result).
  const envelope: Obj = {result:JSON.stringify(outcome.result)};
  const photosChanged = outcome.write && loadPhotos && JSON.stringify(state._Assets) !== JSON.stringify(outcome.state._Assets);
  if (seed || (wrapped && outcome.write)) {
    const cache = cachePayload(outcome.state,outcome.write && method === 'metrics');
    envelope.cache = cache;
    if (allPhotos || photosChanged) {
      const current = outcome.state.Items.filter(r => str(r.ImageHash));
      const old = new Set(state.Items.map(r => str(r.ImageHash)));
      const present = new Set(current.map(r => str(r.ImageHash)));
      const set: Obj[] = [];
      const photos: Obj = {set,removed:allPhotos ? [] : state.Items.map(r => str(r.ImageHash)).filter(h => h && !present.has(h))};
      cache.photos = photos;
      const offset = allPhotos ? Number(options.offset || 0) : 0;
      if (!Number.isSafeInteger(offset) || offset < 0) return JSON.stringify({result:JSON.stringify(fail('Invalid photo offset.'))});
      if (allPhotos) photos.nextOffset = null;
      for (let i = offset; i < current.length; i++) {
        const row = current[i], hash = str(row.ImageHash), barcode = str(row.Barcode);
        if (!allPhotos && old.has(hash)) continue;
        set.push({barcode,hash,jpg:image(outcome.state,barcode)});
        if (allPhotos && JSON.stringify(envelope).length + 16 > CAPACITY) {
          set.pop();
          if (i === offset) return JSON.stringify({result:JSON.stringify(fail('Photo cannot fit beside the read cache.','capacity'))});
          photos.nextOffset = i; break;
        }
      }
    }
  }
  const response = JSON.stringify(wrapped ? envelope : outcome.result);
  if (response.length > CAPACITY) {
    const error = fail('Response capacity exceeded. Reduce the request size.','capacity');
    return JSON.stringify(wrapped ? {result:JSON.stringify(error)} : error);
  }
  if (outcome.write) {
    let obsolete: Obj[] = [];
    if (photosChanged) {
      // Keep the committed hashes readable until READY makes the new references durable.
      const newHashes = new Set(outcome.state._Assets.map(r => str(r.Hash)));
      obsolete = state._Assets.filter(r => !newHashes.has(str(r.Hash)));
      writePhotos(workbook,obsolete.concat(outcome.state._Assets));
    }
    writeChunks(journal,JSON.stringify(withoutAssets(outcome.state)));
    journal.getRange('B1').setValue('READY');
    projectState(workbook,outcome.state,state);
    if (obsolete.length) writePhotos(workbook,outcome.state._Assets);
    journal.getRange('B1').setValue('');
  }
  return response;
}
function cachePayload(s: State, projectedMetrics = false): Obj {
  const dash = dashboard(s);
  // Excel projects all rows with the same columns, including optional telemetry fields.
  if (projectedMetrics && dash.station) {
    const latest = obj(dash.station), station: Obj = {};
    const keys = HEADERS.Metrics.slice();
    s.Metrics.forEach(r => Object.keys(r).forEach(k => { if (!keys.includes(k)) keys.push(k); }));
    keys.forEach(k => { station[k] = latest[k] ?? ''; });
    dash.station = station;
  }
  return {dataVer:version(s),snapshot:JSON.stringify(snapshot(s)),dashboard:JSON.stringify(dash)};
}
function readPhotos(w: ExcelScript.Workbook): Obj[] {
  // Explicit checks, no optional chaining on API calls: Excel's script runtime failed on
  // `getUsedRange(true)?.getValues()` ("getValues is not a function"). Same pattern as readChunks.
  const ws = w.getWorksheet('_Photos');
  if (!ws) return [];
  const used = ws.getRange('A:C').getUsedRange(true);
  if (!used) return [];
  const rows = used.getValues();
  return rows.slice(1).filter(r => r[0] !== '').map(r => ({Hash:r[0],Part:r[1],Data:r[2]}));
}
function writePhotos(w: ExcelScript.Workbook, assets: Obj[]): void {
  const ws = sheet(w,'_Photos');
  const rows = [HEADERS._Assets,...assets.map(r => HEADERS._Assets.map(k => safeCell(r[k])))];
  replaceRows(ws,rows,3);
}
function migratePhotos(w: ExcelScript.Workbook, legacy: State): void {
  if (legacy._Assets.length) {
    const parts = new Map<string,Obj>();
    readPhotos(w).concat(legacy._Assets).forEach(r => parts.set(JSON.stringify([r.Hash,Number(r.Part)]),r));
    const rows: Obj[] = [];
    parts.forEach(r => { rows.push(r); });
    writePhotos(w,rows);
  }
  delete legacy._Assets;
}
function sheet(w: ExcelScript.Workbook, name: string): ExcelScript.Worksheet { return w.getWorksheet(name) || w.addWorksheet(name); }
function readChunks(ws: ExcelScript.Worksheet): string {
  const used = ws.getRange('A:A').getUsedRange(true);
  if (!used) return '';
  return used.getValues().map(r => String(r[0])).join('');
}
function writeChunks(ws: ExcelScript.Worksheet, text: string): void {
  const parts: string[][] = []; for (let i=0;i<text.length;i+=30000) parts.push([String(safeCell(text.slice(i,i+30000)))]);
  replaceRows(ws,parts,1);
}
function replaceRows(ws: ExcelScript.Worksheet, rows: (string|number|boolean)[][], width: number): void {
  // Replace the old tail in the same setValues call. Never clear the only durable copy first.
  const used = ws.getRange(width === 1 ? 'A:A' : 'A:C').getUsedRange(true);
  const oldHeight = used ? used.getRowCount() : 0;
  while (rows.length < oldHeight) rows.push(Array<string>(width).fill(''));
  ws.setVisibility(ExcelScript.SheetVisibility.hidden);
  const range = ws.getRangeByIndexes(0,0,rows.length,width);
  range.setNumberFormat('@'); range.setValues(rows);
}
function readState(w: ExcelScript.Workbook, internal: State, method: string): State {
  const state = {...emptyState(),...internal};
  const reads: {[key:string]:string[]} = {
    snapshot:['Items','Roster','Projects'], getDashboard:['Items','Log','Metrics'],
    cache:['Items','Roster','Projects','Log','Metrics'], getAdminData:['Items','Roster','Projects','Categories'],
    getItemImage:['Items'], getItemImages:['Items'], image:['Items']
  };
  const tables = Object.keys(reads).includes(method) ? reads[method] : TABLES.filter(name => !name.startsWith('_'));
  for (const t of tables) {
    const table=w.getTable('Station_'+t); if (!table) throw new Error('Missing table Station_'+t+'. Restore the workbook structure.');
    const [header,...values] = table.getHeaderRowRange().getResizedRange(table.getRowCount(),0).getValues();
    const headers = header.map(v => String(v));
    if (HEADERS[t].some(h => !headers.includes(h))) throw new Error('Missing required column in '+t);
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
    if (before && JSON.stringify(before[t]) === JSON.stringify(s[t])) continue;
    const ws=sheet(w,t), existing=w.getTable('Station_'+t);
    const headers=HEADERS[t].slice();s[t].forEach(r => Object.keys(r).forEach(k => { if (!headers.includes(k)) headers.push(k); }));
    if (existing) existing.delete();
    ws.getUsedRange()?.clear(ExcelScript.ClearApplyTo.contents);
    const values:(string|number|boolean)[][]=[headers,...s[t].map(r => headers.map(h => safeCell(r[h])))];
    const range=ws.getRangeByIndexes(0,0,values.length,headers.length);range.setNumberFormat('@');range.setValues(values);
    ws.addTable(range,true).setName('Station_'+t);
    ws.getFreezePanes().freezeRows(1);
  }
  const internal: State={};TABLES.filter(t => t.startsWith('_') && t !== '_Assets').forEach(t => { internal[t]=s[t]; });
  writeChunks(sheet(w,'_System'),JSON.stringify(internal));
}
