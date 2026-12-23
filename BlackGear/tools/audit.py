"""Read-only validation of generated artifacts against locally exported metadata and the installed SDK."""
import json, re, sys, csv
from pathlib import Path
import pefile
from bags import identify, BLACK, IDS, OUT, require
src,moddir,nativefile=map(Path,sys.argv[1:])
before=(src/'char.xml').read_text(encoding='utf8')
after=(src/'preview.xml').read_text(encoding='utf8')
a,b=before.split('<KitName>'),after.split('<KitName>')
require(len(a)==len(b),'kit count changed')
changed=[x[5:13] for x,y in zip(a,b) if x!=y]
require(len(changed)==14 and set(changed)==set(IDS)-{BLACK},'unintended changes')
require(set(identify(after).values())=={identify(before)[BLACK]},'readback mismatch')
print('PASS: independent XML readback, %d kits, 14 changed, 15 matching' % (len(a)-1))
del a,b,before,after
db=(src/'catalog.xml').read_text(encoding='utf8')
labels=(moddir/'Kerosene/locales/zh-CN.ini').read_text(encoding='utf-8-sig')
names=dict(re.findall(r'^name.wardrobe_item.0X(\w{8})=(.+)$',labels,re.M))
helmets={}
for block in db.split('<Key>hash_')[1:]:
    if '<category>hash_47D7C9DA' not in block[:280]:continue
    key=block[:8]
    record=block.split('</Value>',1)[0]
    owners=[name for value,name in [('BA83522E','Jason'),('207EC4AF','Lucia')] if 'hash_'+value in record]
    require(len(owners)==1 and key in names,key)
    helmets[key]=(owners[0],names[key])
require(len(helmets)==46,'helmet entries')
with (OUT/'research/helmets.csv').open('w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f)
    w.writerow(['物品 ID','适配角色','本机 Kerosene 名称'])
    for k,(owner,name) in sorted(helmets.items()):w.writerow(['0x'+k,owner,name])
for owner,keys in [('Jason','79485834 DC20DCA0 28C5D58E BDBCCAD3 247B4D11'),('Lucia','431EBB22 A1730F3C A2CEE74C C3A45326')]:
    for k in keys.split():
        require(helmets[k][0]==owner and '黑' in helmets[k][1],k)
print('PASS: 46 helmet records, %d unique labels, all selected IDs match body tags'%len(set(n for _,n in helmets.values())))
sdk=pefile.PE(str(moddir/'ViceHook.dll'))
exports={x.name for x in sdk.DIRECTORY_ENTRY_EXPORT.symbols}
dll=pefile.PE(str(OUT/'dist/mods/BlackGear.asi'))
imports={i.name for m in dll.DIRECTORY_ENTRY_IMPORT if m.dll.lower()==b'vicehook.dll' for i in m.imports}
require(len(imports)==13 and imports<=exports and dll.FILE_HEADER.Machine==0x8664,'ABI')
natives=json.loads(nativefile.read_text(encoding='utf8'))
lookup={int(k,16):v for group in natives.values() if isinstance(group,dict) for k,v in group.items()}
plugin=(OUT/'src/plugin.cpp').read_text(encoding='utf8')+(OUT/'src/duffle.hpp').read_text(encoding='utf8')
ids=re.findall(r'(\w+)=0x([0-9A-F]{16})ULL',plugin)
require(len(ids)==26,'native count')
for key,val in ids:
    native=lookup[int(val,16)]
    cells=0 if key in ('playerIndex','playerPed','partnerActive','partnerPed','partnerHash') else 1 if key in ('playerHash','kitHash') else 4 if key=='writeInt' else 3 if key in ('dead','entering','usingVehicle','hasInt','readInt','removeInt','attachment') else 2
    shape={'request':(2,0),'coords':(3,2),'create':(8,1)}.get(key,(cells,2 if key in ('playerPed','partnerPed','entering','usingVehicle','attachment') else 1))
    require((native['arg_cells'],native['return_cells'])==shape,key)
print('PASS: x64, 13 ViceHook imports, 26 native signatures')
