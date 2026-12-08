'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');
const source = fs.readFileSync(path.join(__dirname,'../app/static/learn.js'),'utf8');
function fixture() {
  const node = () => ({hidden:true,addEventListener(type,fn){assert.equal(type,'click');this.click=fn;}});
  const controls=node(), prev=node(), next=node(), reset=node(), progress=node();
  const stages=Array.from({length:4},()=>({hidden:false})), details=[{open:true},{open:true}];
  const map={'.lesson-controls':controls,'[data-prev]':prev,'[data-next]':next,'[data-reset]':reset,'[data-progress]':progress};
  return {controls,prev,next,reset,progress,stages,details,querySelector:key=>map[key],querySelectorAll:key=>key==='[data-stage]'?stages:details};
}
const first=fixture(), second=fixture(), malformed=fixture();malformed.querySelector=()=>null;
vm.runInNewContext(source,{document:{querySelectorAll:()=>[first,second,malformed]}});
const check=(f,n)=>{assert.equal(f.progress.textContent,`Step ${n} of 4`);assert.deepEqual(f.stages.map(s=>s.hidden),[1,2,3,4].map(i=>i!==n));assert.equal(f.prev.disabled,n===1);assert.equal(f.next.disabled,n===4);};
check(first,1);check(second,1);assert.equal(first.controls.hidden,false);assert.equal(malformed.controls.hidden,true);assert.ok(malformed.stages.every(x=>!x.hidden));
first.prev.click();check(first,1);for(let n=2;n<=4;n++){first.next.click();check(first,n);check(second,1);}
first.next.click();check(first,4);first.prev.click();check(first,3);first.reset.click();check(first,1);assert.ok(first.details.every(x=>!x.open));assert.ok(second.details.every(x=>x.open));
console.log('Guided practice: bounds, independent lessons, restart, no-JS-compatible malformed fallback passed.');
