"""Stage only the 85582b5 build in build/016. Keep upstream's default target intact."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
HERE = ROOT / "frontend/standalone"
SKIP_VERSION = os.environ.get("SPOTLESS_AD_SKIP_VERSION", "15")
OUT = ROOT / "build" / (
    f"016-adskip-v{SKIP_VERSION}" if os.environ.get("SPOTLESS_AD_SKIP") == "1" else "016")
SOURCE = ROOT / "build" / "85582b5.js"
SHA = "46c765337789a1dcf06452e68e07c5061926b813773b94194169de13984f8535"
ORIGINAL = "bccd77047ca9bcda924c1de15f0d9990ce9eb420a5ea0733f5f75f27a47d5ebb"
OLD_RESULT = "a1657746d0b5d6df072fe95ee34d20fa6db9665578bc746eefc1d1aad05b52b4"
FRONT = OUT / "frontend/standalone"


def update(path, edits):
    text = path.read_text(encoding="utf-8")
    for old, new in edits:
        if old not in text:
            raise ValueError(f"{path.name}: missing {old}")
        text = text.replace(old, new)
    path.write_bytes(text.encode())


def main():
    if hashlib.sha256(SOURCE.read_bytes()).hexdigest() != SHA:
        raise ValueError("Unexpected Spotify TV frontend")
    for folder in ("payload", "tools", "frontend/standalone", "frontend/cache-analysis", "tests"):
        target = OUT / folder
        target.mkdir(parents=True, exist_ok=True)
        for f in (ROOT / folder).iterdir():
            if f.suffix in (".h", ".c", ".sh", ".py", ".js") and f.is_file():
                shutil.copyfile(f, target / f.name)
    shutil.copyfile(SOURCE, OUT / "frontend/spotifytv.js")
    # Isolate recovery data from the first release, including on upgrade.
    update(OUT / "payload/watcher.c", [('#define HOME "/data/spotless"', '#define HOME "/data/spotless-session"')])
    update(FRONT / "standalone-shim.js", [
        ("return this.sessionObservable.set(session).then(done);",
         (HERE / "session-refresh.js").read_text().strip()),
        ("cG, dG, TG and uG", "fG, vG, CG and mG"),
        ("})(cG, dG, TG, uG, lG, window);", "})(fG, vG, CG, mG, cG, window);")])
    update(FRONT / "test_patch.js", [
        ("cG: Base, dG: Ps5, TG: Linker, uG: Session", "fG: Base, vG: Ps5, CG: Linker, mG: Session"),
        ("lG() {}", "cG() {}")])
    with (FRONT / "test_patch.js").open("ab") as tests:
        tests.write((HERE / "session-refresh.test.js").read_bytes())
    update(FRONT / "build_patch.py", [
        (ORIGINAL, SHA), ("function OG(e)", "function PG(e)"),
        ('q$=W$,ji(', 'return ji('), ('q$=W$,window.__spotifyStandaloneController=W$,ji(',
                                        'return window.__spotifyStandaloneController=e,ji('),
        ("Tested on console with firmware 13.00", "Experimental 85582b5 for Spotify 01.016.000")])
    if os.environ.get("SPOTLESS_AD_SKIP") == "1":
        # The connected player component receives the native Next action and
        # the same isAd flag used by Spotify's own UI.
        hook = (ROOT / "tools/ad-skip-hook.js").read_text().strip()
        old = "function aH(e){"
        new = old + hook
        edit = "    ordered = sorted(edits)"
        addition = "    edit(" + repr("automatic-next-on-ad") + ", " + repr(old) + ", " + repr(new) + ")\n\n"
        # Opt-in fallback uses the actual queued song, never a guessed URI.
        mapping = "currentTrack:u,intent:d?n:{}"
        updated = "currentTrack:u,spotlessNextTracks:a.trackWindow.next_tracks,spotlessNextTrack:a.trackWindow.next_tracks&&a.trackWindow.next_tracks[0],intent:d?n:{}"
        actions = "lH={consumeIntent:tH,fastForward:wy.fastForward"
        action_new = "lH={spotlessPlayContext:wy.playContext,consumeIntent:tH,fastForward:wy.fastForward"
        addition += "    edit(" + repr("queue-track-fallback") + ", " + repr(mapping) + ", " + repr(updated) + ")\n"
        addition += "    edit(" + repr("bind-play-context") + ", " + repr(actions) + ", " + repr(action_new) + ")\n"
        boot = """(function(){
          window.__spotlessTrace=function(message){
            try {
          var key="spotless.adTrace.v15", storage=window.localStorage;
              var entries=JSON.parse(storage.getItem(key)||"[]");
              if(!Array.isArray(entries)) entries=[];
              entries.push({time:Date.now(),event:String(message).slice(0,100)});
              storage.setItem(key,JSON.stringify(entries.slice(-32)));
            } catch(ignore) {}
          };
          window.__spotlessStatus=function(message){
            var n=document.getElementById("spotless-startup-status");
            if(!n){n=document.createElement("div");n.id="spotless-startup-status";
              n.style.cssText="position:fixed;top:3%;left:3%;z-index:2147483647;background:#151515;color:white;padding:6px;font-size:15px;pointer-events:none";
              if(!document.body)return;document.body.appendChild(n);}
            n.textContent="Spotless: "+message;
          };
          window.__spotlessClearStatus=function(){
            var n=document.getElementById("spotless-startup-status");
            if(n&&n.parentNode)n.parentNode.removeChild(n);
          };
          function start(){window.__spotlessStatus("frontend loaded");}
          if(document.readyState==="loading")document.addEventListener("DOMContentLoaded",start,{once:true});
          else start();
        })();"""
        boot = boot.replace("spotless.adTrace.v15", "spotless.adTrace.v" + SKIP_VERSION)
        if os.environ.get("SPOTLESS_AD_NETWORK") == "1":
            boot = """(function(){
              window.__spotlessTrace=function(message){
                try {
                  var key="spotless.adTrace.vVERSION", storage=window.localStorage;
                  var entries=JSON.parse(storage.getItem(key)||"[]");
                  if(!Array.isArray(entries)) entries=[];
                  entries.push({time:Date.now(),event:String(message).slice(0,100)});
                  storage.setItem(key,JSON.stringify(entries.slice(-32)));
                } catch(ignore) {}
              };
            })();""".replace("VERSION", SKIP_VERSION)
            boot += "\n" + (ROOT / "tools/ad-request-filter.js").read_text(encoding="utf-8")
        update(FRONT / "build_patch.py", [("window.__spotifyStandaloneAuth=true;",
            json.dumps(boot)[1:-1] + "window.__spotifyStandaloneAuth=true;")])
        native_old = "a.nextTrack=function(){return this.bridge.nextTrack()}"
        native_new = """a.nextTrack=function(){
          var report=window.__spotlessAdReport;
          var result;
          try { result=this.bridge.nextTrack(); }
          catch(error) { if(report) report("Bridge threw"); throw error; }
          if(report) Promise.resolve(result).then(function(){report("Bridge resolved")},function(error){report("Bridge rejected" + (typeof window.__spotlessAdError === "number" ? " ("+window.__spotlessAdError+")" : ""))});
          return result;
        }"""
        addition += "    edit(" + repr("observe-native-next") + ", " + repr(native_old) + ", " + repr(native_new) + ")\n"
        bridge_old = "wc._execute(Ac.PLAY_CONTEXT,[e],Tc.PLAY,!0)"
        bridge_new = """wc._execute(Ac.PLAY_CONTEXT,[e],Tc.PLAY,!0).then(function(value){
          if(window.__spotlessAdReport) window.__spotlessAdReport("Queued song request resolved");
          return value;
        },function(error){
          if(window.__spotlessAdReport) window.__spotlessAdReport("Queued song request rejected" +
            (typeof window.__spotlessAdError === "number" ? " ("+window.__spotlessAdError+")" : ""));
          throw error;
        })"""
        addition += "    edit(" + repr("return-play-context-promise") + ", " + repr(bridge_old) + ", " + repr(bridge_new) + ")\n"
        # Preserve the numeric native error before the callback rejects with
        # the bridge's boolean error flag. Restrict capture to our actions.
        callback_old = "delete uc[e],n?o(n):a(t)"
        callback_new = """delete uc[e],n?((function(){
          var request=i[2], code=typeof t === "number" ? t : typeof n === "number" ? n : null;
          if(window.__spotlessAdReport && request &&
             ((!request.ns && (request.func===10||request.func===12))||(request.ns==="play" && request.func===1)) &&
             Number.isInteger(code) && code>=0 && code<=2000) window.__spotlessAdError=code;
        })(),o(n)):a(t)"""
        addition += "    edit(" + repr("capture-native-playback-error") + ", " + repr(callback_old) + ", " + repr(callback_new) + ")\n"
        if os.environ.get("SPOTLESS_AD_NETWORK") == "1":
            # Do not retry Next, play-context or seek: prior traces showed
            # those commands were acknowledged without ending the ad.
            old_fetch = "fetch(n,b)"
            new_fetch = "window.__spotlessFetch?window.__spotlessFetch(n,b):fetch(n,b)"
            addition = ("    edit(" + repr("filter-web-ad-requests") + ", " +
                        repr(old_fetch) + ", " + repr(new_fetch) + ")\n")
        update(FRONT / "build_patch.py", [(edit, addition + edit)])
        update(OUT / "payload/watcher.c", [
            ('/data/spotless-session', f'/data/spotless-adskip-v{SKIP_VERSION}')])
    subprocess.run([sys.executable, str(FRONT / "build_patch.py")], check=True)
    metadata = json.loads((FRONT / "spotifytv.standalone.manifest.json").read_text())
    urls = [("f1b1b7e", "85582b5"), ("dabde9b04d44f0f634b7", "825bf774a8bd6309d0b9")]
    update(OUT / "payload/cache_format.h", urls + [(ORIGINAL, SHA), (OLD_RESULT, metadata["patched_sha256"])])
    update(OUT / "tests/test_watcher.py", urls)
    # Use the same synthetic format-16 fixture as the native integration tests.
    sys.path.insert(0, str(OUT / "tests"))
    from test_watcher import fixture
    cache = OUT / "frontend/cache-analysis"
    (cache / "spotifytv-record.original").write_bytes(fixture(
        SOURCE.read_bytes(), "https://tv.scdn.co/ps5/v2/85582b5/js/spotifytv.js", b"testonly"))


if __name__ == "__main__":
    main()
