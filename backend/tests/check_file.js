const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const {webcrypto} = require('node:crypto');
const path = require('node:path');
const script = fs.readFileSync(path.join(__dirname, '../app/static/file-check.js'), 'utf8');
function fixture(secure = true, crypto = webcrypto) {
  const ids = ['firmware-file','expected-sha256','computed-sha256','file-status'];
  const e = Object.fromEntries(ids.map(id => [id,{files:[],value:'',textContent:'',addEventListener(name, fn){this[name]=fn;}}]));
  vm.runInNewContext(script,{document:{getElementById:id=>e[id]},window:{isSecureContext:secure},crypto});
  return {file:e[ids[0]],expected:e[ids[1]],digest:e[ids[2]],status:e[ids[3]]};
}
const abc = new Uint8Array([97,98,99]);
const hash = 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad';
const selected = {size:3,arrayBuffer:async()=>abc.buffer};
(async()=>{
  const {file,expected,digest,status}=fixture();
  file.files=[selected]; await file.change(); assert.equal(digest.textContent,hash);
  expected.value=hash.toUpperCase(); expected.input(); assert.match(status.textContent,/matches.*does not establish/);
  expected.value='a'.repeat(64); expected.input(); assert.match(status.textContent,/mismatch/);
  expected.value='bad'; expected.input(); assert.match(status.textContent,/64-character/);
  file.files=[{size:16*1024*1024+1,arrayBuffer(){throw Error('must not read')}}]; await file.change(); assert.match(status.textContent,/16 MiB/); assert.equal(digest.textContent,'—');
  file.files=[{size:0}]; await file.change(); assert.match(status.textContent,/nonempty/);
  file.files=[{size:3,arrayBuffer:async()=>{throw Error('read')}}]; await file.change(); assert.match(status.textContent,/Unable/);
  let resolve; file.files=[{size:3,arrayBuffer:()=>new Promise(r=>resolve=r)}]; const pending=file.change(); file.files=[]; await file.change(); resolve(abc.buffer); await pending; assert.equal(digest.textContent,'—'); assert.equal(status.textContent,'No file selected.');
  const insecure=fixture(false); insecure.file.files=[selected]; await insecure.file.change(); assert.match(insecure.status.textContent,/secure browser/);
  console.log('Local file checks passed: known SHA-256, match, mismatch, invalid reference, size limits, read error, stale selection, insecure context.');
})().catch(e=>{console.error(e);process.exitCode=1;});
