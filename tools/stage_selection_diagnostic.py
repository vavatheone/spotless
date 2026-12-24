"""Stage a reversible selection observer from the locally cached 85582b5 build."""
from pathlib import Path
import hashlib, json, shutil, subprocess
root=Path(__file__).resolve().parents[1]
base=root/"build/016"
out=root/"build/016-selection-diag"
front=out/"frontend/standalone"
payload=out/"payload"
front.mkdir(parents=True,exist_ok=True)
payload.mkdir(parents=True,exist_ok=True)
for f in (base/"payload").iterdir():
    if f.suffix==".h" or f.name=="watcher.c":
        shutil.copyfile(f,payload/f.name)
shutil.copyfile(base/"frontend/spotifytv.js",out/"frontend/spotifytv.js")
shutil.copyfile(base/"frontend/standalone/standalone-shim.js",front/"standalone-shim.js")
s=(base/"frontend/standalone/build_patch.py").read_text(encoding="utf-8")
observer=(root/"tools/selection-observer.js").read_text(encoding="utf-8").strip()
addition="""    request = "wc._execute(Ac.PLAY_CONTEXT,[e],Tc.PLAY,!0)"
    observer = (HERE / "selection-observer.js").read_text(encoding="utf-8").strip()
    edit("observe-selection-request", request, "((" + observer + ")(function(){return " + request + ";},window))")
    old_callback = "delete uc[e],n?o(n):a(t)"
    new_callback = """ + repr("""delete uc[e],n?((function(){
      var request=i && i[2], code=typeof t === "number" ? t : typeof n === "number" ? n : null;
      if(request && ((!request.ns && (request.func===10||request.func===12)) ||
         (request.ns==="play" && request.func===1)) &&
         Number.isInteger(code) && code>=0 && code<=2000) window.__spotlessSelectionCode=code;
    })(),o(n)):a(t)""") + """
    edit("observe-native-error-code", old_callback, new_callback)

"""
assert s.count("    ordered = sorted(edits)")==1
s=s.replace("    ordered = sorted(edits)",addition+"    ordered = sorted(edits)")
(front/"build_patch.py").write_text(s,encoding="utf-8")
shutil.copyfile(root/"tools/selection-observer.js",front/"selection-observer.js")
subprocess.run([__import__("sys").executable,str(front/"build_patch.py")],check=True,
               stdout=subprocess.DEVNULL)
manifest=json.loads((front/"spotifytv.standalone.manifest.json").read_text(encoding="utf-8"))
cache=(payload/"cache_format.h").read_text(encoding="utf-8")
old="b90b324b49c57b291e620e4832e205816c109c5cd72ae7e703aed596ac1c7a71"
assert cache.count(old)==1
(payload/"cache_format.h").write_text(cache.replace(old,manifest["patched_sha256"]),encoding="utf-8")
print("Selection diagnostic staged",manifest["patched_sha256"],manifest["patched_size"])
