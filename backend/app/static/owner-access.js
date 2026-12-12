'use strict';
(async () => {
  const status = document.getElementById('owner-access-status');
  const match = /^#token=([0-9a-f]{64})$/.exec(window.location.hash);
  // Remove the capability from browser history before any network exchange.
  window.history.replaceState(null, '', '/admin/owner-access');
  if (!match) { status.textContent = 'Open the current private owner link from File Manager.'; return; }
  try {
    const response = await fetch('/admin/owner-access', {method:'POST', credentials:'same-origin', cache:'no-store', redirect:'follow', headers:{'Content-Type':'application/octet-stream','X-Meshable-Admin':'owner-access-v1'}, body:match[1]});
    if (response.ok && response.redirected && new URL(response.url).origin === window.location.origin && new URL(response.url).pathname === '/admin') { window.location.replace('/admin'); return; }
    status.textContent = 'Owner access unavailable (' + response.status + '). Refresh setup and reopen the private owner file.';
  } catch (_) { status.textContent = 'Owner access failed. Refresh setup and reopen the private owner file.'; }
})();
