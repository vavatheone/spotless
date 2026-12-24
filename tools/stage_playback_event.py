"""Add a bounded playback-error display to the pinned selection diagnostic."""
from pathlib import Path
import hashlib, json, shutil, subprocess, sys
root=Path(__file__).resolve().parents[1]
base=root/'build/016-selection-diag'
out=root/'build/016-playback-event'
front=out/'frontend/standalone'; payload=out/'payload'
front.mkdir(parents=True,exist_ok=True); payload.mkdir(parents=True,exist_ok=True)
for p in (base/'payload').iterdir():
    if p.suffix=='.h' or p.name=='watcher.c': shutil.copyfile(p,payload/p.name)
shutil.copyfile(base/'frontend/spotifytv.js',out/'frontend/spotifytv.js')
for name in ('standalone-shim.js','selection-observer.js'):
    shutil.copyfile(base/'frontend/standalone'/name,front/name)
s=(base/'frontend/standalone/build_patch.py').read_text(encoding='utf-8')
observer=(root/'tools/playback-event-observer.js').read_text(encoding='utf-8').strip()
addition='    event_observer = '+repr(observer)+'\n'
addition+='    for kind, anchor in '+repr([('playback','r.onPlaybackError=function(e){'),('init','r.onPlaybackInitError=function(e){')]) + ':\n'
addition+='        edit("observe-"+kind+"-error", anchor, anchor+"(("+event_observer+")(e,"+repr(kind)+",window));")\n'
assert s.count('    ordered = sorted(edits)')==1
s=s.replace('    ordered = sorted(edits)',addition+'    ordered = sorted(edits)')
(front/'build_patch.py').write_text(s,encoding='utf-8')
subprocess.run([sys.executable,str(front/'build_patch.py')],check=True,stdout=subprocess.DEVNULL)
manifest=json.loads((front/'spotifytv.standalone.manifest.json').read_text(encoding='utf-8'))
old='82ce3b0a78c59985581c7fd413296f106595e3bc0241d5ebb461e07e27449d2f'
cache=(payload/'cache_format.h').read_text(encoding='utf-8')
assert cache.count(old)==1
(payload/'cache_format.h').write_text(cache.replace(old,manifest['patched_sha256']),encoding='utf-8')
print('Playback event diagnostic',manifest['patched_sha256'])
