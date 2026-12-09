// Pure application engine. Also bundled into StationWorkbook.ts for Excel.
export type Value = string | number | boolean | null | Obj | Value[];
export interface Obj { [key: string]: Value; }
export interface State { [table: string]: Obj[]; }
export const TABLES = ['Items', 'Roster', 'Projects', 'Log', 'Metrics', 'Categories', 'Changes', 'ArchiveLog', '_Meta', '_Receipts', '_Assets'];
export const HEADERS: { [table: string]: string[] } = {
  Items: ['ID','Barcode','Name','Status','Holder','Updated','Description','Notes','ImageHash','Active','Modified'],
  Roster: ['ID','Class','Name','Active','Modified'],
  Projects: ['ID','Project','Class','Notes','Created by','Active','Modified'],
  Log: ['Timestamp','Action','Barcode','Item','Class','Person','Device','Project','RequestId'],
  Metrics: ['Timestamp','device','uptime_s','heap_free','heap_min','heap_max_alloc','heap_total','psram_free','psram_total','temp_c','rssi','cpu_mhz','reset_reason','pending','fw_version','ota_state'],
  Categories: ['Code','Label'], Changes: ['Timestamp','Editor','Table','Key','Action','Details'],
  ArchiveLog: ['Archive','Timestamp','Action','Barcode','Item','Class','Person','Device','Project','RequestId'],
  _Meta: ['Key','Value'], _Receipts: ['Key','Fingerprint','Result'], _Assets: ['Hash','Part','Data']
};
export const METRICS_EXTRA = ['battery','battery_v','battery_state','battery_health','battery_cycles','battery_min_left','battery_hours','low_power','haptics','camera','motion','orientation'];
export function obj(v: Value | undefined): Obj { return v && typeof v === 'object' && !Array.isArray(v) ? v : {}; }
export function arr(v: Value | undefined): Value[] { return Array.isArray(v) ? v : []; }
export function str(v: Value | undefined): string { return v === undefined || v === null ? '' : String(v).trim(); }
export function active(v: Value | undefined): boolean { return !/^(false|no|0)$/i.test(str(v)); }
function clean(v: Value | undefined): string { return str(v).replace(/\s+/g, ' '); }
function same(a: Value | undefined, b: Value | undefined): boolean { return str(a).toLowerCase() === str(b).toLowerCase(); }
function fail(error: string, code = 'invalid'): Obj { return { ok: false, error, code }; }
export function emptyState(): State { const s: State = {}; TABLES.forEach(t => { s[t] = []; }); return s; }
function meta(s: State, key: string): string { return str(s._Meta.find(r => r.Key === key)?.Value); }
function putMeta(s: State, key: string, value: string): void {
  const r = s._Meta.find(r => r.Key === key); if (r) r.Value = value; else s._Meta.push({ Key: key, Value: value });
}
function version(s: State): number { return Number(meta(s, 'dataVer')) || 0; }
function next(s: State): number { const n = version(s) + 1; putMeta(s, 'dataVer', String(n)); return n; }
function stamp(s: State, now: string): string { return now + '#' + next(s); }
function id(s: State, prefix: string): string {
  // Includes existing IDs, so reconciliation of an imported workbook cannot reuse one.
  let n = Number(meta(s, 'idSeq')) || 0; let value = '';
  do { value = prefix + '-' + String(++n).padStart(8, '0'); }
  while (['Items','Roster','Projects'].some(t => s[t].some(r => r.ID === value)));
  putMeta(s, 'idSeq', String(n)); return value;
}
function audit(s: State, actor: string, table: string, key: string, action: string, now: string, details = ''): void {
  s.Changes.push({ Timestamp: now, Editor: actor, Table: table, Key: key, Action: action, Details: details.slice(0, 1000) });
}
const NUMERIC_METRICS = ['uptime_s','heap_free','heap_min','heap_max_alloc','heap_total','psram_free','psram_total','temp_c','rssi','cpu_mhz','pending'];
// Workbook cells are stored as text; give the dashboard numbers back for numeric telemetry.
function metricsRow(r: Obj): Obj {
  const out: Obj = {};
  Object.keys(r).forEach(k => { const v = r[k]; out[k] = NUMERIC_METRICS.includes(k) && typeof v === 'string' && /^-?\d+(\.\d+)?$/.test(v) ? Number(v) : v; });
  return out;
}
const ONE: { [k: string]: string } = { items: 'item', students: 'student', projects: 'project' };
const NAMED: { [k: string]: string } = { items: 'Barcode', students: 'Name', projects: 'Project' };
function tab(name: string): string { if (!['items','students','projects'].includes(name)) return ''; return ({ items: 'Items', students: 'Roster', projects: 'Projects' } as { [k: string]: string })[name] || ''; }
function record(t: string, r: Obj): Obj {
  const base: Obj = { id: str(r.ID), name: str(t === 'projects' ? r.Project : r.Name), active: active(r.Active), modified: str(r.Modified) };
  if (t === 'items') return { ...base, barcode: str(r.Barcode), description: str(r.Description), notes: str(r.Notes), out: same(r.Status,'out'), holder: str(r.Holder), updated: str(r.Updated), imageHash: str(r.ImageHash) };
  return { ...base, class: str(r.Class), ...(t === 'projects' ? { notes: str(r.Notes), createdBy: str(r['Created by']) } : {}) };
}
function records(s: State): Obj { return { items: s.Items.map(r => record('items', r)), students: s.Roster.map(r => record('students', r)), projects: s.Projects.map(r => record('projects', r)) }; }
function dashboard(s: State): Obj {
  const items = s.Items.filter(r => str(r.Barcode) && active(r.Active));
  // Same public shape as the Google dashboard: no notes, IDs or revisions for viewers.
  return { ok: true, totalItems: items.length,
    out: items.filter(r => same(r.Status,'out')).map(r => ({ barcode: str(r.Barcode), name: str(r.Name) || 'Unnamed item', out: true, holder: str(r.Holder), updated: str(r.Updated), imageHash: str(r.ImageHash) }))
      .sort((a,b) => (str(b.updated) > str(a.updated) ? 1 : -1)),
    recent: s.Log.slice(-30).reverse().map(r => ({ time: str(r.Timestamp), action: str(r.Action), barcode: str(r.Barcode), item: str(r.Item), cls: str(r.Class), person: str(r.Person), project: str(r.Project) })),
    logCount: s.Log.length, station: s.Metrics.length ? metricsRow(s.Metrics[s.Metrics.length-1]) : null };
}
function snapshot(s: State): Obj {
  const people = s.Roster.filter(r => active(r.Active) && str(r.Class) && str(r.Name));
  const classes: string[] = []; people.forEach(r => { if (!classes.includes(str(r.Class))) classes.push(str(r.Class)); });
  const projects = s.Projects.filter(r => str(r.Project) && active(r.Active));
  return { ok: true, dataVer: version(s), roster: classes.map(c => ({ class: c, people: people.filter(r => str(r.Class) === c).map(r => str(r.Name)) })),
    projects: projects.map(r => str(r.Project)), projectInfo: projects.map(r => ({ name: str(r.Project), class: str(r.Class) })),
    items: s.Items.filter(r => str(r.Barcode) && active(r.Active)).map(r => ({ barcode: str(r.Barcode), name: str(r.Name) || 'Unnamed item', out: same(r.Status,'out'), holder: str(r.Holder), desc: str(r.Description), img: str(r.ImageHash) })) };
}
function image(s: State, barcode: string): string {
  const hash = str(s.Items.find(r => str(r.Barcode) === barcode)?.ImageHash);
  if (!hash) return '';
  return s._Assets.filter(r => r.Hash === hash).sort((a,b) => Number(a.Part)-Number(b.Part)).map(r => str(r.Data)).join('');
}
function decode64(b64: string): number[] {
  if (!/^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?$/.test(b64)) throw new Error('Invalid base64 image.');
  const alphabet = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/'; const bytes: number[] = [];
  let bits = 0, value = 0;
  for (let i = 0; i < b64.length && b64[i] !== '='; i++) { value = (value << 6) | alphabet.indexOf(b64[i]); bits += 6; if (bits >= 8) { bits -= 8; bytes.push((value >> bits) & 255); } }
  return bytes;
}
function validPhoto(b64: string): string {
  if (b64.length > 65536) return 'Photos must be at most 48 KB.';
  let bytes: number[]; try { bytes = decode64(b64); } catch { return 'Invalid base64 image.'; }
  if (bytes.length < 4 || bytes[0] !== 255 || bytes[1] !== 216 || bytes[bytes.length-2] !== 255 || bytes[bytes.length-1] !== 217) return 'Use a baseline JPEG.';
  let frame = false;
  for (let i = 2; i + 3 < bytes.length;) {
    if (bytes[i] !== 255) return 'Damaged JPEG.';
    const m = bytes[i+1]; if (m === 255) { i++; continue; }
    if (m === 218 || m === 217) break;
    if (m === 1 || (m >= 208 && m <= 216)) { i += 2; continue; }
    const length = (bytes[i+2] << 8) | bytes[i+3]; if (length < 2 || i+2+length > bytes.length) return 'Damaged JPEG.';
    if (m >= 192 && m <= 207 && ![196,200,204].includes(m)) {
      if (![192,193].includes(m) || length < 8) return 'Use a baseline JPEG.';
      const h = (bytes[i+5]<<8)|bytes[i+6], w = (bytes[i+7]<<8)|bytes[i+8];
      if (!h || !w || h > 160 || w > 160) return 'Photos must be at most 160 × 160 pixels.'; frame = true;
    }
    i += length + 2;
  }
  return frame ? '' : 'JPEG has no valid frame.';
}
const LIMITS: { [k: string]: number } = { barcode:40, name:40, class:40, description:80, notes:500 };
const COLUMN: { [k: string]: string } = { barcode:'Barcode', name:'Name', class:'Class', description:'Description', notes:'Notes' };
function fieldsOf(table: string): string[] { return table === 'items' ? ['barcode','name','description','notes'] : table === 'students' ? ['name','class'] : ['name','class','notes']; }
function column(table: string, field: string): string { return table === 'projects' && field === 'name' ? 'Project' : COLUMN[field]; }
// Rules and wording follow RECORDS[...].check in the Google station script.
function validate(s: State, table: string, rec: Obj, row: Obj | undefined): string {
  const name = str(rec.name), cls = str(rec.class), barcode = str(rec.barcode);
  if (table === 'items') {
    if (!barcode) return 'Scan or type a barcode, or fill in Barcode prefix to make one.';
    const changed = !row || str(row.Barcode) !== barcode; // scanned "Unknown item" barcodes can be anything
    if (changed && !/^[A-Za-z0-9._-]{1,40}$/.test(barcode)) return 'Barcodes can only use letters, numbers, dots, dashes and underscores.';
    if (s.Items.some(r => r !== row && str(r.Barcode) === barcode)) return 'Another item already has barcode ' + barcode + '.';
    if (!name) return 'Give the item a name.';
    if (row && changed && same(row.Status,'out')) return 'Check this item in before changing its barcode.';
    return '';
  }
  if (table === 'students') {
    if (!name) return "Type the student's name.";
    if (!cls) return 'Pick a class.';
    if (s.Roster.some(r => r !== row && active(r.Active) && same(r.Class,cls) && same(r.Name,name))) return name + ' is already in ' + cls + '.';
    return '';
  }
  if (!name) return 'Name the project.';
  if (s.Projects.some(r => r !== row && active(r.Active) && same(r.Project,name))) return "There's already a project called " + name + '.';
  return '';
}
function save(s: State, table: string, key: string, modified: string, input: Obj, photo: Value | undefined, prefix: string, actor: string, now: string): Obj {
  const t = tab(table); if (!t) return fail('Unknown table ' + table);
  const row = key ? s[t].find(r => str(r.ID) === key) : undefined;
  if (key && !row) return fail('That ' + ONE[table] + ' is gone. Someone may have deleted its row in the workbook.','gone');
  if (row && str(row.Modified) !== modified) return fail('Someone else changed this ' + ONE[table] + ' after you opened it.','conflict');
  const rec: Obj = {}; fieldsOf(table).forEach(f => { rec[f] = f === 'notes' ? str(input[f]) : clean(input[f]); });
  let seq = 0;
  if (table === 'items' && !row && !rec.barcode && prefix) {
    if (!/^[A-Za-z0-9._-]{1,20}$/.test(prefix)) return fail('Prefixes can only use letters, numbers, dots, dashes and underscores (up to 20).');
    // Past the highest on any row (archived too) AND every number handed out before.
    seq = Number(meta(s,'seq:'+prefix.toUpperCase())) || 0;
    s.Items.forEach(r => { const b = str(r.Barcode), suffix = b.slice(prefix.length); if (same(b.slice(0,prefix.length),prefix) && /^\d+$/.test(suffix)) seq = Math.max(seq, Number(suffix)); });
    seq++; rec.barcode = prefix + String(seq).padStart(3,'0');
  }
  const tooLong = fieldsOf(table).find(f => str(rec[f]).length > LIMITS[f]);
  if (tooLong) return fail(column(table,tooLong) + ' is too long (up to ' + LIMITS[tooLong] + ' characters).');
  const problem = validate(s,table,rec,row); if (problem) return fail(problem);
  const setsPhoto = table === 'items' && typeof photo === 'string';
  if (setsPhoto && photo) { const error = validPhoto(str(photo)); if (error) return fail(error); }
  const changes: string[] = [];
  fieldsOf(table).forEach(f => { const h = column(table,f); if (!row || str(row[h]) !== str(rec[f])) changes.push(row ? h + ': "' + str(row[h]) + '" -> "' + str(rec[f]) + '"' : h + ': "' + str(rec[f]) + '"'); });
  if (setsPhoto) changes.push(photo ? 'new photo' : 'photo removed');
  // Nothing actually changed: same answer as Google, and the revision token stays valid.
  if (row && !changes.length) return { ok:true, key, modified:str(row.Modified), record:record(table,row) };
  const r: Obj = row || { ID: id(s, table === 'students' ? 'S' : table[0].toUpperCase()), Active: true };
  if (!row && table === 'items') { r.Status = 'In'; r.Holder = ''; }
  if (!row && table === 'projects') r['Created by'] = actor;
  r.Modified = stamp(s,now);
  fieldsOf(table).forEach(f => { r[column(table,f)] = rec[f]; });
  if (setsPhoto) {
    const data = str(photo), old = str(r.ImageHash); if (old) s._Assets = s._Assets.filter(a => a.Hash !== old);
    r.ImageHash = data ? str(r.ID)+'-'+version(s) : '';
    // Excel cells hold at most 32,767 characters; chunks stay below that.
    for (let i = 0; i < data.length; i += 30000) s._Assets.push({ Hash: r.ImageHash, Part: i / 30000, Data: data.slice(i,i+30000) });
  }
  if (!row) s[t].push(r); if (seq) putMeta(s,'seq:'+prefix.toUpperCase(),String(seq));
  audit(s,actor,table,str(r.ID),row ? 'update' : 'create',now,changes.join('; '));
  return { ok:true, key:str(r.ID), modified:str(r.Modified), record:record(table,r) };
}
function archive(s: State, table: string, key: string, archived: boolean, actor: string, now: string): Obj {
  const t = tab(table); if (!t) return fail('Unknown table ' + table);
  const r = s[t].find(x => str(x.ID) === key); if (!r) return fail('That ' + ONE[table] + ' is gone. Someone may have deleted its row in the workbook.','gone');
  if (active(r.Active) === !archived) return { ok:true, modified:str(r.Modified), record:record(table,r) };
  if (archived && table === 'items' && same(r.Status,'out')) return fail('This item is checked out. Check it in before archiving it.');
  if (!archived && table !== 'items') { const problem = validate(s,table,record(table,r),r); if (problem) return fail(problem); } // restoring could make a duplicate
  r.Active = !archived; r.Modified = stamp(s,now); audit(s,actor,table,key,archived ? 'archive' : 'restore',now);
  return { ok:true, modified:str(r.Modified), record:record(table,r) };
}
// A scan is a physical fact: like the Google script, it is recorded even for an unknown or
// archived barcode. Only a request that can never be valid is refused (the station then drops it).
// A scan refreshes the public cache version while preserving the editor revision.
function event(s: State, d: Obj, actor: string, now: string): Obj {
  const action = str(d.action), barcode = str(d.barcode);
  if (!['checkin','checkout'].includes(action) || !barcode || barcode.length > 80) return fail('Invalid event.');
  const person = clean(d.person).slice(0,80), cls = clean(d.class).slice(0,80), isOut = action === 'checkout';
  let time = now;
  if (d.ts !== undefined && d.ts !== null && d.ts !== '' && d.ts !== 0) { const dt = new Date(typeof d.ts === 'number' ? d.ts : str(d.ts)); if (Number.isFinite(dt.getTime())) time = dt.toISOString(); }
  let r = s.Items.find(x => str(x.Barcode) === barcode);
  if (!r) { r = { ID:id(s,'I'), Barcode:barcode, Name:'Unknown item', Active:true }; s.Items.push(r); } // name it on the dashboard later
  r.Status = isOut ? 'Out' : 'In'; r.Holder = isOut ? person+' ('+cls+')' : ''; r.Updated = time;
  next(s);
  s.Log.push({ Timestamp:time, Action:action, Barcode:barcode, Item:str(r.Name) || 'Unknown item', Class:cls, Person:person, Device:clean(d.device).slice(0,80) || actor, Project:clean(d.project).slice(0,80), RequestId:str(d.requestId) });
  return { ok:true };
}
const READS = ['getDashboard','getItemImage','getItemImages'];
const EDITS = ['getAdminData','saveRecord','saveStudents','saveItems','setArchived','setArchivedMany','saveCategories','startNewYear','checkInItem','unlockStation','uploadFirmware','setFirmwareTarget'];
const DEVICE = ['snapshot','event','metrics','project','image'];
export function isMutation(method: string): boolean { return ![...READS,'getAdminData','snapshot','image'].includes(method); }
export function authorized(role: string, method: string): boolean {
  if (role === 'station') return DEVICE.includes(method);
  if (role === 'viewer') return READS.includes(method);
  if (role === 'editor') return [...READS,...EDITS].includes(method);
  return role === 'maintenance' && method === 'reconcile';
}
function dispatch(s: State, method: string, a: Value[], d: Obj, actor: string, now: string): Value {
  const requestId = str(d.requestId);
  if (method === 'getDashboard') return dashboard(s);
  if (method === 'snapshot') return snapshot(s);
  if (method === 'getAdminData') {
    const seq: Obj = {}; s._Meta.filter(r => str(r.Key).startsWith('seq:')).forEach(r => { seq[str(r.Key).slice(4)] = Number(r.Value); });
    const all = records(s);
    // firmware stays an empty list: this station source has no OTA updater to serve builds to.
    return { ok:true, ...all, classes:arr(all.students).map(v => obj(v)).filter(r => r.active === true && str(r.class)).map(r => str(r.class)).filter((c,i,a) => a.indexOf(c) === i), firmware:[], // no Set spread: Excel's script runtime throws "Invalid array length"
      categories:s.Categories.map(r => ({ code:str(r.Code).toUpperCase(), label:str(r.Label) })).filter(c => c.code && c.label), barcodeSeq:seq, dataVer:version(s) };
  }
  if (method === 'getItemImage') { const b64 = image(s,str(a[0])); return b64 ? 'data:image/jpeg;base64,'+b64 : ''; }
  if (method === 'getItemImages') {
    const out: Obj = {};
    let size = 2; // JSON braces; leave room for an optional {"result":...} envelope.
    for (const value of arr(a[0]).filter(v => str(obj(v).barcode) && str(obj(v).hash)).slice(0,40)) {
      const barcode = str(obj(value).barcode);
      if (Object.keys(out).includes(barcode)) continue;
      const jpg = image(s,barcode);
      if (!jpg) continue;
      const url = 'data:image/jpeg;base64,'+jpg;
      const entrySize = JSON.stringify(barcode).length + url.length + 3 + (size > 2 ? 1 : 0);
      if (size + entrySize <= CAPACITY - 11) { out[barcode] = url; size += entrySize; }
    }
    return out;
  }
  if (method === 'image') { const jpg = image(s,str(d.barcode)); return jpg ? { ok:true, barcode:str(d.barcode), hash:str(s.Items.find(r => str(r.Barcode) === str(d.barcode))?.ImageHash), jpg } : fail('no photo','gone'); }
  if (method === 'event') return event(s,d,actor,now);
  if (method === 'metrics') {
    const r: Obj = { Timestamp:now }; HEADERS.Metrics.slice(1).forEach(k => { const v = d[k]; r[k] = typeof v === 'number' || typeof v === 'string' ? v : ''; });
    // Rev D extras (battery, parts, orientation), as in the Google station script. Optional columns: the
    // workbook adds them on the first row that has them, and an S3's rows leave them blank.
    METRICS_EXTRA.forEach(k => { const v = d[k]; if (typeof v === 'number' || typeof v === 'string' || typeof v === 'boolean') r[k] = v; });
    next(s); s.Metrics.push(r); s.Metrics = s.Metrics.slice(-1440); return { ok:true, dataVer:version(s), fw:null };
  }
  if (method === 'project') {
    // A project typed in on the station. Same name (any case) as an active one: nothing to do.
    const name = clean(d.name); if (!name || name.length > LIMITS.name) return fail('bad project name');
    const by = str(d.by) ? str(d.by).slice(0,80) + ', station' : 'station';
    const matches = s.Projects.filter(x => same(x.Project,name));
    if (matches.some(x => active(x.Active))) return { ok:true };
    if (matches.length) { matches[0].Active = true; matches[0].Modified = stamp(s,now); audit(s,by,'projects',str(matches[0].ID),'restore',now,'added again on the station'); }
    else { const pid = id(s,'P'); s.Projects.push({ ID:pid, Project:name, Class:clean(d.class).slice(0,LIMITS.class), Notes:'', 'Created by':by, Active:true, Modified:stamp(s,now) }); audit(s,by,'projects',pid,'create',now,'Project: "'+name+'"'); }
    return { ok:true };
  }
  if (method === 'saveRecord') return save(s,str(a[0]),str(a[1]),str(a[2]),obj(a[3]),a[4],str(a[5]),actor,now);
  if (method === 'saveItems') {
    if (arr(a[0]).length > 20) return fail('Maximum 20 items per batch.');
    return { ok:true, results:arr(a[0]).map(v => { const it = obj(v); return save(s,'items','','',obj(it.record),typeof it.image === 'string' && it.image ? it.image : null,str(it.prefix),actor,now); }) };
  }
  if (method === 'saveStudents') {
    const cls = clean(a[0]); if (!cls) return fail('Pick a class.');
    if (cls.length > LIMITS.class) return fail('Class is too long (up to ' + LIMITS.class + ' characters).');
    const names = arr(a[1]).map(v => clean(v)).filter(v => Boolean(v));
    if (!names.length) return fail('Type at least one name.');
    if (names.length > 1000) return fail('Add at most 1000 names at a time.');
    const long = names.find(n => n.length > LIMITS.name); if (long) return fail(long + ' is too long (up to ' + LIMITS.name + ' characters).');
    const taken = new Set(s.Roster.filter(r => active(r.Active) && same(r.Class,cls)).map(r => str(r.Name).toLowerCase()));
    const added: Obj[] = [], skipped: Value[] = [];
    let modified = '';
    names.forEach(name => {
      if (taken.has(name.toLowerCase())) { skipped.push(name); return; }
      taken.add(name.toLowerCase()); if (!modified) modified = stamp(s,now);
      const r: Obj = { ID:id(s,'S'), Class:cls, Name:name, Active:true, Modified:modified }; s.Roster.push(r); added.push(r);
    });
    if (added.length) audit(s,actor,'students',cls,'create',now,'added ' + added.map(r => str(r.Name)).join(', '));
    return { ok:true, added:added.length, skipped, records:added.map(r => record('students',r)) };
  }
  if (method === 'setArchived') return archive(s,str(a[0]),str(a[1]),a[2] === true,actor,now);
  if (method === 'setArchivedMany') {
    if (arr(a[1]).length > 200) return fail('Maximum 200 records per batch.');
    return { ok:true, results:arr(a[1]).map(k => archive(s,str(a[0]),str(k),a[2] === true,actor,now)) };
  }
  if (method === 'checkInItem') {
    const r = s.Items.find(x => str(x.Barcode) === str(a[0])); if (!r) return fail('That item is gone. Someone may have deleted its row in the workbook.','gone');
    if (!same(r.Status,'out')) return { ok:true, record:record('items',r) };
    const holder = str(r.Holder); r.Status = 'In'; r.Holder = ''; r.Updated = now;
    s.Log.push({ Timestamp:now, Action:'checkin', Barcode:str(r.Barcode), Item:str(r.Name), Class:'', Person:actor, Device:'dashboard', Project:'', RequestId:requestId });
    audit(s,actor,'items',str(r.ID),'check in',now,'was with ' + holder); next(s); // the station must hear about this one
    return { ok:true, record:record('items',r) };
  }
  if (method === 'saveCategories') {
    // The whole list at once. Blank and repeated rows are skipped, as before.
    const rows: Obj[] = [], seen = new Set<string>();
    for (const v of arr(a[0]).slice(0,200)) {
      const code = str(obj(v).code).toUpperCase(), label = clean(obj(v).label);
      if (!code || !label || seen.has(code)) continue;
      if (!/^[A-Z0-9]{1,20}$/.test(code)) return fail('Category codes can only use letters and numbers (up to 20).');
      if (label.length > 40) return fail('Category names are up to 40 characters.');
      seen.add(code); rows.push({ Code:code, Label:label });
    }
    next(s); s.Categories = rows; audit(s,actor,'categories','-','update',now,rows.map(r => str(r.Code) + ' = ' + str(r.Label)).join('; '));
    return { ok:true, categories:rows.map(r => ({ code:r.Code, label:r.Label })) };
  }
  if (method === 'startNewYear') {
    const steps = obj(a[0]), done: Obj = {};
    if (steps.archiveLog === true && s.Log.length) {
      // Google copied Log to a "Log until <date>" tab; here the rows move to ArchiveLog under that label.
      const base = 'Log until ' + now.slice(0,10); let label = base;
      for (let k = 2; s.ArchiveLog.some(r => str(r.Archive) === label); k++) label = base + ' (' + k + ')';
      done.logArchivedAs = label; done.logRows = s.Log.length; s.Log.forEach(r => s.ArchiveLog.push({ ...r, Archive:label })); s.Log = [];
    }
    if (steps.checkInAll === true) { const rows = s.Items.filter(r => same(r.Status,'out')); done.checkedIn = rows.length; rows.forEach(r => { r.Status = 'In'; r.Holder = ''; r.Updated = now; }); }
    for (const table of ['students','projects','items']) if (steps['archive'+table[0].toUpperCase()+table.slice(1)] === true) {
      // Items that are still out are never archived.
      const rows = s[tab(table)].filter(r => str(r[NAMED[table]]) && active(r.Active) && !(table === 'items' && same(r.Status,'out'))); done[table] = rows.length;
      if (rows.length) { const mark = stamp(s,now); rows.forEach(r => { r.Active = false; r.Modified = mark; }); }
    }
    if (steps.clearMetrics === true) { done.metricsRows = s.Metrics.length; s.Metrics = []; }
    next(s); audit(s,actor,'all','-','new year',now,JSON.stringify(done)); return { ok:true, done };
  }
  if (['unlockStation','uploadFirmware','setFirmwareTarget'].includes(method)) return fail('OTA is unavailable: this station source has no updater. Deploy firmware over USB.','unsupported');
  if (method === 'reconcile') {
    // Called only after all flows have been stopped and manual edits completed.
    for (const table of ['items','students','projects']) {
      const seen = new Set<string>();
      for (const r of s[tab(table)]) {
        if (!str(r[NAMED[table]])) continue; // a cleared row stays clear
        if (!str(r.ID)) r.ID=id(s,table === 'students' ? 'S' : table[0].toUpperCase());
        if (seen.has(str(r.ID))) return fail('Duplicate ID in '+tab(table)+': '+str(r.ID)); seen.add(str(r.ID));
        const problem = table === 'items' || active(r.Active) ? validate(s,table,record(table,r),r) : ''; if (problem) return fail(tab(table)+' ('+str(r[NAMED[table]])+'): '+problem);
        r.Modified=stamp(s,now);
      }
    }
    next(s); audit(s,actor,'all','','reconcile workbook',now); return {ok:true,dataVer:version(s)};
  }
  return fail('Unknown method.');
}
// Two seeded cyrb53 passes over UTF-16 code units. Receipts only need a stable equality check.
function digest(text: string): string {
  function pass(seed: number): string {
    let a = 0xdeadbeef ^ seed, b = 0x41c6ce57 ^ seed;
    for (let i = 0; i < text.length; i++) {
      const c = text.charCodeAt(i);
      a = Math.imul(a ^ c, 2654435761); b = Math.imul(b ^ c, 1597334677);
    }
    a = Math.imul(a ^ a >>> 16, 2246822507) ^ Math.imul(b ^ b >>> 13, 3266489909);
    b = Math.imul(b ^ b >>> 16, 2246822507) ^ Math.imul(a ^ a >>> 13, 3266489909);
    return (4294967296 * (b & 2097151) + (a >>> 0)).toString(16).padStart(14,'0');
  }
  return 'h:' + pass(0) + pass(1);
}
function compactReceipts(s: State): void {
  s._Receipts.forEach(r => {
    const old = str(r.Fingerprint);
    if (old.startsWith('{')) r.Fingerprint = digest(old);
  });
}
function withoutAssets(s: State): State {
  const copy = {...s}; delete copy._Assets; return copy;
}
export interface Outcome { state: State; result: Value; write: boolean; }
export function execute(original: State, request: Obj, role: string, actor: string, now: string): Outcome {
  const method = role === 'station' ? str(request.type) : str(request.method);
  if (!authorized(role,method)) return {state:original,result:fail('forbidden','forbidden'),write:false};
  const mutates = isMutation(method), requestId = str(request.requestId);
  if (mutates && !/^[A-Za-z0-9._:-]{8,160}$/.test(requestId)) return {state:original,result:fail('A stable requestId is required.'),write:false};
  const key = role+':'+actor+':'+requestId;
  // Credentials must be stripped by ingress before Office Script. Never persist tokens.
  const safe: Obj = {...request}; delete safe.token; delete safe.role; delete safe.actor; delete safe.wantCache;
  const fingerprint = JSON.stringify(safe);
  const receipt = mutates ? original._Receipts.find(r => r.Key === key) : undefined;
  if (receipt) return {state:original,result:(receipt.Fingerprint === fingerprint || receipt.Fingerprint === digest(fingerprint)) ? JSON.parse(str(receipt.Result)) as Value : fail('requestId was reused for different data.','conflict'),write:false};
  if (!mutates) return {state:original,result:dispatch(original,method,arr(request.args),safe,actor,now),write:false};
  const originalJson = JSON.stringify(withoutAssets(original));
  const s = JSON.parse(originalJson) as State;
  // Photo chunks are immutable. save only appends chunks or replaces the array.
  s._Assets = original._Assets.slice();
  const result = dispatch(s,method,arr(request.args),safe,actor,now);
  if (!mutates || obj(result).ok === false) return {state:original,result,write:false};
  // A mutation that changed nothing (already checked in, project already exists) needs no
  // workbook write and no receipt: a retry simply gets the same answer again.
  if (JSON.stringify(withoutAssets(s)) === originalJson) return {state:original,result,write:false};
  compactReceipts(s);
  s._Receipts.push({Key:key,Fingerprint:digest(fingerprint),Result:JSON.stringify(result),Kind:kind(method)});
  // Receipts are bounded per kind so the workbook cannot fill up with them. The station keeps at
  // most 200 unsent scans in RAM, so 1,000 scan receipts outlive every possible retry; a browser
  // retries within one page session. A telemetry retry older than a day can repeat one sample.
  for (const k of Object.keys(RECEIPT_LIMIT)) {
    const rows = s._Receipts.filter(r => r.Kind === k);
    if (rows.length > RECEIPT_LIMIT[k]) { const remove = new Set(rows.slice(0,rows.length-RECEIPT_LIMIT[k]).map(r => str(r.Key))); s._Receipts = s._Receipts.filter(r => !remove.has(str(r.Key))); }
  }
  if (s._Assets.reduce((total,r) => total + str(r.Data).length,0) > 3500000)
    return {state:original,result:fail('Photo storage exceeds 3,500,000 characters. Remove photos before retrying.','capacity'),write:false};
  if (JSON.stringify(withoutAssets(s)).length > CAPACITY) return {state:original,result:fail('Workbook application capacity reached. Archive data before retrying.','capacity'),write:false};
  return {state:s,result,write:true};
}
export const CAPACITY = 1200000;
const RECEIPT_LIMIT: { [k: string]: number } = { metrics:288, event:1000, edit:300 };
function kind(method: string): string { return method === 'metrics' ? 'metrics' : method === 'event' || method === 'project' ? 'event' : 'edit'; }
