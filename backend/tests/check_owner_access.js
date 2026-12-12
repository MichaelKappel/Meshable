'use strict';
const assert = require('assert');
const fs = require('fs');
const vm = require('vm');
const path = require('path');
const source = fs.readFileSync(path.join(__dirname,'../app/static/owner-access.js'),'utf8');
(async()=>{
  for (const hash of ['#token='+'a'.repeat(64),'#token=bad','']) {
    let clean=false, calls=0, redirected=false;
    const status={textContent:''};
    const window={location:{hash,origin:'https://meshable.org',replace(p){assert.equal(p,'/admin');redirected=true;}},history:{replaceState(a,b,p){assert.equal(p,'/admin/owner-access');clean=true;}}};
    await vm.runInNewContext(source,{window,document:{getElementById(){return status;}},URL,fetch:async(url,options)=>{assert(clean);calls++;assert.equal(url,'/admin/owner-access');assert.equal(options.body,'a'.repeat(64));assert.equal(options.method,'POST');assert.equal(options.headers['X-Meshable-Admin'],'owner-access-v1');return {ok:true,redirected:true,url:'https://meshable.org/admin'};}});
    assert(clean);assert.equal(calls,hash.length===71?1:0);assert.equal(redirected,hash.length===71);
  }
  console.log('owner access browser-script contract passed');
})().catch(e=>{console.error(e);process.exitCode=1;});
