"""Check installed ABI data and load only our DLL. No game executable is run."""
from pathlib import Path as P
import ctypes as c
import hashlib,json,pefile,re,sys
if not __debug__: raise RuntimeError("Validation requires Python assertions")
root=P('E:/GTA/ModsDev/StoryExtensions')
assert P.cwd().resolve()==root
trial=root/'trial-0.1.0'
path=trial/'plugins/DoorBreach.asi' if '--installed' in sys.argv else root/'build/breach/DoorBreach.dll'
game=P('E:/GTA/GTA6-UserData/Game-Plugins/game_scarlett_master.exe')
info=json.loads((trial/'profiles/1.0.2.1.json').read_text())
assert hashlib.sha256(game.read_bytes()).hexdigest()==info['sha256']
src=root/'src/up198/breach'
flow=(src/'flow.hpp').read_text(encoding='utf8')
engine=(src/'engine.hpp').read_text(encoding='utf8')
profile=json.loads((trial/'profiles/natives.1.0.2.1.json').read_text())['natives']
handlers=P('../_tools/openrage-0.2.0-windows-x64/gta6_script_names/handlers.tsv')
table={r[0].upper():r for r in (r.split('\t') for r in handlers.read_text(encoding='utf8').splitlines())}
sdk=P('../_tools/VISE-offline-0.9.5/include/vise_natives.hpp').read_text()
calls={}
for m in re.finditer(r'(?:\bn|\bcall)\(N::(\w+::\w+)',flow+engine):
    name=m[1]
    tail=re.sub(r'^,\s+',',',m.string[m.end():])
    count=0
    if tail.startswith(',{'):
        vals=tail[2:tail.index('}')]
        values=re.sub(r'\([^()]*\)','',vals)
        count=1+values.count(',') if values else 0
    native=next(n for n in profile if n['name']==name)
    h=native['hash']
    assert name.split('::')[1]+' = '+h+'ULL' in sdk,name
    row=table[h.upper()]
    assert int(row[1],16)==int(native['rva'],16) and count==int(row[5]),(name,count,row[5])
    calls[name]=count
assert set(calls)==set(re.findall(r'N::(\w+::\w+)',flow+engine))
print('PASS SDK, VISE map, handler RVAs and argument counts',len(calls))
signatures=[]
for expr,a,size in re.findall(r'match\((0x[0-9a-f]+(?:\+\d+)?),"([^"]+)",(\d+)\)',engine):
    pos=sum(int(s,0) for s in expr.split('+'))
    raw=bytes.fromhex(a.replace('\\x',''))
    assert len(raw)==int(size)
    signatures.append((pos,raw))
assert len(signatures)>=7
for p in [game,root/'test-cache/images/larp-image-b99f876b74d4a77f.dll']:
    with pefile.PE(str(p),fast_load=True) as image:
        assert image.FILE_HEADER.TimeDateStamp==1794606036 and image.OPTIONAL_HEADER.SizeOfImage==info['pe_image_size']
        for pos,raw in signatures:assert image.get_data(pos,len(raw))==raw,hex(pos)
        for name in calls:
            n=next(n for n in profile if n['name']==name)
            assert int(n['hash'],16).to_bytes(8,'little') in image.get_data(int(n['rva'],16),256),name
        print('PASS',p.name,len(signatures),'signatures and all native IDs')
with pefile.PE(str(path),fast_load=True) as dll:
    dll.parse_data_directories(directories=[0,1])
    assert {b'vise_plugin_init',b'vise_plugin_shutdown'}=={s.name for s in dll.DIRECTORY_ENTRY_EXPORT.symbols}
    print('DLL imports',sorted(set(i.dll.lower() for i in dll.DIRECTORY_ENTRY_IMPORT)))
print('PASS binary SHA256',hashlib.sha256(path.read_bytes()).hexdigest())


