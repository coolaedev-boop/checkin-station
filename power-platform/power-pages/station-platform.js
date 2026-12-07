/* Power Pages RPC adapter. Secrets and authorization decisions stay in flows. */
(function (root) {
  'use strict';
  const config = document.getElementById('station-config');
  const cfg = config ? config.dataset : {};
  const reads = new Set(['getDashboard', 'getItemImage', 'getItemImages']);
  const edits = new Set(['getAdminData','saveRecord','saveStudents','saveItems','setArchived','setArchivedMany','saveCategories','startNewYear','checkInItem','unlockStation','uploadFirmware','setFirmwareTarget']);
  const inFlight = new Map(), retryIds = new Map();
  let queue = Promise.resolve();
  function uuid() {
    if (!root.crypto || !root.crypto.randomUUID) throw new Error('HTTPS and a modern browser are required.');
    return root.crypto.randomUUID();
  }
  function normalize(response) {
    let value = typeof response === 'string' ? JSON.parse(response) : response;
    if (!value || typeof value.result !== 'string') throw new Error('Flow must return a Text output named result.');
    return JSON.parse(value.result);
  }
  function call(method, args) {
    if (method === 'getSession') return Promise.resolve({email:cfg.email || '', canEdit:cfg.canEdit === 'true', schoolSheetUrl:cfg.workbookUrl || ''});
    if (!reads.has(method) && !edits.has(method)) return Promise.reject(new Error('Unknown operation: '+method));
    const read = reads.has(method) || method === 'getAdminData';
    const key = JSON.stringify([method,args]);
    if (inFlight.has(key)) return inFlight.get(key);
    const flow = reads.has(method) ? cfg.viewerFlow : cfg.editorFlow;
    if (!/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i.test(flow || '')) return Promise.reject(new Error('Configure this site’s viewer and editor flow IDs.'));
    const request = {method,args};
    if (!read) {
      if (!retryIds.has(key)) retryIds.set(key,uuid());
      request.requestId = retryIds.get(key);
    }
    const perform = () => new Promise((resolve,reject) => {
      if (!root.shell || !root.shell.ajaxSafePost) { reject(new Error('Power Pages shell is missing. Enable the page template’s website header and footer.')); return; }
      root.shell.ajaxSafePost({type:'POST',url:'/_api/cloudflow/v1.0/trigger/'+flow,
        data:{eventData:JSON.stringify({request:JSON.stringify(request)})},timeout:110000})
        .done(response => {
          try {
            const result = normalize(response);
            // Successful transport means it is safe to discard the retry ID even for a business rejection.
            retryIds.delete(key);
            if (read && result && result.ok === false) throw new Error(result.error || 'Request rejected.');
            resolve(result);
          } catch (e) { reject(e); }
        })
        .fail(xhr => reject(new Error(xhr && (xhr.status === 401 || xhr.status === 403)
          ? 'Sign in with an authorized school account.'
          : 'The flow did not confirm this request. Retry to check the same operation safely.')));
    });
    // One request per browser at a time. The executor serializes all browsers and devices globally.
    const promise = queue.then(perform);
    queue = promise.catch(() => {});
    inFlight.set(key,promise);
    promise.then(() => inFlight.delete(key), () => inFlight.delete(key));
    return promise;
  }
  function runner(success, failure) {
    return new Proxy({}, {get(_target,method) {
      if (method === 'withSuccessHandler') return fn => runner(fn,failure);
      if (method === 'withFailureHandler') return fn => runner(success,fn);
      return (...args) => call(String(method),args).then(success || (() => {}),failure || (err => console.error(err)));
    }});
  }
  root.stationPlatform = {
    get run() { return runner(); },
    history:{push(_state,_params,hash) { root.history.pushState(null,'','#'+encodeURIComponent(hash)); },
      setChangeHandler(fn) { const changed=()=>fn({location:{hash:decodeURIComponent(root.location.hash.slice(1))}});root.addEventListener('popstate',changed);root.addEventListener('hashchange',changed); }},
    url:{getLocation(fn) { fn({hash:decodeURIComponent(root.location.hash.slice(1))}); }}
  };
})(window);
