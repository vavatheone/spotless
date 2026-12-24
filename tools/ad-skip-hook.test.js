const test=require("node:test"),assert=require("node:assert/strict");
const fs=require("node:fs"),vm=require("node:vm");
const hook=fs.readFileSync(__dirname+"/ad-skip-hook.js","utf8");
test("dispatches Next immediately for ads and falls back only to a queued song",()=>{
 let index=0,refs=[],timers=[],calls=0,contexts=[],messages=[];
 const window={__spotlessStatus:m=>messages.push(m)};
 const ctx={window,gr:{useRef(v){const i=index++;return refs[i] ||= {current:v}},useEffect:f=>f()},
 setTimeout:(f,ms)=>{timers.push({f,ms});return timers.length},clearTimeout(){}};
 const run=vm.runInNewContext("(function(e){"+hook+"})",ctx);
 const p={isAd:true,isPlaying:false,contextUri:"spotify:playlist:xyz",skipNext:()=>calls++,
 spotlessNextTrack:{type:"track",uri:"spotify:track:abc123",uid:"track-uid-1"},
 spotlessPlayContext:v=>contexts.push(v)};
 run(p);assert.equal(calls,1);assert.equal(messages[0],"ad queue types: empty");
 assert.equal(messages[1],"ad detected; dispatching Next");
 timers.find(t=>t.ms===4000).f();
 assert.deepEqual(JSON.parse(JSON.stringify(contexts)),[{contextUri:"spotify:playlist:xyz",sourceStart:"unknown",trackUID:"track-uid-1"}]);
 index=0;run(p);assert.equal(calls,1);
 p.isAd=false;index=0;run(p);
 timers.find(t=>t.ms===4000).f();assert.equal(contexts.length,1);
});
test("clears stale status outside ads and retains native error in fallback",()=>{
 let index=0,refs=[],timers=[],messages=[],cleared=0;
 const window={__spotlessStatus:m=>messages.push(m),__spotlessClearStatus:()=>cleared++};
 const ctx={window,gr:{useRef(v){const i=index++;return refs[i] ||= {current:v}},useEffect:f=>f()},
 setTimeout:(f,ms)=>{timers.push({f,ms});return timers.length},clearTimeout(){}};
 const run=vm.runInNewContext("(function(e){"+hook+"})",ctx);
 const p={isAd:true,skipNext(){window.__spotlessAdError=13}};
 run(p);timers.find(t=>t.ms===4000).f();
 assert.match(messages.at(-1),/no queued song available \(bridge error 13\)/);
 p.isAd=false;index=0;run(p);assert.equal(cleared,1);
});
test("uses the previously visible next song when an ad clears the queue",()=>{
 let index=0,refs=[],timers=[],contexts=[];
 const window={__spotlessStatus(){}};
 const ctx={window,gr:{useRef(v){const i=index++;return refs[i] ||= {current:v}},useEffect:f=>f()},
 setTimeout:(f,ms)=>{timers.push({f,ms});return timers.length},clearTimeout(){}};
 const run=vm.runInNewContext("(function(e){"+hook+"})",ctx);
 const track=(uri,uid)=>({type:"track",uri,uid});
 run({isAd:false,currentTrack:track("spotify:track:aaa","uid-a"),spotlessNextTrack:track("spotify:track:bbb","uid-b"),contextUri:"spotify:playlist:xyz"});
 index=0;run({isAd:true,contextUri:"spotify:playlist:xyz",skipNext(){},spotlessPlayContext:v=>contexts.push(v)});
 timers.find(t=>t.ms===4000).f();
 assert.deepEqual(JSON.parse(JSON.stringify(contexts)),[{contextUri:"spotify:playlist:xyz",sourceStart:"unknown",trackUID:"uid-b"}]);
});
test("does not reuse a queued song from a different context",()=>{
 let index=0,refs=[],timers=[],calls=0;
 const ctx={window:{},gr:{useRef(v){const i=index++;return refs[i] ||= {current:v}},useEffect:f=>f()},
 setTimeout:(f,ms)=>{timers.push({f,ms});return timers.length},clearTimeout(){}};
 const run=vm.runInNewContext("(function(e){"+hook+"})",ctx);
 run({isAd:false,currentTrack:{type:"track",uri:"spotify:track:aaa",uid:"uid-a"},spotlessNextTrack:{type:"track",uri:"spotify:track:bbb",uid:"uid-b"},contextUri:"old"});
 index=0;run({isAd:true,contextUri:"new",skipNext(){},spotlessPlayContext(){calls++}});
 timers.find(t=>t.ms===4000).f();assert.equal(calls,0);
});
test("uses the track URI when the queued track has no UID",()=>{
 let index=0,refs=[],timers=[],contexts=[];
 const ctx={window:{},gr:{useRef(v){const i=index++;return refs[i] ||= {current:v}},useEffect:f=>f()},
 setTimeout:(f,ms)=>{timers.push({f,ms});return timers.length},clearTimeout(){}};
 const run=vm.runInNewContext("(function(e){"+hook+"})",ctx);
 run({isAd:true,contextUri:"spotify:playlist:xyz",skipNext(){},
   spotlessNextTrack:{type:"track",uri:"spotify:track:bbb"},spotlessPlayContext:v=>contexts.push(v)});
 timers.find(t=>t.ms===4000).f();
 assert.deepEqual(JSON.parse(JSON.stringify(contexts)),[{contextUri:"spotify:track:bbb",sourceStart:"unknown"}]);
});
test("records whether the same ad persists after the playback request",()=>{
 let index=0,refs=[],timers=[],events=[];
 const ctx={window:{__spotlessTrace:m=>events.push(m)},gr:{useRef(v){const i=index++;return refs[i] ||= {current:v}},useEffect:f=>f()},
 setTimeout:(f,ms)=>{timers.push({f,ms});return timers.length},clearTimeout(){}};
 const run=vm.runInNewContext("(function(e){"+hook+"})",ctx);
 const p={isAd:true,currentTrack:{uid:"ad1"},spotlessNextTrack:{type:"track",uri:"spotify:track:bbb"},spotlessPlayContext(){}};
 run(p);timers.find(t=>t.ms===4000).f();timers.find(t=>t.ms===11500).f();
 assert.ok(events.includes("same ad still active after playback request"));
 index=0;run({...p,isAd:false});assert.ok(events.includes("ad state ended"));
});
