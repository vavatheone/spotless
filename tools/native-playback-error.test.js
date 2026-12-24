const test=require("node:test"),assert=require("node:assert/strict");
const fs=require("node:fs"),vm=require("node:vm"),path=require("node:path");
const source=fs.readFileSync(path.join(__dirname,"../build/016-adskip/frontend/standalone/spotifytv.standalone.js"),"utf8");
const start=source.indexOf("fc=function")+3,end=source.indexOf(",vc=function",start);
assert.ok(start>3 && end>start);
function run(request,flag,payload,active=true){
 let resolved,rejected;
 const window=active?{__spotlessAdReport(){}}:{};
 const uc={7:[v=>resolved=v,v=>rejected=v,request]};
 const callback=vm.runInNewContext("("+source.slice(start,end)+")",{window,uc,rc:(_,v)=>v,ac:{}});
 callback(7,flag,payload);
 return {window,uc,resolved,rejected};
}
test("captures numeric playback rejection while preserving bridge semantics",()=>{
 const r=run({func:10},true,13);
 assert.equal(r.window.__spotlessAdError,13);assert.equal(r.rejected,true);assert.equal(r.uc[7],undefined);
 const p=run({ns:"play",func:1},true,1001);
 assert.equal(p.window.__spotlessAdError,1001);
});
test("ignores unrelated responses, success, and nonnumeric payloads",()=>{
 for(const r of [run({func:9},true,13),run({func:10},false,13),run({func:10},true,{}),run({func:10},true,13,false)])
   assert.equal(r.window.__spotlessAdError,undefined);
});
