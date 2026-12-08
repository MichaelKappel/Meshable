"use strict";
// Local preflight only: no network, USB, persistence, or release authority.
const MeshablePlan = (() => {
  const names = ['bootloader.bin','partition-table.bin','meshable_native_probe.bin'];
  const max = 16 * 1024 * 1024;
  const keys = (o, ks) => o && typeof o === 'object' && !Array.isArray(o) && Object.keys(o).length === ks.length && ks.every(k=>Object.hasOwn(o,k));
  function validate(plan) {
    if (!keys(plan,['schema','classification','device','chip','flash_bytes','settings','parts']) || plan.schema!==1 || plan.classification!=='compile-only; not approved for flashing' || plan.device!=='lilygo-tlora-pager-lr1121' || plan.chip!=='ESP32-S3' || plan.flash_bytes!==max || !keys(plan.settings,['flash_mode','flash_size','flash_freq']) || plan.settings.flash_size!=='16MB' || !['qio','qout','dio','dout'].includes(plan.settings.flash_mode) || !['20m','26m','40m','80m'].includes(plan.settings.flash_freq) || !Array.isArray(plan.parts) || plan.parts.length!==3) throw Error('Invalid private candidate plan.');
    const seen=new Set(); let end=0;
    for (const part of plan.parts) {
      if (!keys(part,['file','offset','bytes','sha256']) || !names.includes(part.file) || seen.has(part.file) || !Number.isSafeInteger(part.offset) || part.offset<end || part.offset%4096!==0 || !Number.isSafeInteger(part.bytes) || part.bytes<=0 || part.offset+part.bytes>max || !/^[a-f0-9]{64}$/.test(part.sha256)) throw Error('Invalid or overlapping flash region.');
      seen.add(part.file); end=Math.ceil((part.offset+part.bytes)/4096)*4096;
    }
    if (plan.parts[0].file!=='bootloader.bin'||plan.parts[0].offset!==0||plan.parts[1].file!=='partition-table.bin'||plan.parts[1].bytes>4096||plan.parts[2].file!=='meshable_native_probe.bin'||plan.parts[2].offset%65536!==0) throw Error('Unexpected native layout.');
    return plan.parts;
  }
  async function verify(plan, files, subtle) {
    const parts=validate(plan);
    if (files.length!==3 || new Set(files.map(f=>f.name)).size!==3) throw Error('Select exactly the three named binary files.');
    for (const p of parts) {
      const f=files.find(x=>x.name===p.file);
      if (!f || f.size!==p.bytes) throw Error('Missing file or size mismatch: '+p.file);
      const buf=await f.arrayBuffer();
      if (buf.byteLength!==p.bytes) throw Error('File changed: '+p.file);
      const digest=Array.from(new Uint8Array(await subtle.digest('SHA-256',buf)),b=>b.toString(16).padStart(2,'0')).join('');
      if (digest!==p.sha256) throw Error('SHA-256 mismatch: '+p.file);
      if (p.file!=='partition-table.bin') {
        const a=new Uint8Array(buf);
        if (a.length<24 || a[0]!==0xe9 || a[12]!==9 || a[13]!==0) throw Error('Invalid ESP32-S3 image header: '+p.file);
      }
    }
    return parts;
  }
  return {validate,verify};
})();
if(typeof module!=='undefined') module.exports=MeshablePlan;
if(typeof document!=='undefined') (()=>{
  const plan=document.getElementById('plan-file'), bins=document.getElementById('plan-binaries'), status=document.getElementById('plan-status'), button=document.getElementById('verify-plan'), output=document.getElementById('plan-parts');
  let generation=0;
  function reset(){generation++;output.textContent='';status.textContent='Choose the private plan and its three files.';button.disabled=!plan.files.length||bins.files.length!==3||!globalThis.crypto?.subtle;}
  plan.addEventListener('change',reset);bins.addEventListener('change',reset);
  button.addEventListener('click',async()=>{
    const seq=++generation;button.disabled=true;output.textContent='';status.textContent='Checking sizes, offsets and SHA-256…';
    try{
      if(plan.files.length!==1||plan.files[0].size>65536)throw Error('Plan too large or missing.');
      const data=JSON.parse(await plan.files[0].text());
      const parts=await MeshablePlan.verify(data,Array.from(bins.files),crypto.subtle);
      if(seq!==generation)return;
      output.textContent=parts.map(p=>`${p.file}  @ 0x${p.offset.toString(16)}  ·  ${p.bytes} bytes`).join('\n');
      status.textContent='All three files match the supplied plan. Compile-only consistency — NOT approval to flash.';
    }catch(e){if(seq===generation)status.textContent='Check failed: '+e.message;}
    finally{if(seq===generation)button.disabled=false;}
  });
  reset();if(!globalThis.crypto?.subtle)status.textContent='Secure context required (HTTPS or localhost).';
})();
