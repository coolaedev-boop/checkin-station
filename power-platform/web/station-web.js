/* Power Automate-hosted dashboard adapter.
 * A "Station Web" flow serves this page (GET); a "Station Web API" flow on the same host takes the POSTs.
 * Access is by access code (viewer or editor); the flow decides the role and the Excel executor
 * enforces what each role may call. Nothing secret is stored in this file. */
(function (root) {
  'use strict';
  const reads = new Set(['getDashboard', 'getItemImage', 'getItemImages']);
  const edits = new Set(['getAdminData','saveRecord','saveStudents','saveItems','setArchived','setArchivedMany','saveCategories','startNewYear','checkInItem','unlockStation','uploadFirmware','setFirmwareTarget']);
  const KEY = 'station.access.v1';
  const inFlight = new Map(), retryIds = new Map();
  let queue = Promise.resolve();
  let auth = { code: '', name: '', role: '' };
  let gate = null;               // promise that resolves once a valid code has been entered

  // The deploy step replaces the placeholder with the API flow's URL. Both flows share one host, so there is no CORS.
  const API_URL = '__STATION_API_URL__';
  function apiUrl() { if (API_URL.indexOf('https://') !== 0) throw new Error('This page was not deployed with an API URL.'); return API_URL; }
  function uuid() {
    if (!root.crypto || !root.crypto.randomUUID) throw new Error('HTTPS and a modern browser are required.');
    return root.crypto.randomUUID();
  }
  function stored() { try { return JSON.parse(root.localStorage.getItem(KEY) || 'null'); } catch (e) { return null; } }
  function remember(v) { try { if (v) root.localStorage.setItem(KEY, JSON.stringify(v)); else root.localStorage.removeItem(KEY); } catch (e) { /* private mode */ } }

  // One POST to the flow. Resolves {status, body}; never throws on HTTP status.
  async function post(payload, timeoutMs) {
    const ctl = new AbortController(); const timer = setTimeout(() => ctl.abort(), timeoutMs || 110000);
    try {
      const res = await fetch(apiUrl(), { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(payload), cache: 'no-store', signal: ctl.signal });
      let body = null; try { body = await res.json(); } catch (e) { body = null; }
      return { status: res.status, body };
    } finally { clearTimeout(timer); }
  }

  // ---- access-code screen ------------------------------------------------------------------
  function showGate(message) {
    return new Promise(resolve => {
      const wrap = document.createElement('div');
      wrap.setAttribute('role', 'dialog'); wrap.setAttribute('aria-modal', 'true');
      wrap.style.cssText = 'position:fixed;inset:0;z-index:2147483000;background:#0f172a;color:#e2e8f0;display:flex;align-items:center;justify-content:center;font:16px/1.5 system-ui,-apple-system,Segoe UI,sans-serif;padding:16px';
      wrap.innerHTML = '<form style="background:#1e293b;border-radius:14px;padding:28px;max-width:26rem;width:100%;box-shadow:0 10px 40px rgba(0,0,0,.4)">' +
        '<h1 style="margin:0 0 4px;font-size:1.4rem">Equipment check-in</h1>' +
        '<p style="margin:0 0 18px;color:#94a3b8">Enter the access code you were given.</p>' +
        '<label style="display:block;font-size:.85rem;color:#94a3b8;margin-bottom:4px" for="sw-code">Access code</label>' +
        '<input id="sw-code" autocomplete="off" autocapitalize="characters" spellcheck="false" style="width:100%;box-sizing:border-box;padding:10px 12px;border-radius:8px;border:1px solid #475569;background:#0f172a;color:#f8fafc;font-size:1rem;letter-spacing:.06em">' +
        '<label style="display:block;font-size:.85rem;color:#94a3b8;margin:14px 0 4px" for="sw-name">Your name (shown in the change history)</label>' +
        '<input id="sw-name" autocomplete="name" maxlength="40" style="width:100%;box-sizing:border-box;padding:10px 12px;border-radius:8px;border:1px solid #475569;background:#0f172a;color:#f8fafc;font-size:1rem">' +
        '<label style="display:flex;gap:8px;align-items:center;margin:14px 0;color:#94a3b8;font-size:.9rem"><input id="sw-keep" type="checkbox" checked> Remember on this device</label>' +
        '<div id="sw-msg" role="alert" style="min-height:1.4em;color:#fca5a5;margin-bottom:8px"></div>' +
        '<button id="sw-go" type="submit" style="width:100%;padding:11px;border:0;border-radius:8px;background:#38bdf8;color:#0f172a;font-weight:700;font-size:1rem;cursor:pointer">Continue</button></form>';
      const attach = () => { document.body.appendChild(wrap); wrap.querySelector('#sw-code').focus(); };
      if (document.body) attach(); else document.addEventListener('DOMContentLoaded', attach, { once: true });
      const $ = id => wrap.querySelector(id);
      const prev = stored(); if (prev && prev.name) $('#sw-name').value = prev.name;
      if (message) $('#sw-msg').textContent = message;
      wrap.querySelector('form').addEventListener('submit', async ev => {
        ev.preventDefault();
        const code = $('#sw-code').value.trim().toUpperCase(), name = $('#sw-name').value.trim().slice(0, 40);
        if (!code) { $('#sw-msg').textContent = 'Type your access code.'; return; }
        $('#sw-go').disabled = true; $('#sw-go').textContent = 'Checking…'; $('#sw-msg').textContent = '';
        try {
          const r = await post({ code, name, method: 'getDashboard', args: [] }, 100000);
          if (r.status === 200 && r.body && (r.body.role === 'viewer' || r.body.role === 'editor')) {
            auth = { code, name, role: r.body.role };
            if ($('#sw-keep').checked) remember({ code, name }); else remember({ name });
            wrap.remove(); resolve(); return;
          }
          $('#sw-msg').textContent = r.status === 403 ? 'That code is not right.' : 'The service is busy. Try again in a moment.';
        } catch (e) { $('#sw-msg').textContent = 'Could not reach the service. Check your connection and try again.'; }
        $('#sw-go').disabled = false; $('#sw-go').textContent = 'Continue';
      });
    });
  }
  async function ensureAuth(message) {
    if (auth.role) return;
    if (!gate) {
      gate = (async () => {
        const s = stored();
        if (s && s.code && !message) {
          try { const r = await post({ code: s.code, name: s.name || '', method: 'getDashboard', args: [] }, 100000);
            if (r.status === 200 && r.body && r.body.role) { auth = { code: s.code, name: s.name || '', role: r.body.role }; return; }
            if (r.status !== 403) throw new Error('Service unavailable. Reload to retry.');
          } catch (e) { if (!/unavailable/.test(String(e.message))) { /* offline: fall through to the form */ } else throw e; }
          remember({ name: s.name || '' });
        }
        await showGate(message);
      })().finally(() => { gate = null; });
    }
    return gate;
  }
  function signOut() { remember({ name: auth.name }); auth = { code: '', name: '', role: '' }; root.location.reload(); }

  // ---- RPC (same shape the Google dashboard used) --------------------------------------------
  async function call(method, args) {
    if (method === 'getSession') { await ensureAuth(); return { email: auth.name || (auth.role === 'editor' ? 'Editor' : 'Viewer'), canEdit: auth.role === 'editor', schoolSheetUrl: '' }; }
    if (!reads.has(method) && !edits.has(method)) throw new Error('Unknown operation: ' + method);
    const read = reads.has(method) || method === 'getAdminData';
    const key = JSON.stringify([method, args]);
    if (inFlight.has(key)) return inFlight.get(key);
    const payload = { method, args };
    if (!read) { if (!retryIds.has(key)) retryIds.set(key, uuid()); payload.requestId = retryIds.get(key); }
    const perform = async () => {
      await ensureAuth();
      for (let attempt = 0; attempt < 2; attempt++) {
        let r;
        try { r = await post({ ...payload, code: auth.code, name: auth.name }); }
        catch (e) { throw new Error('The service did not confirm this request. Retry to check the same operation safely.'); }
        if (r.status === 403) { auth = { code: '', name: auth.name, role: '' }; remember({ name: auth.name }); await ensureAuth('Your access code was changed or is no longer valid.'); continue; }
        if (r.status !== 200 || !r.body || typeof r.body.result !== 'string') {
          if (r.body && r.body.code === 'capacity') throw new Error('The workbook is full. An administrator must archive data.');
          throw new Error('The service did not confirm this request. Retry to check the same operation safely.');
        }
        const result = JSON.parse(r.body.result);
        retryIds.delete(key); // a business rejection is still a confirmed answer
        if (read && result && result.ok === false) throw new Error(result.error || 'Request rejected.');
        return result;
      }
      throw new Error('Not signed in.');
    };
    const promise = queue.then(perform);
    queue = promise.catch(() => {});
    inFlight.set(key, promise);
    promise.then(() => inFlight.delete(key), () => inFlight.delete(key));
    return promise;
  }
  function runner(success, failure) {
    return new Proxy({}, { get(_t, method) {
      if (method === 'withSuccessHandler') return fn => runner(fn, failure);
      if (method === 'withFailureHandler') return fn => runner(success, fn);
      return (...args) => call(String(method), args).then(success || (() => {}), failure || (err => console.error(err)));
    } });
  }
  root.stationPlatform = {
    get run() { return runner(); },
    signOut,
    history: { push(_s, _p, hash) { root.history.pushState(null, '', '#' + encodeURIComponent(hash)); },
      setChangeHandler(fn) { const changed = () => fn({ location: { hash: decodeURIComponent(root.location.hash.slice(1)) } }); root.addEventListener('popstate', changed); root.addEventListener('hashchange', changed); } },
    url: { getLocation(fn) { fn({ hash: decodeURIComponent(root.location.hash.slice(1)) }); } }
  };
  // A small "Switch code" link so a shared computer can be handed to someone with a different code.
  document.addEventListener('DOMContentLoaded', () => {
    const a = document.createElement('a'); a.href = '#'; a.textContent = 'Switch access code';
    a.style.cssText = 'position:fixed;left:8px;bottom:6px;font:11px system-ui,sans-serif;color:#94a3b8;opacity:.7;z-index:50';
    a.addEventListener('click', e => { e.preventDefault(); signOut(); });
    document.body.appendChild(a);
  });
})(window);
