"""Recreate the pinned session-only base used by the reversible diagnostics."""
from pathlib import Path
import hashlib, json, os, subprocess, sys
root=Path(__file__).resolve().parents[1]
env=os.environ.copy()
for key in list(env):
    if key.startswith('SPOTLESS_AD_'): del env[key]
subprocess.run([sys.executable,str(root/'tools/stage_85582b5.py')],cwd=root,env=env,
               check=True,stdout=subprocess.DEVNULL)
base=root/'build/016'; builder=base/'frontend/standalone/build_patch.py'
s=builder.read_text(encoding='utf-8')
a=s.index('    edit("filter-queued-ad-tracks"'); b=s.index('    ordered = sorted(edits)',a)
builder.write_text(s[:a]+s[b:],encoding='utf-8')
subprocess.run([sys.executable,str(builder)],check=True,stdout=subprocess.DEVNULL)
manifest=json.loads((base/'frontend/standalone/spotifytv.standalone.manifest.json').read_text())
expected='b90b324b49c57b291e620e4832e205816c109c5cd72ae7e703aed596ac1c7a71'
assert manifest['patched_sha256']==expected,manifest['patched_sha256']
cache=base/'payload/cache_format.h'; s=cache.read_text(encoding='utf-8')
import re
s,n=re.subn(r'(#define SP_PATCH_SHA\s+\\?\s*")[0-9a-f]{64}(" )',r'\g<1>'+expected+r'\2',s)
if not n:
    s,n=re.subn(r'(#define SP_PATCH_SHA\s+\\?\s*")[0-9a-f]{64}(")',r'\g<1>'+expected+r'\2',s)
assert n==1
cache.write_text(s,encoding='utf-8')
print('Session-only base verified',expected)
