from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
import hashlib, json, shutil, subprocess, time, zipfile, zlib

root=Path(__file__).resolve().parent
payload=root/'downloads'
payload.mkdir(exist_ok=True)
repo='distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined'
previous='v0.3.95-community-replays.71'
tag='v0.3.95-community-replays.72'
recipe=json.loads((root/'recipe.json').read_text())
manifest={name:digest for digest,name in (line.split() for line in (root/'SHA256SUMS.txt').read_text().splitlines())}
def api(args):
    return subprocess.check_output(['gh',*args,'--repo',repo],text=True)
def assets():
    r=json.loads(api(['release','view',tag,'--json','assets,isDraft']))
    assert r['isDraft']
    return {i['name']:i for i in r['assets'] if i['state']=='uploaded'}
def hashfile(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        while data:=f.read(1024*1024): h.update(data)
    return h.hexdigest()
def download(version,name):
    print('Downloading',name,flush=True)
    api(['release','download',version,'--pattern',name,'--dir',str(payload)])
    return payload/name
def upload(path, expected):
    assert hashfile(path)==expected, path.name
    ready=assets().get(path.name)
    if ready:
        assert ready['digest']=='sha256:'+expected
        return
    print('Uploading verified',path.name,flush=True)
    api(['release','upload',tag,str(path)])
def track(name):
    if name not in existing:
        upload(download(previous,name),manifest[name])
    else:
        assert existing[name]['digest']=='sha256:'+manifest[name]
assert len(recipe['older'])==8 and len(manifest)==20
existing=assets()
with ThreadPoolExecutor(3) as pool:
    list(pool.map(track,[n for n in manifest if n.startswith('Initial-D-Track-')]))
upload(root/'SHA256SUMS.txt',hashfile(root/'SHA256SUMS.txt'))
assert hashfile(download(previous,recipe['base']))==recipe['baseHash']
for _ in range(100):
    if recipe['patch'] in assets(): break
    time.sleep(15)
else: raise TimeoutError('Waiting for the tested .71 patch upload')
download(tag,recipe['patch'])
assert hashfile(payload/recipe['patch'])==manifest[recipe['patch']]
with ExitStack() as stack:
    raw={k:stack.enter_context((payload/recipe[k]).open('rb')) for k in ['base','patch']}
    raw['literal']=stack.enter_context((root/'metadata.bin').open('rb'))
    zips={k:stack.enter_context(zipfile.ZipFile(payload/recipe[k])) for k in ['base','patch']}
    def rebuild(commands,name):
        path=payload/name
        with path.open('wb') as out:
            for op,*args in commands:
                if op=='compress':
                    source,member,level=args
                    codec=zlib.compressobj(level,zlib.DEFLATED,-15)
                    with zips[source].open(member) as src:
                        while chunk:=src.read(512*1024): out.write(codec.compress(chunk))
                    out.write(codec.flush())
                else:
                    at,count=args
                    src=raw[op];src.seek(at)
                    while count:
                        chunk=src.read(min(1024*1024,count))
                        if not chunk: raise EOFError(op)
                        out.write(chunk);count-=len(chunk)
        assert hashfile(path)==manifest[name], name+' did not match verified local archive'
        return path
    core=rebuild(recipe['commands'],recipe['core'])
    raw['core']=stack.enter_context(core.open('rb'))
    zips['core']=stack.enter_context(zipfile.ZipFile(core))
    setup=rebuild(recipe['setup_commands'],recipe['setup'])
    for name,steps in recipe["older"].items():
        if name not in existing:
            path=rebuild(steps,name)
            upload(path,manifest[name])
    with ThreadPoolExecutor(2) as pool:
        list(pool.map(lambda f:upload(f,manifest[f.name]),[core,setup]))
done=assets()
expected=dict(manifest,**{'SHA256SUMS.txt':hashfile(root/'SHA256SUMS.txt')})
assert set(done)==set(expected),sorted(set(done)^set(expected))
for name,digest in expected.items():
    assert done[name]['digest']=='sha256:'+digest,name
print('All release assets matched the verified local archives.')

