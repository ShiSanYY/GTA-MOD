"""Cross-check the stand-alone ASI against the installed host and local native table. No game process required."""
from pathlib import Path
import json, re, sys, csv
import pefile

root=Path(__file__).resolve().parents[1]
mods,nativefile,image=map(Path,sys.argv[1:])
native_db=json.loads(nativefile.read_text(encoding='utf8'))
lookup={int(k,16):n for group in native_db.values() if isinstance(group,dict) for k,n in group.items()}
sdk=pefile.PE(str(mods/'ViceHook.dll'))
exports={x.name for x in sdk.DIRECTORY_ENTRY_EXPORT.symbols}
dll=pefile.PE(str(root/'dist/mods/BlackGear.asi'))
imports={i.name for m in dll.DIRECTORY_ENTRY_IMPORT if m.dll.lower()==b'vicehook.dll' for i in m.imports}
assert len(imports)==10 and imports<=exports and dll.FILE_HEADER.Machine==0x8664
plugin=(root/'src/plugin.cpp').read_text(encoding='utf8')
ids=dict(re.findall(r'(\w+)=0x([0-9A-F]{16})ULL',plugin))
assert len(ids)==23
for key,val in ids.items():
    native=lookup[int(val,16)]
    cells=0 if key in ('playerIndex','playerPed','partnerActive','partnerPed','partnerHash') else 1 if key in ('playerHash','kitHash') else 4 if key=='writeInt' else 3 if key in ('dead','entering','usingVehicle','hasInt','readInt','removeInt','attachment') else 2
    shape=(cells,2 if key in ('playerPed','partnerPed','entering','usingVehicle','attachment') else 1)
    assert (native['arg_cells'],native['return_cells'])==shape,key
pe=pefile.PE(str(image),fast_load=True)
assert pe.FILE_HEADER.TimeDateStamp==1794606036
with (root/'research/duffles.csv').open(encoding='utf8') as f:
    rows=list(csv.DictReader(f))
assert len(rows)==len(set(r['kit'] for r in rows))==15
assert rows[0]['kit']=='8BCE06CA' and rows[0]['material']=='A3DCA642' and rows[0]['decoration']=='2CF4527E'
assert not imports.intersection({b'hookInstall',b'nativeWatch',b'getGameImage'})
print('PASS: x64, 10 ViceHook imports, 23 native signatures, no bag hooks, 15 kit IDs and black candidate')
