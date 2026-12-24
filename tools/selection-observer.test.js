"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const { test } = require("node:test");
const observe = vm.runInNewContext("(" + fs.readFileSync("tools/selection-observer.js","utf8") + ")", {Number});
function root() {
  const elements = {};
  const body = {appendChild(e){elements[e.id]=e;e.parentNode=this;},
    removeChild(e){delete elements[e.id];}};
  return {document:{body, getElementById:id=>elements[id],
    createElement:()=>({style:{}})}, setTimeout:()=>1,clearTimeout:()=>{},
    message:()=>elements["spotless-selection-diagnostic"]?.textContent};
}
test("returns the same promise and calls the request once",async()=>{
  const r=root(), p=Promise.resolve(1); let calls=0;
  assert.equal(observe(()=>{calls++;return p;},r),p);
  await p; assert.equal(calls,1); assert.match(r.message(),/request accepted/);
});
test("preserves rejection and displays only numeric codes",async()=>{
  const r=root(), error={code:42,token:"never shown"}, p=Promise.reject(error);
  assert.equal(observe(()=>p,r),p);
  await assert.rejects(p,e=>e===error);
  assert.equal(r.message(),"Spotless selection: request rejected (42)");
});
test("preserves synchronous errors",()=>{
  const r=root(), error=Error("private");
  assert.throws(()=>observe(()=>{throw error;},r),e=>e===error);
  assert.equal(r.message(),"Spotless selection: request threw");
});
test("diagnostics cannot break the request",async()=>{
  const r=root(); r.document=null;
  const p=Promise.resolve(7); assert.equal(observe(()=>p,r),p); assert.equal(await p,7);
});
