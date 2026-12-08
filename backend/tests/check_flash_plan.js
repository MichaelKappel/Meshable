const assert=require('node:assert/strict');
const {webcrypto}=require('node:crypto');
const {validate,verify}=require('../app/static/flash-plan.js');
(async()=>{
  const image=new Uint8Array(24);image[0]=0xe9;image[12]=9;
  const files=['bootloader.bin','partition-table.bin','meshable_native_probe.bin'].map((name,i)=>({name,size:i===1?32:24,arrayBuffer:async()=>i===1?new Uint8Array(32).buffer:image.slice().buffer}));
  const parts=await Promise.all(files.map(async(f,i)=>({file:f.name,offset:[0,32768,65536][i],bytes:f.size,sha256:Buffer.from(await webcrypto.subtle.digest('SHA-256',await f.arrayBuffer())).toString('hex')})));
  const plan={schema:1,classification:'compile-only; not approved for flashing',device:'lilygo-tlora-pager-lr1121',chip:'ESP32-S3',flash_bytes:16777216,settings:{flash_mode:'dio',flash_size:'16MB',flash_freq:'80m'},parts};
  assert.equal((await verify(plan,files,webcrypto.subtle)).length,3);
  for(const mutation of [p=>p.classification='release',p=>p.parts[1].offset=0,p=>p.parts[2].file='../../app.bin',p=>p.parts[2].offset=65537,p=>p.parts[2].bytes=16777216,p=>p.parts[0].sha256='bad',p=>p.settings.erase_all=true]){const bad=structuredClone(plan);mutation(bad);assert.throws(()=>validate(bad));}
  await assert.rejects(verify(plan,files.slice(0,2),webcrypto.subtle));
  await assert.rejects(verify(plan,[{...files[0],arrayBuffer:async()=>new Uint8Array(24).buffer},...files.slice(1)],webcrypto.subtle),/SHA-256 mismatch/);
  await assert.rejects(verify(plan,[files[0],files[0],files[2]],webcrypto.subtle));
  console.log('Private flash plan: valid synthetic files, mutation, bounds, overlap, missing, duplicate and hash mismatch checks passed. No hardware or release proof.');
})().catch(e=>{console.error(e);process.exitCode=1});
