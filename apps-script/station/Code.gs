// ============================================================================
//  STATION SCRIPT: runs on your PERSONAL Gmail, bound to the Google Sheet.
//  The Sheet is the database and this script is its only writer (besides people
//  editing the Sheet by hand). Deploy it as a web app:
//    Execute as: Me    Who has access: Anyone
//  Its /exec URL goes into SCRIPT_URL in config.h AND STATION_URL in the
//  dashboard script (apps-script/dashboard/Code.gs, on your school account).
//
//  API (every call needs a token)
//    GET  ?action=snapshot&token=TOKEN                       -> roster, projects, items (ESP32)
//    GET  ?action=image&barcode=B&token=TOKEN                -> one item photo, base64 (ESP32, dashboard)
//    GET  ?action=images&barcodes=A,B,C&token=DASHBOARD_TOKEN -> up to 40 item photos at once (dashboard)
//    GET  ?action=fw_chunk&version=V&i=N&token=TOKEN         -> one 32 KB piece of a firmware build (ESP32)
//    GET  ?action=dashboard&token=DASHBOARD_TOKEN            -> live dashboard data
//    GET  ?action=admin&token=ADMIN_TOKEN                    -> every record, for the dashboard's editors
//    GET  ?action=version&token=ADMIN_TOKEN                  -> change counters + station health (school Sheet)
//    GET  ?action=export&logFrom=N&token=ADMIN_TOKEN         -> every record + Log rows from N (school Sheet)
//    POST {type:"event", action:"checkin"|"checkout", barcode, class, person, project, token}
//    POST {type:"project", name, class, by, token}           -> a project typed in on the station
//    POST {type:"metrics", ...chip health..., token}         -> {ok, dataVer, fw}
//    POST {type:"admin", op, editor, ..., token:ADMIN_TOKEN} -> see "Admin" below
//  Browser
//    GET  (no params)  -> a one-line page. The dashboard itself lives on the school account.
//
//  First time, and after every update of this file: run setup() once from the
//  editor. It adds new tabs and columns (it never moves or deletes yours), gives
//  every row an ID, and asks for the Drive permission that item photos and
//  firmware builds need.
//  After ANY edit: Deploy > Manage deployments > edit > New version > Deploy.
// ============================================================================

const TOKEN           = 'sKZs22m3@Z8YdrVN+hhwmHHgNy%zy@$rM$jK/fPjNGk=';     // must match API_TOKEN in config.h
const DASHBOARD_TOKEN = 'KCPq4GJ7zHdQmgkYaZmJcexTctpDdl@hMt%y9p2VVKY=';  // must match DASHBOARD_TOKEN in the dashboard script
const ADMIN_TOKEN     = 'y2j%kSiDe^JxG+/Z$tD%0ZQ20+4xZwHyHBuH#$cjrddzz3x#VX8a71LF%xev%8tnR9FfkYdNRnf7m6lq#lCuBC7#i#Pfxg#bril8%46vrj/imQQqYPan%R6l5Qbzjg$JX5o@DBT4NJMiR+p#Tim$CFthu^wKH8@+xpXGWZu@5$=';      // must match ADMIN_TOKEN in the dashboard script

// Columns are found by their header, so you can reorder them in the Sheet. New
// columns are only ever added at the end. `text` columns are kept as Plain text,
// so Sheets doesn't turn 012345 into 12345 or a photo hash like 1e234567 into a number.
const TABS = {
  items:    { name: 'Items',    headers: ['Barcode', 'Name', 'Status', 'Holder', 'Updated', 'Description', 'Notes',
                                          'Image', 'ImageHash', 'Active', 'Modified', 'ID'],
              text: ['Barcode', 'Image', 'ImageHash', 'Modified', 'ID'] },
  roster:   { name: 'Roster',   headers: ['Class', 'Name', 'ID', 'Active', 'Modified'],
              text: ['ID', 'Modified'] },
  projects: { name: 'Projects', headers: ['Project', 'Class', 'Notes', 'Created by', 'ID', 'Active', 'Modified'],
              text: ['ID', 'Modified'] },
  log:      { name: 'Log',      headers: ['Timestamp', 'Action', 'Barcode', 'Item', 'Class', 'Person', 'Device', 'Project'],
              text: ['Barcode'] },
  metrics:  { name: 'Metrics',  headers: ['Timestamp', 'device', 'uptime_s', 'heap_free', 'heap_min', 'heap_max_alloc',
                                          'heap_total', 'psram_free', 'psram_total', 'temp_c', 'rssi', 'cpu_mhz',
                                          'reset_reason', 'pending', 'fw_version', 'ota_state',
                                          'battery', 'battery_v', 'battery_state', 'battery_health', 'battery_cycles',
                                          'battery_min_left', 'battery_hours', 'low_power', 'haptics', 'camera', 'motion',
                                          'orientation'],
              text: ['fw_version'] },
  firmware: { name: 'Firmware', headers: ['Version', 'Size', 'MD5', 'FileId', 'Uploaded', 'By', 'Notes', 'Target', 'RolloutId'],
              text: ['Version', 'MD5', 'FileId', 'RolloutId'] },
  changes:  { name: 'Changes',  headers: ['Timestamp', 'Editor', 'Table', 'Key', 'Action', 'Details'] },
  // Friendly names for barcode categories: AVTF-CAM_01 is in category CAM. Only the
  // dashboard reads this; a category with no row here just shows its code.
  categories: { name: 'Categories', headers: ['Code', 'Label'], text: ['Code'] },
};

// The three tabs people edit. Every row gets an ID with this prefix; a row whose
// `named` column is empty counts as blank.
const RECORD_TABS = {
  items:    { prefix: 'I', named: 'Barcode' },
  roster:   { prefix: 'S', named: 'Name' },
  projects: { prefix: 'P', named: 'Project' },
};

const IMAGES_FOLDER   = 'Check-in station images';
const FIRMWARE_FOLDER = 'Check-in station firmware';
const MAX_IMAGE_BYTES = 48 * 1024;     // the station keeps photos in a few MB of flash
const FW_CHUNK        = 32 * 1024;     // must match CHUNK_BYTES in Ota.cpp
const FW_MAX_BYTES    = 0x640000;      // one app slot in default_16MB.csv
const FW_MARKER       = 'CHKSTN-FW:';  // Ota.cpp puts "CHKSTN-FW:<version>" in every build
const BARCODE_RE      = /^[A-Za-z0-9._-]{1,40}$/;
const VERSION_RE      = /^[A-Za-z0-9._-]{1,24}$/;
const PREFIX_RE       = /^[A-Za-z0-9._-]{1,20}$/;
const ITEM_BARCODE_DIGITS = 3;         // barcodes made from a prefix: AVTF-001, AVTF-002, ... (it just grows past 999)
const EXPORT_LOG_ROWS = 2000;          // Log rows per export; the school Sheet catches up a minute at a time

// ---------- Setup ----------------------------------------------------------------

function setup() {
  Object.keys(TABS).forEach(key => {
    const t = table_(key);
    plainText_(t.sh, t.headers, TABS[key].text);
  });
  backfill_();
  folder_('imagesFolder', IMAGES_FOLDER);      // also triggers the Drive permission prompt
  folder_('firmwareFolder', FIRMWARE_FOLDER);
  const photos = withLock_(() => linkPhotos_(true));
  Logger.log('Photos: ' + photos.summary);
  Logger.log('Ready. Data version ' + dataVer_());
}

// Rows typed into Items, Roster or Projects by hand get an ID, so the dashboard and
// the school Sheet can find them again.
function backfill_() {
  Object.keys(RECORD_TABS).forEach(key => {
    const t = table_(key);
    const n = t.count();
    if (!n) return;
    const ids = t.sh.getRange(2, t.col.ID, n, 1).getValues();
    const named = t.sh.getRange(2, t.col[RECORD_TABS[key].named], n, 1).getValues();
    let changed = false;
    ids.forEach((r, i) => {
      if (!str_(r[0]) && str_(named[i][0])) {
        r[0] = newId_(RECORD_TABS[key].prefix);
        changed = true;
      }
    });
    if (changed) t.sh.getRange(2, t.col.ID, n, 1).setValues(ids);
  });
}

// Simple trigger: runs when someone edits Items, Roster or Projects by hand. Tells
// the station to sync, stamps Modified (so a dashboard editor with the old version
// open gets a conflict instead of overwriting it) and gives new rows an ID.
function onEdit(e) {
  if (!e || !e.range) return;
  const sheetName = e.range.getSheet().getName();
  const key = Object.keys(RECORD_TABS).find(k => TABS[k].name === sheetName);
  if (!key) return;
  bumpDataVer_();

  const first = Math.max(2, e.range.getRow());
  const last = e.range.getLastRow();
  if (last < first || last - first >= 500) return;
  const t = table_(key);
  const n = last - first + 1;
  const named = t.sh.getRange(first, t.col[RECORD_TABS[key].named], n, 1).getValues();
  const mods = t.sh.getRange(first, t.col.Modified, n, 1).getValues();
  const ids = t.sh.getRange(first, t.col.ID, n, 1).getValues();
  named.forEach((r, i) => {
    if (!str_(r[0])) return;                     // a cleared row stays clear
    mods[i][0] = now_();
    if (!str_(ids[i][0])) ids[i][0] = newId_(RECORD_TABS[key].prefix);
  });
  t.sh.getRange(first, t.col.Modified, n, 1).setValues(mods);
  t.sh.getRange(first, t.col.ID, n, 1).setValues(ids);
}

// ---------- Tables: the Sheet as a database ---------------------------------------

function sheet_(key) {
  const tab = TABS[key];
  const ss = SpreadsheetApp.getActiveSpreadsheet();
  let sh = ss.getSheetByName(tab.name);
  if (!sh) {
    sh = ss.insertSheet(tab.name);
    sh.appendRow(tab.headers);
    sh.setFrozenRows(1);
    plainText_(sh, tab.headers, tab.text);
  }
  return sh;
}

function plainText_(sh, headers, names) {
  (names || []).forEach(name => {
    const c = headers.indexOf(name);
    if (c >= 0) sh.getRange(1, c + 1, sh.getMaxRows(), 1).setNumberFormat('@');
  });
}

// One tab, read and written by header name. Adds any TABS headers it's missing.
function table_(key) {
  const tab = TABS[key];
  const sh = sheet_(key);
  const lastCol = sh.getLastColumn();
  let headers = lastCol ? sh.getRange(1, 1, 1, lastCol).getDisplayValues()[0].map(h => h.trim()) : [];
  const missing = tab.headers.filter(h => headers.indexOf(h) < 0);
  if (missing.length) {
    sh.getRange(1, headers.length + 1, 1, missing.length).setValues([missing]);
    headers = headers.concat(missing);
    plainText_(sh, headers, (tab.text || []).filter(h => missing.indexOf(h) >= 0));
  }
  const col = {};                                  // header -> 1-based column
  headers.forEach((h, i) => { if (h && !col[h]) col[h] = i + 1; });
  const width = headers.length;
  const toObj = (values, row) => {
    const obj = { _row: row };
    headers.forEach((h, i) => { if (h && !(h in obj)) obj[h] = values[i]; });
    return obj;
  };
  const toArr = obj => headers.map(h => (h && h in obj ? obj[h] : ''));

  return {
    sh, col, headers,
    count() { return Math.max(0, sh.getLastRow() - 1); },
    rows() { return this.slice(0, this.count()); },                // every data row as {Header: value, _row}
    slice(start, n) {                                              // n rows from data row `start` (0 = first)
      if (n <= 0) return [];
      return sh.getRange(start + 2, 1, n, width).getValues().map((v, i) => toObj(v, start + 2 + i));
    },
    tail(n) {                                                      // the last n rows, oldest first
      n = Math.min(n, this.count());
      return this.slice(this.count() - n, n);
    },
    find(field, value) { return this.rows().find(r => str_(r[field]) === value) || null; },
    update(row, fields) {                          // writes only these fields; the rest of the row is untouched
      Object.keys(fields).forEach(h => { if (col[h]) sh.getRange(row, col[h]).setValue(fields[h]); });
    },
    append(obj) { sh.appendRow(toArr(obj)); },
    appendMany(objs) {
      if (!objs.length) return;
      const start = sh.getLastRow() + 1;
      const short = start + objs.length - 1 - sh.getMaxRows();
      if (short > 0) sh.insertRowsAfter(sh.getMaxRows(), short);
      sh.getRange(start, 1, objs.length, width).setValues(objs.map(toArr));
    },
  };
}

function str_(v) { return v == null ? '' : String(v).trim(); }
function iso_(v) { return v instanceof Date ? v.toISOString() : ''; }
function same_(a, b) { return str_(a).toLowerCase() === str_(b).toLowerCase(); }
function now_() { return new Date().toISOString(); }
function newId_(prefix) { return prefix + '-' + Utilities.getUuid().replace(/-/g, '').slice(0, 8); }
function isTrue_(v) { return v === true || /^(true|yes|1)$/i.test(str_(v)); }
// Blank counts as active, so rows added by hand just work.
function active_(v) { return !(v === false || /^(false|no|0)$/i.test(str_(v))); }

function md5Hex_(bytes) {
  return Utilities.computeDigest(Utilities.DigestAlgorithm.MD5, bytes)
    .map(b => ((b + 256) % 256).toString(16).padStart(2, '0')).join('');
}

function json_(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON);
}

function withLock_(fn) {                           // one write at a time
  const lock = LockService.getScriptLock();
  lock.waitLock(20000);
  try {
    return fn();
  } finally {
    lock.releaseLock();
  }
}

// dataVer goes up on every change to Items, Roster or Projects. The station hears
// it in each metrics reply and syncs right away instead of waiting 5 minutes.
function dataVer_() { return Number(PropertiesService.getScriptProperties().getProperty('dataVer') || 0); }
function bumpDataVer_() {
  const props = PropertiesService.getScriptProperties();
  props.setProperty('dataVer', String(Number(props.getProperty('dataVer') || 0) + 1));
}

function folder_(prop, name) {
  const props = PropertiesService.getScriptProperties();
  const id = props.getProperty(prop);
  if (id) {
    try {
      const f = DriveApp.getFolderById(id);
      if (!f.isTrashed()) return f;
    } catch (err) {
      // deleted for good: make a new one
    }
  }
  // A folder with this name already in Drive (made by hand, or by an older copy of
  // this script): use it instead of making a second one with the same name.
  const named = DriveApp.getFoldersByName(name);
  while (named.hasNext()) {
    const f = named.next();
    if (!f.isTrashed()) {
      props.setProperty(prop, f.getId());
      return f;
    }
  }
  const f = DriveApp.createFolder(name);
  props.setProperty(prop, f.getId());
  return f;
}

function trashFile_(id) {
  if (!id) return;
  try {
    DriveApp.getFileById(id).setTrashed(true);
  } catch (err) {
    // already gone
  }
}

function itemOf_(r) {
  return {
    id: str_(r.ID),
    barcode: str_(r.Barcode),
    name: str_(r.Name),
    out: str_(r.Status).toLowerCase() === 'out',
    holder: str_(r.Holder),
    updated: iso_(r.Updated),
    description: str_(r.Description),
    notes: str_(r.Notes),
    image: str_(r.Image),
    imageHash: str_(r.ImageHash),
    active: active_(r.Active),
    modified: str_(r.Modified),
  };
}

function items_() { return table_('items').rows().map(itemOf_).filter(it => it.barcode); }

// One row as the dashboard and the school Sheet see it.
function recordOf_(table, r) {
  if (table === 'items') {
    const it = itemOf_(r);
    return { id: it.id, barcode: it.barcode, name: it.name, description: it.description, notes: it.notes,
             out: it.out, holder: it.holder, updated: it.updated, imageHash: it.image ? it.imageHash : '',
             active: it.active, modified: it.modified };
  }
  if (table === 'students') {
    return { id: str_(r.ID), name: str_(r.Name), class: str_(r.Class), active: active_(r.Active), modified: str_(r.Modified) };
  }
  return { id: str_(r.ID), name: str_(r.Project), class: str_(r.Class), notes: str_(r.Notes),
           createdBy: str_(r['Created by']), active: active_(r.Active), modified: str_(r.Modified) };
}

function allRecords_() {
  return {
    items: table_('items').rows().filter(r => str_(r.Barcode)).map(r => recordOf_('items', r)),
    students: table_('roster').rows().filter(r => str_(r.ID) && (str_(r.Name) || str_(r.Class)))
      .map(r => recordOf_('students', r)),
    projects: table_('projects').rows().filter(r => str_(r.ID) && str_(r.Project)).map(r => recordOf_('projects', r)),
  };
}

function lastMetrics_() {
  const last = table_('metrics').tail(1)[0];
  if (!last) return null;
  const station = {};
  Object.keys(last).forEach(h => {
    if (h !== '_row') station[h] = last[h] instanceof Date ? last[h].toISOString() : last[h];
  });
  return station;
}

// ---------- Web app entry points ------------------------------------------------

function doGet(e) {
  const p = (e && e.parameter) || {};
  const routes = {
    snapshot:  [[TOKEN], () => snapshot_()],
    image:     [[TOKEN, DASHBOARD_TOKEN, ADMIN_TOKEN], () => imageReply_(str_(p.barcode))],
    images:    [[DASHBOARD_TOKEN, ADMIN_TOKEN], () => imagesReply_(str_(p.barcodes).split(',').map(str_).filter(Boolean))],
    fw_chunk:  [[TOKEN], () => firmwareChunk_(str_(p.version), Number(p.i))],
    dashboard: [[DASHBOARD_TOKEN], () => { autoLinkPhotos_(); return dashboardData_(); }],
    admin:     [[ADMIN_TOKEN], () => { autoLinkPhotos_(); return withLock_(() => { backfill_(); return adminData_(); }); }],
    version:   [[ADMIN_TOKEN], () => ({ dataVer: dataVer_(), logCount: table_('log').count(), station: lastMetrics_() })],
    export:    [[ADMIN_TOKEN], () => withLock_(() => { backfill_(); return export_(p.logFrom); })],
  };
  const route = routes[p.action];
  if (route) {
    if (route[0].indexOf(p.token) < 0) return json_({ ok: false, error: 'forbidden' });
    try {
      return json_(Object.assign({ ok: true }, route[1]()));
    } catch (err) {
      return json_({ ok: false, error: err.message });
    }
  }
  return HtmlService.createHtmlOutput(
    '<p style="font:16px/1.5 system-ui,sans-serif;max-width:32rem;margin:48px auto;padding:0 16px">' +
    'This link is for the check-in station. The dashboard has its own link.</p>')
    .setTitle('Equipment check-in')
    .addMetaTag('viewport', 'width=device-width, initial-scale=1');
}

function doPost(e) {
  let data;
  try {
    data = JSON.parse(e.postData.contents);
  } catch (err) {
    return json_({ ok: false, error: 'bad json' });
  }

  if (data.type === 'admin') {
    if (data.token !== ADMIN_TOKEN) return json_({ ok: false, error: 'forbidden' });
    try {
      return json_(admin_(data));
    } catch (err) {
      return json_({ ok: false, error: err.message, code: 'invalid' });
    }
  }

  if (data.token !== TOKEN) return json_({ ok: false, error: 'forbidden' });
  if (data.type === 'event') {
    withLock_(() => recordEvent_(data));
    return json_({ ok: true });
  }
  if (data.type === 'project') return json_(withLock_(() => recordProject_(data)));
  if (data.type === 'metrics') {
    withLock_(() => recordMetrics_(data));
    return json_({ ok: true, dataVer: dataVer_(), fw: firmwareTarget_() });
  }
  return json_({ ok: false, error: 'unknown type' });
}

// ---------- ESP32 data ------------------------------------------------------------

function snapshot_() {
  const byClass = new Map();                 // keeps the order classes appear in the sheet
  table_('roster').rows().forEach(r => {
    const cls = str_(r.Class);
    const name = str_(r.Name);
    if (!cls || !name || !active_(r.Active)) return;
    if (!byClass.has(cls)) byClass.set(cls, []);
    byClass.get(cls).push(name);
  });
  const projects = table_('projects').rows()
    .filter(r => str_(r.Project) && active_(r.Active))
    .map(r => ({ name: str_(r.Project), class: str_(r.Class) }));     // class '' = every class
  return {
    dataVer: dataVer_(),
    roster: Array.from(byClass, ([cls, people]) => ({ class: cls, people })),
    projects: projects.map(p => p.name),     // what older station firmware reads
    projectInfo: projects,                   // newer firmware: which class each one is for
    items: items_().filter(it => it.active).map(it => ({
      barcode: it.barcode,
      name: it.name || 'Unnamed item',
      out: it.out,
      holder: it.holder,
      desc: it.description,
      img: it.image ? it.imageHash : '',     // the station downloads the photo when this changes
    })),
  };
}

function recordEvent_(d) {
  const when = d.ts ? new Date(d.ts) : new Date();   // device time if it had NTP, else now
  const barcode = str_(d.barcode);
  const isOut = d.action === 'checkout';
  const holder = isOut ? `${d.person} (${d.class})` : '';

  const items = table_('items');
  const row = items.find('Barcode', barcode);
  let name = 'Unknown item';
  if (row) {
    name = str_(row.Name) || name;
    items.update(row._row, { Status: isOut ? 'Out' : 'In', Holder: holder, Updated: when });
  } else {
    items.append({ Barcode: barcode, Name: name, Status: isOut ? 'Out' : 'In', Holder: holder, Updated: when,
                   Active: true, ID: newId_('I') });   // name it on the dashboard later
  }

  table_('log').append({ Timestamp: when, Action: d.action, Barcode: barcode, Item: name, Class: d.class || '',
                         Person: d.person || '', Device: d.device || '', Project: d.project || '' });
}

// A project typed in on the station's Sign On screen. Same name (any case) as an
// active project: nothing to do. As an archived one: it comes back.
function recordProject_(d) {
  const name = str_(d.name).replace(/\s+/g, ' ');
  if (!name || name.length > MAX_LEN.name) return { ok: false, error: 'bad project name' };
  const by = str_(d.by) ? str_(d.by) + ', station' : 'station';
  const t = table_('projects');
  const matches = t.rows().filter(r => same_(r.Project, name));
  if (matches.some(r => active_(r.Active))) return { ok: true };
  if (matches.length) {
    t.update(matches[0]._row, { Active: true, Modified: now_() });
    change_(null, by, 'projects', str_(matches[0].ID), 'restore', 'added again on the station');
  } else {
    const id = newId_('P');
    t.append({ Project: name, Class: str_(d.class), Notes: '', 'Created by': by, ID: id, Active: true, Modified: now_() });
    change_(null, by, 'projects', id, 'create', 'Project: "' + name + '"');
  }
  bumpDataVer_();
  return { ok: true };
}

function recordMetrics_(d) {
  const row = { Timestamp: new Date() };
  TABS.metrics.headers.slice(1).forEach(k => (row[k] = d[k] ?? ''));
  table_('metrics').append(row);
}

function imageReply_(barcode) {
  const it = items_().find(i => i.barcode === barcode);
  if (!it || !it.image) return { ok: false, error: 'no photo' };
  const cache = CacheService.getScriptCache();
  const key = 'img:' + it.imageHash;
  let jpg = cache.get(key);
  if (!jpg) {
    try {
      jpg = Utilities.base64Encode(DriveApp.getFileById(it.image).getBlob().getBytes());
    } catch (err) {
      return { ok: false, error: 'the photo file is missing from Drive' };
    }
    try {
      cache.put(key, jpg, 21600);
    } catch (err) {
      // too big to cache: fine
    }
  }
  return { barcode, hash: it.imageHash, jpg };
}

// Many photos in one request, for the dashboard: reads the Items tab once instead of
// once per photo. Answers {images: {barcode: {hash, jpg}}}; ones with no photo are left out.
function imagesReply_(barcodes) {
  const want = new Set(barcodes.slice(0, 40));
  const cache = CacheService.getScriptCache();
  const found = items_().filter(it => want.has(it.barcode) && it.image);
  const hits = cache.getAll(found.map(it => 'img:' + it.imageHash));
  const images = {};
  const put = {};
  found.forEach(it => {
    const key = 'img:' + it.imageHash;
    let jpg = hits[key];
    if (!jpg) {
      try {
        jpg = Utilities.base64Encode(DriveApp.getFileById(it.image).getBlob().getBytes());
        put[key] = jpg;
      } catch (err) {
        return;                                  // the file is gone from Drive: no photo
      }
    }
    images[it.barcode] = { hash: it.imageHash, jpg };
  });
  try {
    if (Object.keys(put).length) cache.putAll(put, 21600);
  } catch (err) {
    // too big to cache: fine
  }
  return { images };
}

// ---------- Dashboard + school Sheet data ---------------------------------------

function dashboardData_() {
  const items = items_().filter(it => it.active);
  const out = items.filter(it => it.out)
    .map(it => ({ barcode: it.barcode, name: it.name || 'Unnamed item', out: true, holder: it.holder, updated: it.updated,
                  imageHash: it.image ? it.imageHash : '' }))
    .sort((a, b) => (b.updated > a.updated ? 1 : -1));

  const log = table_('log');
  const recent = log.tail(30).map(r => ({
    time: iso_(r.Timestamp), action: str_(r.Action), barcode: str_(r.Barcode), item: str_(r.Item),
    cls: str_(r.Class), person: str_(r.Person), project: str_(r.Project),
  })).reverse();

  return { out, totalItems: items.length, recent, logCount: log.count(), station: lastMetrics_() };
}

// Everything the school Sheet mirrors. Log rows go out EXPORT_LOG_ROWS at a time,
// starting after the ones the school Sheet already has.
function export_(logFrom) {
  const log = table_('log');
  const count = log.count();
  let from = Math.floor(Number(logFrom) || 0);
  if (from < 0 || from > count) from = 0;          // rows were deleted by hand: start over
  const rows = log.slice(from, Math.min(EXPORT_LOG_ROWS, count - from)).map(r =>
    [iso_(r.Timestamp), str_(r.Action), str_(r.Barcode), str_(r.Item), str_(r.Class), str_(r.Person),
     str_(r.Project), str_(r.Device)]);
  return Object.assign(allRecords_(), { dataVer: dataVer_(), logCount: count, logFrom: from, log: rows,
                                        station: lastMetrics_() });
}

// ---------- Admin: edits from the dashboard and the school Sheet -----------------
// This script is public (behind a token), so every op checks its input here even
// though the dashboard checks it too. Everything runs under the script lock.

const RECORDS = {
  items: {
    tab: 'items', one: 'item', prefix: 'I',
    fields: { barcode: 'Barcode', name: 'Name', description: 'Description', notes: 'Notes' },
    check(rec, rows, row) {
      if (!rec.barcode) return 'Scan or type a barcode, or fill in Barcode prefix to make one.';
      const changed = !row || str_(row.Barcode) !== rec.barcode;   // scanned "Unknown item" barcodes can be anything
      if (changed && !BARCODE_RE.test(rec.barcode)) return 'Barcodes can only use letters, numbers, dots, dashes and underscores.';
      if (rows.some(r => r !== row && str_(r.Barcode) === rec.barcode)) return 'Another item already has barcode ' + rec.barcode + '.';
      if (!rec.name) return 'Give the item a name.';
      if (row && changed && str_(row.Status).toLowerCase() === 'out') return 'Check this item in before changing its barcode.';
      return '';
    },
  },
  students: {
    tab: 'roster', one: 'student', prefix: 'S',
    fields: { name: 'Name', class: 'Class' },
    check(rec, rows, row) {
      if (!rec.name) return "Type the student's name.";
      if (!rec.class) return 'Pick a class.';
      if (rows.some(r => r !== row && active_(r.Active) && same_(r.Class, rec.class) && same_(r.Name, rec.name))) {
        return rec.name + ' is already in ' + rec.class + '.';
      }
      return '';
    },
  },
  projects: {
    tab: 'projects', one: 'project', prefix: 'P',
    fields: { name: 'Project', class: 'Class', notes: 'Notes' },
    check(rec, rows, row) {
      if (!rec.name) return 'Name the project.';
      if (rows.some(r => r !== row && active_(r.Active) && same_(r.Project, rec.name))) {
        return "There's already a project called " + rec.name + '.';
      }
      return '';
    },
  },
};
const MAX_LEN = { barcode: 40, name: 40, class: 40, description: 80, notes: 500 };

function fail_(error, code) { return { ok: false, error, code: code || 'invalid' }; }

// ctx keeps each tab's rows for the length of one request (a batch can touch the
// same tab 200 times) and collects Changes rows, written once at the end.
function admin_(a) {
  const editor = str_(a.editor) || 'unknown';
  if (a.op === 'uploadFirmware') return uploadFirmware_(a, editor);    // takes its own lock, briefly
  return withLock_(() => {
    const ctx = { tables: {}, changes: [], dirty: false };
    try {
      return adminOp_(a, editor, ctx);
    } finally {
      if (ctx.changes.length) table_('changes').appendMany(ctx.changes);
      if (ctx.dirty) bumpDataVer_();
    }
  });
}

function adminOp_(a, editor, ctx) {
  switch (a.op) {
    case 'save':              return saveRecord_(a, editor, ctx);
    case 'saveMany':          return saveStudents_(a, editor, ctx);
    case 'archive':           return setActive_(a, editor, false, ctx);
    case 'restore':           return setActive_(a, editor, true, ctx);
    case 'checkIn':           return forceCheckIn_(a, editor, ctx);
    case 'setFirmwareTarget': return setFirmwareTarget_(a, editor, ctx);
    case 'batch':             return batch_(a, editor, ctx);
    case 'setCategories':     return setCategories_(a, editor, ctx);
    case 'reset':             return reset_(a, editor, ctx);
    default:                  return fail_('Unknown request: ' + a.op);
  }
}

// Up to 200 saves/archives/restores in one request (a paste into the school Sheet).
function batch_(a, editor, ctx) {
  const ops = Array.isArray(a.ops) ? a.ops.slice(0, 200) : [];
  const results = ops.map(op => {
    if (['save', 'archive', 'restore'].indexOf(op && op.op) < 0) return fail_('Unknown request: ' + (op && op.op));
    try {
      return adminOp_(op, editor, ctx);
    } catch (err) {
      return fail_(err.message);
    }
  });
  return { ok: true, results };
}

function cached_(ctx, tab) {
  if (!ctx.tables[tab]) {
    const t = table_(tab);
    ctx.tables[tab] = { t, rows: t.rows() };
  }
  return ctx.tables[tab];
}

function change_(ctx, editor, table, key, action, details) {
  const row = { Timestamp: new Date(), Editor: editor, Table: table, Key: str_(key), Action: action,
                Details: String(details || '').slice(0, 1000) };
  if (ctx) ctx.changes.push(row);
  else table_('changes').append(row);
}

function adminData_() {
  const all = allRecords_();
  const classes = [...new Set(all.students.filter(s => s.active && s.class).map(s => s.class))];
  const firmware = firmwareRows_().map(({ version, size, md5, uploaded, by, notes, target }) =>
    ({ version, size, md5, uploaded, by, notes, target }));
  const categories = table_('categories').rows()
    .map(r => ({ code: str_(r.Code).toUpperCase(), label: str_(r.Label) }))
    .filter(c => c.code && c.label);
  return Object.assign(all, { classes, firmware, categories, barcodeSeq: barcodeSeqs_(), dataVer: dataVer_() });
}

// save: key empty = create. partial: only the fields in `record` change (the school
// Sheet sends just the cells someone typed in). force: skip the Modified check, so
// the last writer wins. image (items only): base64 JPEG, '' = remove, absent = keep.
// prefix (new items only): with no barcode, make the next one, like AVTF-004.
function saveRecord_(a, editor, ctx) {
  const spec = RECORDS[a.table];
  if (!spec) return fail_('Unknown table ' + a.table);
  const c = cached_(ctx, spec.tab);
  const key = str_(a.key);
  const row = key ? c.rows.find(r => str_(r.ID) === key) : null;
  if (key && !row) return fail_('That ' + spec.one + ' is gone. Someone may have deleted its row in the Sheet.', 'gone');
  if (row && !a.force && str_(row.Modified) !== str_(a.modified)) {
    return fail_('Someone else changed this ' + spec.one + ' after you opened it.', 'conflict');
  }

  const given = a.record || {};
  const rec = {};
  Object.keys(spec.fields).forEach(f => {
    const has = !a.partial || Object.prototype.hasOwnProperty.call(given, f);
    const v = str_(has ? given[f] : row ? row[spec.fields[f]] : '');
    rec[f] = f === 'notes' ? v : v.replace(/\s+/g, ' ');
  });
  const prefix = str_(a.prefix);
  let seq = 0;
  if (a.table === 'items' && !row && !rec.barcode && prefix) {
    if (!PREFIX_RE.test(prefix)) return fail_('Prefixes can only use letters, numbers, dots, dashes and underscores (up to 20).');
    seq = nextBarcodeSeq_(c.rows, prefix);
    rec.barcode = prefix + String(seq).padStart(ITEM_BARCODE_DIGITS, '0');
  }
  const tooLong = Object.keys(rec).find(f => rec[f].length > MAX_LEN[f]);
  if (tooLong) return fail_(spec.fields[tooLong] + ' is too long (up to ' + MAX_LEN[tooLong] + ' characters).');
  const problem = spec.check(rec, c.rows, row);
  if (problem) return fail_(problem);

  const fields = {};                               // only what actually changes
  Object.keys(spec.fields).forEach(f => {
    if (!row || str_(row[spec.fields[f]]) !== rec[f]) fields[spec.fields[f]] = rec[f];
  });
  let photo = '';
  if (a.table === 'items') {
    const oldImage = row ? str_(row.Image) : '';
    if (typeof a.image === 'string') {
      Object.assign(fields, imageFields_(rec.barcode, a.image, oldImage));
      photo = a.image ? 'new photo' : 'photo removed';
    } else if (row && oldImage && 'Barcode' in fields) {
      try {
        DriveApp.getFileById(oldImage).setName(rec.barcode + '.jpg');
      } catch (err) {
        // the file is gone; the photo just won't load
      }
    }
  }
  if (row && !Object.keys(fields).length) {
    return { ok: true, key, modified: str_(row.Modified), record: recordOf_(a.table, row) };
  }

  fields.Modified = now_();
  let saved = row;
  if (row) {
    const details = Object.keys(fields)
      .filter(h => ['Modified', 'Image', 'ImageHash'].indexOf(h) < 0)
      .map(h => h + ': "' + str_(row[h]) + '" -> "' + str_(fields[h]) + '"')
      .concat(photo ? [photo] : []).join('; ');
    c.t.update(row._row, fields);
    Object.assign(row, fields);
    change_(ctx, editor, a.table, key, 'update', details);
  } else {
    fields.ID = newId_(spec.prefix);
    fields.Active = true;
    if (a.table === 'items') Object.assign(fields, { Status: 'In', Holder: '' });
    if (a.table === 'projects') fields['Created by'] = editor;
    c.t.append(fields);
    saved = Object.assign({ _row: c.t.sh.getLastRow() }, fields);
    c.rows.push(saved);
    if (seq) PropertiesService.getScriptProperties().setProperty(seqKey_(prefix), String(seq));   // only once it's saved
    change_(ctx, editor, a.table, fields.ID, 'create',
            Object.keys(spec.fields).map(f => spec.fields[f] + ': "' + rec[f] + '"').concat(photo ? [photo] : []).join('; '));
  }
  ctx.dirty = true;
  return { ok: true, key: str_(saved.ID), modified: fields.Modified, record: recordOf_(a.table, saved) };
}

function saveStudents_(a, editor, ctx) {
  const cls = str_(a.class).replace(/\s+/g, ' ');
  if (!cls) return fail_('Pick a class.');
  if (cls.length > MAX_LEN.class) return fail_('Class is too long (up to ' + MAX_LEN.class + ' characters).');
  const names = (a.names || []).map(n => str_(n).replace(/\s+/g, ' ')).filter(Boolean);
  if (!names.length) return fail_('Type at least one name.');
  const tooLong = names.find(n => n.length > MAX_LEN.name);
  if (tooLong) return fail_(tooLong + ' is too long (up to ' + MAX_LEN.name + ' characters).');

  const c = cached_(ctx, 'roster');
  const taken = new Set(c.rows.filter(r => active_(r.Active) && same_(r.Class, cls)).map(r => str_(r.Name).toLowerCase()));
  const modified = now_();
  const added = [];
  const skipped = [];
  names.forEach(name => {
    const k = name.toLowerCase();
    if (taken.has(k)) {
      skipped.push(name);
      return;
    }
    taken.add(k);
    added.push({ Class: cls, Name: name, ID: newId_('S'), Active: true, Modified: modified });
  });
  const start = c.t.sh.getLastRow() + 1;
  c.t.appendMany(added);
  added.forEach((r, i) => c.rows.push(Object.assign({ _row: start + i }, r)));
  if (added.length) {
    change_(ctx, editor, 'students', cls, 'create', 'added ' + added.map(r => r.Name).join(', '));
    ctx.dirty = true;
  }
  return { ok: true, added: added.length, skipped, records: added.map(r => recordOf_('students', r)) };
}

// ---------- Barcodes made from a prefix ----------------------------------------------
// The next number goes past the highest on any row (archived too) AND every number
// handed out before (barcodeSeq:<PREFIX>), so a number whose row was deleted by hand
// isn't reused: its label may still be stuck on something.

function seqKey_(prefix) { return 'barcodeSeq:' + prefix.toUpperCase(); }

function nextBarcodeSeq_(rows, prefix) {
  let n = Number(PropertiesService.getScriptProperties().getProperty(seqKey_(prefix)) || 0);
  rows.forEach(r => {
    const b = str_(r.Barcode);
    const digits = b.slice(prefix.length);
    if (same_(b.slice(0, prefix.length), prefix) && /^\d+$/.test(digits)) n = Math.max(n, Number(digits));
  });
  return n + 1;
}

function barcodeSeqs_() {                          // {PREFIX: highest number handed out}, for the dashboard's previews
  const props = PropertiesService.getScriptProperties().getProperties();
  const out = {};
  Object.keys(props).forEach(k => { if (k.indexOf('barcodeSeq:') === 0) out[k.slice(11)] = Number(props[k]) || 0; });
  return out;
}

function setActive_(a, editor, on, ctx) {
  const spec = RECORDS[a.table];
  if (!spec) return fail_('Unknown table ' + a.table);
  const c = cached_(ctx, spec.tab);
  const row = c.rows.find(r => str_(r.ID) === str_(a.key));
  if (!row) return fail_('That ' + spec.one + ' is gone. Someone may have deleted its row in the Sheet.', 'gone');
  if (active_(row.Active) === on) return { ok: true, modified: str_(row.Modified), record: recordOf_(a.table, row) };
  if (!on && a.table === 'items' && str_(row.Status).toLowerCase() === 'out') {
    return fail_('This item is checked out. Check it in before archiving it.');
  }
  if (on && a.table !== 'items') {               // restoring could make a duplicate
    const rec = {};
    Object.keys(spec.fields).forEach(f => (rec[f] = str_(row[spec.fields[f]])));
    const problem = spec.check(rec, c.rows, row);
    if (problem) return fail_(problem);
  }
  const fields = { Active: on, Modified: now_() };
  c.t.update(row._row, fields);
  Object.assign(row, fields);
  change_(ctx, editor, a.table, a.key, on ? 'restore' : 'archive', '');
  ctx.dirty = true;
  return { ok: true, modified: fields.Modified, record: recordOf_(a.table, row) };
}

function forceCheckIn_(a, editor, ctx) {
  const c = cached_(ctx, 'items');
  const row = c.rows.find(r => str_(r.Barcode) === str_(a.barcode));
  if (!row) return fail_('That item is gone. Someone may have deleted its row in the Sheet.', 'gone');
  if (str_(row.Status).toLowerCase() !== 'out') return { ok: true, record: recordOf_('items', row) };
  const when = new Date();
  const holder = str_(row.Holder);
  const fields = { Status: 'In', Holder: '', Updated: when };
  c.t.update(row._row, fields);
  Object.assign(row, fields);
  table_('log').append({ Timestamp: when, Action: 'checkin', Barcode: str_(row.Barcode), Item: str_(row.Name),
                         Person: editor, Device: 'dashboard' });
  change_(ctx, editor, 'items', str_(row.ID), 'check in', 'was with ' + holder);
  ctx.dirty = true;
  return { ok: true, record: recordOf_('items', row) };
}

// ---------- Item photos ------------------------------------------------------------
// Photos live in a Drive folder; the Items row keeps the file ID and a short hash.
// The station compares that hash with the photo it has and downloads it when they differ.

function imageFields_(barcode, b64, oldId) {
  if (!b64) {
    trashFile_(oldId);
    return { Image: '', ImageHash: '' };
  }
  const bytes = Utilities.base64Decode(b64);
  const problem = checkJpeg_(bytes);
  if (problem) throw new Error(problem);
  const file = folder_('imagesFolder', IMAGES_FOLDER).createFile(Utilities.newBlob(bytes, 'image/jpeg', barcode + '.jpg'));
  trashFile_(oldId);
  return { Image: file.getId(), ImageHash: md5Hex_(bytes).slice(0, 8) };
}

// The station decodes photos with TJpgDec, which only reads baseline JPEGs.
function checkJpeg_(bytes) {
  const b = i => bytes[i] & 0xFF;
  if (bytes.length > MAX_IMAGE_BYTES) return 'That photo is ' + Math.round(bytes.length / 1024) + ' KB. The limit is 48 KB.';
  if (bytes.length < 4 || b(0) !== 0xFF || b(1) !== 0xD8) return "That photo isn't a JPEG.";
  let i = 2;
  while (i + 3 < bytes.length) {
    if (b(i) !== 0xFF) return 'That JPEG looks damaged.';
    const m = b(i + 1);
    if (m === 0xFF) { i++; continue; }                                 // fill byte
    if (m === 0x01 || (m >= 0xD0 && m <= 0xD8)) { i += 2; continue; }  // markers with no length
    if (m === 0xDA) break;                                             // start of scan: pixel data follows
    const isFrame = m >= 0xC0 && m <= 0xCF && m !== 0xC4 && m !== 0xC8 && m !== 0xCC;
    if (isFrame && m === 0xC2) return 'That JPEG is progressive. The station can only show baseline JPEGs.';
    if (isFrame && m !== 0xC0 && m !== 0xC1) return 'That JPEG uses a format the station can\'t show.';
    if (isFrame && i + 8 < bytes.length) {
      const h = (b(i + 5) << 8) | b(i + 6);
      const w = (b(i + 7) << 8) | b(i + 8);
      if (w > 160 || h > 160) return 'That photo is ' + w + 'x' + h + '. The station shows 120x120.';
    }
    i += 2 + ((b(i + 2) << 8) | b(i + 3));
  }
  return '';
}

// ---------- Firmware builds ----------------------------------------------------------
// Uploaded from the dashboard into a Drive folder. Exactly one row may be the Target:
// the station sees it in each metrics reply, downloads it in FW_CHUNK pieces and
// installs it. A new RolloutId each time you roll out lets a failed build be retried.

function firmwareRows_(t) {
  return (t || table_('firmware')).rows().map(r => ({
    version: str_(r.Version), size: Number(r.Size) || 0, md5: str_(r.MD5), fileId: str_(r.FileId),
    uploaded: iso_(r.Uploaded), by: str_(r.By), notes: str_(r.Notes),
    target: isTrue_(r.Target), rolloutId: str_(r.RolloutId), _row: r._row,
  })).filter(f => f.version);
}

function firmwareTarget_() {
  const f = firmwareRows_().find(r => r.target);
  return f ? { version: f.version, size: f.size, md5: f.md5, rolloutId: f.rolloutId } : null;
}

function uploadFirmware_(a, editor) {
  const version = str_(a.version);
  if (!VERSION_RE.test(version)) return fail_('Versions can only use letters, numbers, dots, dashes and underscores.');
  const bytes = Utilities.base64Decode(str_(a.bin));
  const problem = checkFirmware_(bytes, version);
  if (problem) return fail_(problem);
  const taken = () => firmwareRows_().some(f => f.version === version);
  const dupMsg = version + ' is already uploaded. Bump FW_VERSION in config.h, build again, and upload that.';
  if (taken()) return fail_(dupMsg);

  const md5 = md5Hex_(bytes);   // the slow part runs before taking the lock
  const file = folder_('firmwareFolder', FIRMWARE_FOLDER)
    .createFile(Utilities.newBlob(bytes, 'application/octet-stream', 'station-' + version + '.bin'));
  return withLock_(() => {
    if (taken()) {
      trashFile_(file.getId());
      return fail_(dupMsg);
    }
    table_('firmware').append({ Version: version, Size: bytes.length, MD5: md5, FileId: file.getId(), Uploaded: new Date(),
                                By: editor, Notes: str_(a.notes).slice(0, 200), Target: false, RolloutId: '' });
    change_(null, editor, 'firmware', version, 'upload', Math.round(bytes.length / 1024) + ' KB');
    return { ok: true, version, size: bytes.length, md5 };
  });
}

function checkFirmware_(bytes, version) {
  const b = i => bytes[i] & 0xFF;
  if (bytes.length < 1024 || b(0) !== 0xE9) return "That isn't an ESP32 app image. Upload .pio/build/station/firmware.bin.";
  if ((b(12) | (b(13) << 8)) !== 9) return 'That build is for a different chip, not the ESP32-S3.';
  if (bytes.length > FW_MAX_BYTES) return 'That build is too big for an app slot.';
  const found = markerVersion_(bytes);
  if (!found) return 'That build has no version marker. Only builds that include Ota.cpp can be installed over the air.';
  if (found !== version) return 'That build says it is ' + found + ', not ' + version + '.';
  return '';
}

function markerVersion_(bytes) {
  const m = FW_MARKER.split('').map(c => c.charCodeAt(0));
  outer: for (let i = 0; i + m.length < bytes.length; i++) {
    for (let j = 0; j < m.length; j++) if ((bytes[i + j] & 0xFF) !== m[j]) continue outer;
    let s = '';
    for (let k = i + m.length; k < bytes.length && bytes[k] !== 0 && s.length < 32; k++) s += String.fromCharCode(bytes[k] & 0xFF);
    return s;
  }
  return '';
}

function setFirmwareTarget_(a, editor, ctx) {
  const version = str_(a.version);
  const t = table_('firmware');
  const builds = firmwareRows_(t);
  if (version && !builds.some(f => f.version === version)) return fail_("There's no build " + version + '.', 'gone');
  builds.forEach(f => {
    if (f.version === version) t.update(f._row, { Target: true, RolloutId: String(Date.now()) });
    else if (f.target) t.update(f._row, { Target: false });
  });
  change_(ctx, editor, 'firmware', version || '-', version ? 'roll out' : 'pause', '');
  return { ok: true };
}

function firmwareChunk_(version, i) {
  const f = firmwareRows_().find(r => r.version === version);
  if (!f) return { ok: false, error: 'no such build' };
  const n = Math.ceil(f.size / FW_CHUNK);
  if (!(i >= 0 && i < n)) return { ok: false, error: 'no such chunk' };
  const cache = CacheService.getScriptCache();
  const key = k => 'fw:' + f.md5 + ':' + k;
  let b64 = cache.get(key(i));
  if (!b64) {                                  // first request: split the whole build, cache every piece
    const bytes = DriveApp.getFileById(f.fileId).getBlob().getBytes();
    const pieces = {};
    for (let k = 0; k < n; k++) pieces[key(k)] = Utilities.base64Encode(bytes.slice(k * FW_CHUNK, (k + 1) * FW_CHUNK));
    b64 = pieces[key(i)];
    try {
      cache.putAll(pieces, 21600);
    } catch (err) {
      // cache full: later pieces read Drive again, just slower
    }
  }
  return { i, n, b64 };
}

// ---------- Category names ---------------------------------------------------------
// The whole list at once: [{code, label}]. A category is the part of a barcode
// between AVTF- and the underscore, so new categories need no setup; this only
// gives them names like "Cameras".

function setCategories_(a, editor, ctx) {
  const list = Array.isArray(a.categories) ? a.categories.slice(0, 200) : [];
  const rows = [];
  const seen = new Set();
  for (const c of list) {
    const code = str_(c && c.code).toUpperCase();
    const label = str_(c && c.label).replace(/\s+/g, ' ');
    if (!code || !label || seen.has(code)) continue;
    if (!/^[A-Z0-9]{1,20}$/.test(code)) return fail_('Category codes can only use letters and numbers (up to 20).');
    if (label.length > 40) return fail_('Category names are up to 40 characters.');
    seen.add(code);
    rows.push({ Code: code, Label: label });
  }
  const t = table_('categories');
  const n = t.count();
  if (n) t.sh.getRange(2, 1, n, t.headers.length).clearContent();
  t.appendMany(rows);
  change_(ctx, editor, 'categories', '-', 'update', rows.map(r => r.Code + ' = ' + r.Label).join('; '));
  return { ok: true, categories: rows.map(r => ({ code: r.Code, label: r.Label })) };
}

// ---------- New school year ------------------------------------------------------------
// Each flag is one step. Students, projects and items are archived, not deleted, like
// everywhere else: they leave the station, and Show archived on the dashboard can
// bring any of them back. Items that are still out are never archived.
//   archiveLog      copy Log to a "Log until <date>" tab, then empty Log
//   checkInAll      every item In, nobody holding it
//   archiveStudents / archiveProjects / archiveItems
//   clearMetrics    empty the Metrics tab (one row a minute adds up)

function reset_(a, editor, ctx) {
  const ss = SpreadsheetApp.getActiveSpreadsheet();
  const done = {};
  if (a.archiveLog) {
    const log = table_('log');
    const n = log.count();
    if (n) {
      const base = 'Log until ' + Utilities.formatDate(new Date(), ss.getSpreadsheetTimeZone(), 'yyyy-MM-dd');
      let name = base;
      for (let k = 2; ss.getSheetByName(name); k++) name = base + ' (' + k + ')';
      log.sh.copyTo(ss).setName(name);
      log.sh.getRange(2, 1, n, log.headers.length).clearContent();
      done.logArchivedAs = name;
      done.logRows = n;
    }
  }
  if (a.checkInAll) done.checkedIn = checkInAll_();
  if (a.archiveStudents) done.students = archiveAll_(ctx, 'roster');
  if (a.archiveProjects) done.projects = archiveAll_(ctx, 'projects');
  if (a.archiveItems) done.items = archiveAll_(ctx, 'items');
  if (a.clearMetrics) {
    const m = table_('metrics');
    const n = m.count();
    if (n) m.sh.getRange(2, 1, n, m.headers.length).clearContent();
    done.metricsRows = n;
  }
  change_(ctx, editor, 'all', '-', 'new year', JSON.stringify(done));
  ctx.dirty = true;
  return { ok: true, done };
}

function checkInAll_() {
  const t = table_('items');
  const n = t.count();
  if (!n) return 0;
  const status = t.sh.getRange(2, t.col.Status, n, 1).getValues();
  const holder = t.sh.getRange(2, t.col.Holder, n, 1).getValues();
  const updated = t.sh.getRange(2, t.col.Updated, n, 1).getValues();
  const when = new Date();
  let count = 0;
  status.forEach((r, i) => {
    if (str_(r[0]).toLowerCase() !== 'out') return;
    r[0] = 'In';
    holder[i][0] = '';
    updated[i][0] = when;
    count++;
  });
  if (count) {
    t.sh.getRange(2, t.col.Status, n, 1).setValues(status);
    t.sh.getRange(2, t.col.Holder, n, 1).setValues(holder);
    t.sh.getRange(2, t.col.Updated, n, 1).setValues(updated);
  }
  return count;
}

// Sets Active = false on every active row (items still out are skipped). Column
// writes, so a 1,000-student roster is two calls, not 1,000.
function archiveAll_(ctx, key) {
  const t = table_(key);
  const n = t.count();
  if (!n) return 0;
  const col = name => t.sh.getRange(2, t.col[name], n, 1);
  const active = col('Active').getValues();
  const modified = col('Modified').getValues();
  const named = col(RECORD_TABS[key].named).getValues();
  const status = key === 'items' ? col('Status').getValues() : null;
  const stamp = now_();
  let count = 0;
  active.forEach((r, i) => {
    if (!str_(named[i][0]) || !active_(r[0])) return;
    if (status && str_(status[i][0]).toLowerCase() === 'out') return;
    r[0] = false;
    modified[i][0] = stamp;
    count++;
  });
  if (count) {
    col('Active').setValues(active);
    col('Modified').setValues(modified);
  }
  delete ctx.tables[key];                          // a later op in this request re-reads it
  return count;
}

// ---------- Photos already in Drive ------------------------------------------------
// An item shows a photo when its row has the Drive file in Image and a short hash in
// ImageHash. Photos put in the "Check-in station images" folder by hand (or rows whose
// Image was cleared) don't have that, so they never show. This links every file named
// <barcode>.jpg in that folder to its item. It runs from setup(), on its own every 10
// minutes when the dashboard is open, and from linkPhotos() in the editor.

// Run this from the editor to link photos now and see what it found.
function linkPhotos() {
  const r = withLock_(() => linkPhotos_(true));
  Logger.log(r.summary);
  r.notes.forEach(n => Logger.log(n));
}

function autoLinkPhotos_() {
  const cache = CacheService.getScriptCache();
  if (cache.get('photoscan')) return;
  cache.put('photoscan', '1', 600);
  const lock = LockService.getScriptLock();
  if (!lock.tryLock(3000)) return;               // busy with a scan or an edit: next time
  try {
    linkPhotos_(false);
  } catch (err) {
    // never let this stop the dashboard loading
  } finally {
    lock.releaseLock();
  }
}

// Every folder called IMAGES_FOLDER, plus the one this script uploads to.
function photoFolders_() {
  const out = [];
  const seen = new Set();
  const add = f => { if (f && !f.isTrashed() && !seen.has(f.getId())) { seen.add(f.getId()); out.push(f); } };
  const id = PropertiesService.getScriptProperties().getProperty('imagesFolder');
  if (id) {
    try { add(DriveApp.getFolderById(id)); } catch (err) {}
  }
  const named = DriveApp.getFoldersByName(IMAGES_FOLDER);
  while (named.hasNext()) add(named.next());
  return out;
}

// check: also re-check rows that already have a photo, and relink ones whose file is
// gone (slower: one Drive call per photo). Without it only unlinked rows are looked at.
function linkPhotos_(check) {
  const notes = [];
  const files = new Map();                       // barcode, lower case -> newest .jpg named for it
  let other = 0;
  const folders = photoFolders_();
  folders.forEach(folder => {
    const it = folder.getFiles();
    while (it.hasNext()) {
      const f = it.next();
      if (f.isTrashed()) continue;
      const m = /^(.+?)\.(jpe?g)$/i.exec(f.getName().trim());
      if (!m) { other++; continue; }
      const k = m[1].trim().toLowerCase();
      const have = files.get(k);
      if (!have || f.getLastUpdated() > have.getLastUpdated()) files.set(k, f);
    }
  });
  if (!folders.length) notes.push('No folder called "' + IMAGES_FOLDER + '" in this account\'s Drive.');

  const t = table_('items');
  const n = t.count();
  let linked = 0, kept = 0, missing = 0, tooBig = 0;
  if (n) {
    const codes = t.sh.getRange(2, t.col.Barcode, n, 1).getDisplayValues();
    const img = t.sh.getRange(2, t.col.Image, n, 1).getValues();
    const hash = t.sh.getRange(2, t.col.ImageHash, n, 1).getValues();
    const used = new Set();
    const started = Date.now();
    let changed = false;
    codes.forEach((r, i) => {
      const code = str_(r[0]);
      if (!code) return;
      const match = files.get(code.toLowerCase());
      if (match) used.add(match.getId());
      const id = str_(img[i][0]);
      if (id && str_(hash[i][0]) && !check) return;
      if (!check && Date.now() - started > 20000) return;   // a big first run finishes on later visits
      let file = null;
      if (id) {
        try {
          file = DriveApp.getFileById(id);
          if (file.isTrashed()) file = null;
        } catch (err) {
          file = null;
        }
      }
      if (!file) file = match;
      if (!file) {
        if (id) { img[i][0] = ''; hash[i][0] = ''; changed = true; }
        missing++;
        return;
      }
      // No download: the hash comes from the file's ID and when it last changed, which is
      // all the station needs to notice a new photo. Downloading every photo here made
      // the first dashboard load very slow.
      const h = md5Hex_(Utilities.newBlob(file.getId() + '|' + file.getLastUpdated().getTime()).getBytes()).slice(0, 8);
      if (file.getSize() > MAX_IMAGE_BYTES) tooBig++;
      if (file.getId() === id && str_(hash[i][0]) === h) { kept++; return; }
      img[i][0] = file.getId();
      hash[i][0] = h;
      changed = true;
      linked++;
    });
    if (changed) {
      t.sh.getRange(2, t.col.Image, n, 1).setValues(img);
      t.sh.getRange(2, t.col.ImageHash, n, 1).setValues(hash);
      bumpDataVer_();                            // the station fetches the new photos too
    }
    const loose = Array.from(files.entries()).filter(([, f]) => !used.has(f.getId())).map(([k]) => k);
    if (loose.length) notes.push('No item has these barcodes, so their photos are unused: ' + loose.slice(0, 30).join(', ') + (loose.length > 30 ? ', ...' : ''));
  }
  if (other) notes.push(other + ' file(s) in the folder aren\'t .jpg, so they were skipped. The station only shows JPEGs.');
  if (tooBig) notes.push(tooBig + ' photo(s) are over 48 KB: the dashboard shows them, but the station may not. Re-add them on the dashboard to shrink them.');
  const summary = linked + ' linked, ' + kept + ' already linked, ' + missing + ' item(s) with no photo, ' +
                  files.size + ' .jpg file(s) in ' + folders.length + ' folder(s).';
  return { linked, kept, missing, summary, notes };
}
