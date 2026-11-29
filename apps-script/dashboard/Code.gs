// ============================================================================
//  DASHBOARD SCRIPT: runs on your SCHOOL account (a standalone project at
//  script.google.com). Serves Dashboard.html to school accounts only, pulls the
//  data from the station script on your personal Gmail, and passes edits from
//  the people in EDITOR_EMAILS back to it. SchoolSheet.gs (same project) keeps a
//  two-way copy of the data in a Google Sheet in your school Drive.
//
//  Deploy it as a web app:
//    Execute as: Me    Who has access: Anyone within <your school>
//
//  First time: fill in the constants, then run testConnection() and testAdmin()
//  from the editor. If they log data, deploy. Then run setupSchoolSheet() once.
//  If anything errors, the log says why.
//  After ANY edit: Deploy > Manage deployments > edit > New version > Deploy.
// ============================================================================

const STATION_URL     = 'https://script.google.com/macros/s/AKfycbyOCKsMcnDQ9KmwywxCDZmqNvZK2PCnuYys3erebqWrKwjhx97Xp84B97mNe9akDnuf/exec';  // the station script's /exec URL
const DASHBOARD_TOKEN = 'KCPq4GJ7zHdQmgkYaZmJcexTctpDdl@hMt%y9p2VVKY=';  // must match DASHBOARD_TOKEN in the station script
const ADMIN_TOKEN     = 'y2j%kSiDe^JxG+/Z$tD%0ZQ20+4xZwHyHBuH#$cjrddzz3x#VX8a71LF%xev%8tnR9FfkYdNRnf7m6lq#lCuBC7#i#Pfxg#bril8%46vrj/imQQqYPan%R6l5Qbzjg$JX5o@DBT4NJMiR+p#Tim$CFthu^wKH8@+xpXGWZu@5$=';      // must match ADMIN_TOKEN in the station script

// Who can open the dashboard. Google only shows this script a viewer's email when
// they're in the same Google Workspace as you, so other domains get turned away.
const DASHBOARD_DOMAINS = ['newtonstudents.org', 'newton.k12.ga.us'];

// Who can add and edit equipment, students, projects and firmware, on the dashboard
// and in the school Sheet. Everyone else who can open the dashboard sees it
// read-only. Full email addresses.
const EDITOR_EMAILS = ['johnsonmk0713@newtonstudents.org', 'watson.verda@newton.k12.ga.us'];

// The dashboard's Station page (firmware) asks for the same 6-digit PIN as Settings
// on the station. Five wrong tries locks that editor out for 5 minutes.
const STATION_PIN = '000000';   // must match SETTINGS_PIN in include/config.h

const CACHE_SECONDS = 10;   // viewers share one fetch per 10 s (the page refreshes every 10 s)

function viewer_() {
  let email = '';
  try {
    email = String(Session.getActiveUser().getEmail() || '').toLowerCase();
  } catch (err) {
    email = '';
  }
  const canView = email !== '' && DASHBOARD_DOMAINS.some(d => email.endsWith('@' + d.toLowerCase()));
  const canEdit = canView && EDITOR_EMAILS.some(e => e.trim().toLowerCase() === email);
  return { email, canView, canEdit };
}

function doGet() {
  if (!viewer_().canView) {
    return HtmlService.createHtmlOutput(
      '<p style="font:16px/1.5 system-ui,sans-serif;max-width:32rem;margin:48px auto;padding:0 16px">' +
      'Sign in with your Newton County Schools account to see the equipment dashboard.</p>')
      .setTitle('Equipment check-in')
      .addMetaTag('viewport', 'width=device-width, initial-scale=1');
  }
  return HtmlService.createHtmlOutputFromFile('Dashboard')
    .setTitle('Equipment check-in')
    .addMetaTag('viewport', 'width=device-width, initial-scale=1')
    .addMetaTag('mobile-web-app-capable', 'yes')                // Add to Home Screen opens it like an app
    .addMetaTag('apple-mobile-web-app-capable', 'yes');
}

// ---- Called by Dashboard.html through google.script.run ----------------------------

function getSession() {
  const v = viewer_();
  if (!v.canView) throw new Error('Sign in with your school account to see the dashboard.');
  return { email: v.email, canEdit: v.canEdit, schoolSheetUrl: v.canEdit ? schoolSheetUrlSafe_() : '' };
}

function getDashboard() {
  if (!viewer_().canView) throw new Error('Sign in with your school account to see the dashboard.');

  const cache = CacheService.getScriptCache();
  const cached = cache.get('dashboard');
  if (cached) return JSON.parse(cached);

  const data = callStation_('GET', { action: 'dashboard' }, DASHBOARD_TOKEN);
  try {
    cache.put('dashboard', JSON.stringify(data), CACHE_SECONDS);
  } catch (err) {
    // over the cache's 100 KB limit: just skip caching
  }
  return data;
}

// An item photo as a data: URL, or '' if it has none. Cached by its hash, which
// changes whenever the photo does.
function getItemImage(barcode, hash) {
  if (!viewer_().canView) throw new Error('Sign in with your school account to see the dashboard.');
  const cache = CacheService.getScriptCache();
  if (hash) {
    const hit = cache.get('img:' + hash);
    if (hit) return hit;
  }
  const res = callStation_('GET', { action: 'image', barcode }, DASHBOARD_TOKEN, true);
  if (!res.ok) return '';
  const url = 'data:image/jpeg;base64,' + res.jpg;
  try {
    cache.put('img:' + res.hash, url, 21600);
  } catch (err) {
    // too big to cache: fine
  }
  return url;
}

// Many photos at once: [{barcode, hash}] -> {barcode: data: URL}. Cached photos come
// from here; the rest from the station script in one request, not one each.
function getItemImages(list) {
  if (!viewer_().canView) throw new Error('Sign in with your school account to see the dashboard.');
  list = (list || []).filter(x => x && x.barcode && x.hash).slice(0, 40);
  const cache = CacheService.getScriptCache();
  const hits = cache.getAll(list.map(x => 'img:' + x.hash));
  const out = {};
  const missing = [];
  list.forEach(x => {
    const hit = hits['img:' + x.hash];
    if (hit) out[x.barcode] = hit;
    else missing.push(x.barcode);
  });
  if (missing.length) {
    const res = callStation_('GET', { action: 'images', barcodes: missing.join(',') }, DASHBOARD_TOKEN, true);
    const put = {};
    Object.keys((res.ok && res.images) || {}).forEach(barcode => {
      const im = res.images[barcode];
      const url = 'data:image/jpeg;base64,' + im.jpg;
      out[barcode] = url;
      put['img:' + im.hash] = url;
    });
    try {
      if (Object.keys(put).length) cache.putAll(put, 21600);
    } catch (err) {
      // too big to cache: fine
    }
  }
  return out;
}

// ---- Editing (EDITOR_EMAILS only) ---------------------------------------------------
// Each returns the station's answer: {ok:true, ...}, or {ok:false, error, code} for a
// problem the editor can fix (duplicate barcode, someone else's newer edit, ...).

function getAdminData() {
  editor_();
  return callStation_('GET', { action: 'admin' }, ADMIN_TOKEN);
}

// key/modified are null for a new record. image: null = unchanged, '' = remove, else base64 JPEG.
// prefix: a new item with no barcode gets the next one for it (AVTF-004).
function saveRecord(table, key, modified, record, image, prefix) {
  return admin_({ op: 'save', table, key, modified, record, image, prefix });
}
function saveStudents(cls, names)          { return admin_({ op: 'saveMany', table: 'students', class: cls, names }); }

// Add several: up to 20 new items, [{record, image, prefix}]. Answers {ok, results}, one
// result per item in the same order; one can be refused (a duplicate barcode) on its own.
function saveItems(items) {
  const ops = (items || []).slice(0, 20).map(it =>
    ({ op: 'save', table: 'items', record: it.record, image: it.image, prefix: it.prefix }));
  const res = admin_({ op: 'batch', ops });
  if (res.ok) schoolApplySafe_('items', { ok: true, records: res.results.filter(r => r && r.ok).map(r => r.record) });
  return res;
}
function setArchived(table, key, archived) { return admin_({ op: archived ? 'archive' : 'restore', table, key }); }

// Select on the dashboard: archive (or restore) up to 200 records in one go. One that
// can't be (an item that's still out) is refused on its own: {ok, results}.
function setArchivedMany(table, keys, archived) {
  const ops = (keys || []).slice(0, 200).map(key => ({ op: archived ? 'archive' : 'restore', table, key }));
  const res = admin_({ op: 'batch', ops });
  if (res.ok) schoolApplySafe_(table, { ok: true, records: res.results.filter(r => r && r.ok).map(r => r.record) });
  return res;
}

// Friendly names for barcode categories (AVTF-CAM_ -> Cameras): the whole list, [{code, label}].
function saveCategories(categories) { return admin_({ op: 'setCategories', categories }); }

// New school year: {archiveLog, checkInAll, archiveStudents, archiveProjects, archiveItems, clearMetrics}.
// The school Sheet catches up on its next sync.
function startNewYear(steps) {
  const s = steps || {};
  return admin_({ op: 'reset', archiveLog: !!s.archiveLog, checkInAll: !!s.checkInAll, archiveStudents: !!s.archiveStudents,
                  archiveProjects: !!s.archiveProjects, archiveItems: !!s.archiveItems, clearMetrics: !!s.clearMetrics });
}
function checkInItem(barcode)              { return admin_({ op: 'checkIn', table: 'items', barcode }); }

// The Station page: every call carries the PIN, so skipping the PIN screen doesn't help.
function unlockStation(pin)                { return checkPin_(pin) || { ok: true }; }
function uploadFirmware(version, notes, bin, pin) { return checkPin_(pin) || admin_({ op: 'uploadFirmware', version, notes, bin }); }
function setFirmwareTarget(version, pin)   { return checkPin_(pin) || admin_({ op: 'setFirmwareTarget', version }); }

function editor_() {
  const v = viewer_();
  if (!v.canEdit) throw new Error('Only editors can change records. Ask to be added to EDITOR_EMAILS in the dashboard script.');
  return v;
}

// null when the PIN is right, else the refusal (code 'pin' tells the page to ask again).
function checkPin_(pin) {
  const v = editor_();
  const cache = CacheService.getScriptCache();
  const key = 'pinfails:' + v.email;
  const fails = Number(cache.get(key) || 0);
  if (fails >= 5) return { ok: false, error: 'Too many wrong PINs. Try again in 5 minutes.', code: 'pin' };
  if (String(pin || '') === STATION_PIN) {
    if (fails) cache.remove(key);
    return null;
  }
  cache.put(key, String(fails + 1), 300);
  return { ok: false, error: 'Wrong PIN. Try again.', code: 'pin' };
}

function admin_(payload) {
  const v = editor_();
  const res = callStation_('POST', Object.assign({ type: 'admin', editor: v.email }, payload), ADMIN_TOKEN, true);
  CacheService.getScriptCache().remove('dashboard');   // the live view shows the change on its next refresh
  if (payload.table) schoolApplySafe_(payload.table, res);  // and the school Sheet right away (SchoolSheet.gs)
  return res;
}

// GET puts params in the URL; POST sends them as JSON. Throws on anything a person
// has to fix in setup. With allowRejected, an {ok:false} answer is returned as-is.
function callStation_(method, params, token, allowRejected) {
  const options = { muteHttpExceptions: true, followRedirects: true };
  let url = STATION_URL;
  if (method === 'GET') {
    url += '?' + Object.keys(params).map(k => k + '=' + encodeURIComponent(params[k])).join('&') +
           '&token=' + encodeURIComponent(token);
  } else {
    options.method = 'post';
    options.contentType = 'application/json';
    options.payload = JSON.stringify(Object.assign({}, params, { token }));
  }
  const res = UrlFetchApp.fetch(url, options);
  let data;
  try {
    data = JSON.parse(res.getContentText());
  } catch (err) {
    throw new Error('The station script sent a web page, not data (HTTP ' + res.getResponseCode() +
                    '). Check STATION_URL, and that the station script is deployed to Anyone.');
  }
  if (data.ok) return data;
  if (data.error === 'forbidden') {
    throw new Error((token === ADMIN_TOKEN ? 'ADMIN_TOKEN' : 'DASHBOARD_TOKEN') + ' does not match the station script.');
  }
  if (allowRejected) return data;
  throw new Error('Station script error: ' + data.error);
}

// ---- Run these from the editor --------------------------------------------------------

// Asks for permissions, then checks every link in the chain: your email is allowed,
// the school lets this script fetch outside data, and the station script answers.
function testConnection() {
  Logger.log('Your email: ' + Session.getActiveUser().getEmail() +
             (viewer_().canView ? ' (allowed)' : ' (NOT in DASHBOARD_DOMAINS)'));
  const data = callStation_('GET', { action: 'dashboard' }, DASHBOARD_TOKEN);
  Logger.log('OK: ' + data.totalItems + ' items, ' + data.out.length + ' out, ' +
             data.logCount + ' log rows, station ' + (data.station ? 'has reported' : 'has not reported yet'));
}

// Checks that editing works: you're an editor, and ADMIN_TOKEN matches.
function testAdmin() {
  const v = viewer_();
  Logger.log('Your email: ' + v.email + (v.canEdit ? ' (editor)' : ' (NOT in EDITOR_EMAILS)'));
  const d = callStation_('GET', { action: 'admin' }, ADMIN_TOKEN);
  Logger.log('OK: ' + d.items.length + ' items, ' + d.students.length + ' students, ' + d.projects.length +
             ' projects, ' + d.firmware.length + ' firmware builds');
}

// SchoolSheet.gs (the two-way copy in a school Sheet) is optional: without it,
// everything else still works.
function schoolApplySafe_(table, res) {
  if (typeof schoolApply_ === 'function') schoolApply_(table, res);
}
function schoolSheetUrlSafe_() {
  return typeof schoolSheetUrl_ === 'function' ? schoolSheetUrl_() : '';
}
