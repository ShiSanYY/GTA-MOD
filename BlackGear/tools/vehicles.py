"""Build the static model list from this build's CVehicleSpecData and native.func_0034A9."""
from pathlib import Path
import re, sys
from collections import Counter

MASK = (1 << 64) - 1
def rotate(x, n):
    x &= MASK
    return ((x << n) | (x >> (64-n))) & MASK

def mix(x):
    x = ((x ^ (x >> 33))*0xff51afd7ed558ccd) & MASK
    x = ((x ^ (x >> 33))*0xc4ceb9fe1a85ec53) & MASK
    return x ^ (x >> 33)

def model(name):
    # MurmurHash3 x64 128, seed 0, low 64 bits.
    b = name.lower().encode("ascii")
    a = c = 0
    x, y = 0x87c37b91114253d5, 0x4cf5ad432745937f
    for i in range(0, len(b), 16):
        p = b[i:i+16]
        a ^= (rotate(int.from_bytes(p[:8], 'little')*x, 31)*y) & MASK
        if len(p)==16:
            a = ((rotate(a,27)+c)*5+0x52dce729)&MASK
        c ^= (rotate(int.from_bytes(p[8:], 'little')*y,33)*x) & MASK
        if len(p)==16:
            c = ((rotate(c,31)+a)*5+0x38495ab5)&MASK
    a ^= len(b)
    c ^= len(b)
    a = (a+c)&MASK
    return (mix(a)+mix((c+a)&MASK))&MASK

assert model('BMX')==0x70D54E4D43616BCB
assert model('prop_am_con_bag_player_duffle_01a')==0xCC8B2EC5037E818D
groups = {'Bicycle':'2B2E7451','Skate':'D0BBC886','OffRoad':'0C5ED8DE 1A96ABFE 5BA9602C',
          'Half':'DB3F6097','Open':'E6DBB286','Sport':'F441A965 1ECA823C',
          'Flight':'B144D462 58D5A45B 7B447DD1'}
tags = {h:k for k,hs in groups.items() for h in hs.split()}
overrides = {(-6563950587121438905)&MASK:'Open',(-4163436013647648300)&MASK:'OffRoad',
             6685067062190755394:'Open'}

def generate(xml, names):
    models={}
    for row in xml.split('<Item type="CVehicleSpecData">')[1:]:
        t=re.search(r'<vehicleTags>(.*?)</vehicleTags>',row.split('</vehicleTags>')[0]+'</vehicleTags>', re.S)
        if not t: continue
        keys = [tags[h] for h in re.findall(r'hash_([0-9A-F]{8})',t[1]) if h in tags]
        if not keys: continue
        name=re.search(r'<vehicleType>([^<]+)</vehicleType>',row)[1].lower()
        h=model(name)
        kind=overrides.get(h,keys[0])
        assert h not in models or models[h]==(name,kind)
        models[h]=(name,kind)
    for h,kind in overrides.items():
        models[h]=(names.get(h,models.get(h,('script override',))[0]),kind)
    assert len(models)>40
    out=Path(__file__).resolve().parents[1]/'src'/'vehicles.inc'
    out.parent.mkdir(exist_ok=True)
    out.write_text(''.join(f'    {{0x{h:016X}ULL, Kind::{kind}}}, // {name}\n'
                  for h,(name,kind) in sorted(models.items())),encoding='utf8')
    print(len(models),Counter(kind for _,kind in models.values()))
    print('overrides:',[models[h] for h in overrides])
    for h,name in names.items():
        if h not in models: print('unclassified:',name)
if __name__=='__main__':
    names={}
    if len(sys.argv)>2:
        for row in Path(sys.argv[2]).read_text(encoding='utf-8-sig').splitlines():
            if row.startswith('Motorcycles & Bicycles|'):
                name=row.split('|')[1]
                names[model(name)]=name
    generate(Path(sys.argv[1]).read_text(encoding='utf8'), names)
