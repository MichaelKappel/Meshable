'use strict';
(() => {
  const hostCheck=document.getElementById('build-host-check'), hostStatus=document.getElementById('build-host-status'), hostReport=document.getElementById('build-host-report');
  hostCheck.addEventListener('click',async()=>{
    if(hostCheck.disabled)return;
    hostCheck.disabled=true;hostReport.textContent='';hostStatus.textContent='Testing this hosting environment…';
    try{
      const r=await fetch('/admin/api/build-host',{method:'POST',credentials:'same-origin',cache:'no-store',headers:{'Content-Type':'application/octet-stream','X-Meshable-Admin':'build-host-v1'},body:'check'});
      if(!r.ok)throw Error('Hosting test unavailable ('+r.status+'). Verify deployment and owner access.');
      hostReport.textContent=JSON.stringify(await r.json(),null,2);
      hostStatus.textContent='Observations returned. Build and flashing remain locked.';
    }catch(e){hostStatus.textContent=e.message;}finally{hostCheck.disabled=false;}
  });
  const candidateControls=document.getElementById('candidate-controls');
  if (!candidateControls || candidateControls.hidden) return;
  const plan=document.getElementById('admin-plan'), bins=document.getElementById('admin-bins'), upload=document.getElementById('admin-upload'), status=document.getElementById('admin-status'), list=document.getElementById('admin-list');
  const reviewFile=document.getElementById('review-file'), reviewUpload=document.getElementById('review-upload'), reviewStatus=document.getElementById('review-status'), reviewDetails=document.getElementById('review-details');
  let busy=false, selected=null, revision=0, reviewing=false;
  const reviewReady=()=>{reviewUpload.disabled=reviewing||!selected||reviewFile.disabled||reviewFile.files.length!==1;};
  async function inspect(name){
    const rev=++revision; selected=null;reviewFile.disabled=true;reviewFile.value='';reviewReady();reviewDetails.textContent='';reviewStatus.textContent='Revalidating exact candidate…';
    try{
      const r=await fetch('/admin/api/candidate/'+name,{credentials:'same-origin',cache:'no-store'});
      if(!r.ok)throw Error('Stored bundle invalid or unavailable ('+r.status+').');
      const d=await r.json();if(rev!==revision)return;
      reviewStatus.textContent=d.review_status==='signature_valid'?'Signature valid — compile-only, NOT approved for flashing':d.review_status==='invalid_or_unavailable'?'Review invalid or verifier unavailable — NOT approved':'No valid signed review — NOT approved';
      reviewDetails.textContent=JSON.stringify(d,null,2);selected=name;reviewFile.disabled=!d.review_key_sha256||d.review_status!=='unsigned';reviewReady();
    }catch(e){if(rev===revision)reviewStatus.textContent=e.message;}
  }
  reviewFile.addEventListener('change',reviewReady);
  reviewUpload.addEventListener('click',async()=>{
    if(reviewing||!selected)return;const name=selected,rev=revision,f=reviewFile.files[0];if(!f||!f.size||f.size>8192){reviewStatus.textContent='Review file must be 1–8192 bytes.';return;}
    reviewing=true;reviewReady();
    try{const r=await fetch('/admin/api/candidate/'+name,{method:'POST',credentials:'same-origin',headers:{'Content-Type':'application/octet-stream','X-Meshable-Admin':'review-v1'},body:f});if(!r.ok)throw Error('Review rejected ('+r.status+').');if(rev===revision)await inspect(name);}
    catch(e){if(rev===revision)reviewStatus.textContent=e.message;}finally{reviewing=false;reviewReady();}
  });
  const bundle=document.getElementById('bundle-file'),bundleUpload=document.getElementById('bundle-upload'),bundleStatus=document.getElementById('bundle-status');
  const ready=()=>{upload.disabled=busy||plan.files.length!==1||bins.files.length!==3;bundleUpload.disabled=busy||bundle.files.length!==1;};
  bundle.addEventListener('change',ready);
  bundleUpload.addEventListener('click',async()=>{
    if(busy)return;const f=bundle.files[0];if(!f||!f.size||f.size>16908288){bundleStatus.textContent='Choose a bounded candidate ZIP.';return;}
    busy=true;ready();bundleStatus.textContent='Validating exact ZIP…';
    try{const r=await fetch('/admin/api/bundles',{method:'POST',credentials:'same-origin',headers:{'Content-Type':'application/octet-stream','X-Meshable-Admin':'bundle-v1'},body:f});if(!r.ok)throw Error('Server rejected ZIP ('+r.status+').');const d=await r.json();bundleStatus.textContent='Stored exact candidate SHA-256: '+d.sha256+' — not approved for flashing.';await refresh();await inspect(d.candidate);}
    catch(e){bundleStatus.textContent=e.message;}finally{busy=false;ready();}
  });
  plan.addEventListener('change',ready);bins.addEventListener('change',ready);
  async function refresh(){
    try{
      const r=await fetch('/admin/api/candidates',{credentials:'same-origin',cache:'no-store'});if(!r.ok)throw Error('List unavailable');
      const result=await r.json();list.replaceChildren();
      for(const name of result.candidates){if(!/^candidate-[a-f0-9]{32}\.zip$/.test(name))continue;const li=document.createElement('li'),a=document.createElement('a');a.href='/admin/download/'+name;a.textContent=name;const b=document.createElement('button');b.type='button';b.textContent='Inspect';b.addEventListener('click',()=>inspect(name));li.append(a,b);list.append(li);}
    }catch(e){list.textContent='Could not load private candidates.';}
  }
  upload.addEventListener('click',async()=>{
    if(busy)return;busy=true;ready();status.textContent='Checking and uploading private candidate…';
    try{
      const p=plan.files[0], files=Array.from(bins.files);if(!p||p.size>65536||files.length!==3)throw Error('Select valid plan and three files.');
      const ordered=['bootloader.bin','partition-table.bin','meshable_native_probe.bin'].map(name=>files.find(f=>f.name===name));
      if(ordered.some(f=>!f)||ordered.reduce((n,f)=>n+f.size,0)>16777216)throw Error('Wrong file names or size limit exceeded.');
      const prefix=new Uint8Array(4);new DataView(prefix.buffer).setUint32(0,p.size);
      const r=await fetch('/admin/api/candidates',{method:'POST',credentials:'same-origin',headers:{'Content-Type':'application/octet-stream','X-Meshable-Admin':'candidate-v1'},body:new Blob([prefix,p,...ordered])});
      if(!r.ok)throw Error('Server rejected the candidate ('+r.status+'). Check the private plan, hashes and storage capacity.');
      status.textContent='Validated and stored privately. Not approved for flashing.';await refresh();
    }catch(e){status.textContent=e.message;}finally{busy=false;ready();}
  });
  document.getElementById('admin-refresh').addEventListener('click',refresh);ready();refresh();
})();

// Private-file owner sessions are revoked on the server, not just in the browser.
const ownerLogout = document.getElementById('owner-logout');
if (ownerLogout) ownerLogout.addEventListener('click', async () => {
  ownerLogout.disabled = true;
  try {
    const response = await fetch('/admin/logout', {method:'POST', headers:{'X-Meshable-Admin':'logout-v1'}, credentials:'same-origin'});
    if (response.ok) { window.location.assign('/admin/setup'); return; }
  } catch (_) { /* Do not claim logout if request failed. */ }
  ownerLogout.disabled = false;
  ownerLogout.textContent = 'Sign-out not confirmed — retry';
});
