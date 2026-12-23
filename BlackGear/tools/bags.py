"""Generate a guarded, optional vicerpf mod from local 1.0.2.1 metadata. No game writes."""
import hashlib, json, re, struct, sys
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

BASE = 'f0c954f4b1ba5a59b90bfbdba4ab1cbc900955f78deb3d57b3308d33d67c1217'
OUT = Path(__file__).resolve().parents[1]
PATCH = 'packs.rpf/packs/base/data/character_kits_streamed.zmt.patch.json'
BLACK = '8BCE06CA'
MODEL = 0xCC8B2EC5037E818D
# Only shared.func_0E4554's bag type -> inventory item table.
IDS = dict(zip('8BCE06CA 8946555A F8B73437 DDDB48F9 8C3D09AD 5817D454 F5E3E4FC 49817119 294AE535 5F219A86 294BA8A9 A491D273 254666F5 FAA79A62 650002FE'.split(),
               '8C703474 7B719277 AE2777E2 970D49AE 48AF2CEB 352A05E1 5E735873 0F8B3AA4 FAE51158 1D37D4E9 CAF9B06E BD1414A3 EAC6F008 DFFCDA74 8F43B903'.split()))

def require(ok,msg):
    if not ok: raise ValueError(msg)

def identify(xml):
    rows={}
    for part in xml.split('<KitName>')[1:]:
        kit=part[5:13]
        if kit not in IDS or f'<propArchetype value="{MODEL}"/>' not in part: continue
        require(kit not in rows,'duplicate kit')
        preset=re.search('<hash_E830A068>hash_(........)',part)[1]
        decal=re.search('<decorationPreset>hash_(........)',part)
        decoration=decal[1] if decal else '00000000'
        textures=tuple(map(int,re.findall(r'<Item value="(\d+)"/>',part.split('<hash_5959B430>')[1].split('</hash_5959B430>')[0])))
        require(len(textures)==7,'unexpected texture count')
        rows[kit]=(preset,decoration,textures)
    require(set(rows)==set(IDS),'player kit list incomplete')
    return rows

def samples(xml,preset):
    start=xml.index('<Key>hash_'+preset+'</Key>')
    block=xml[start:xml.index('</Value>',start)]
    block=block.split('<ColorParameters>')[1].split('</ColorParameters>')[0]
    matches=re.findall(r'<Name>hash_F574261B</Name>\s*<hash_F4E53011 value="(\d+)"/>\s*<hash_3DBCF2F4 value="0"/>\s*<hash_AADEB53E value="(\d+)"/>',block)
    return {int(i):f'{int(c):08X}'[2:] for c,i in matches}

def build(src):
    raw=next((src/'definitions').rglob('character_kits_streamed')).read_bytes()
    require(hashlib.sha256(raw).hexdigest()==BASE,'unexpected input SHA256')
    rows=identify((src/'char.xml').read_text(encoding='utf8'))
    catalog=(src/'catalog.xml').read_text(encoding='utf8')
    colors=(src/'pedgarmentpresets_v2.xml').read_text(encoding='utf8')
    require(rows[BLACK][:2]==('A3DCA642','2CF4527E'),'target does not match')
    require([samples(colors,'A3DCA642')[i] for i in range(7)]==
            ['2F2F2F','212121']+['222222']*5,'material mismatch')
    offsets={}
    lines=['item,kit,material,decoration,'+','.join('F574261B_0_'+str(i) for i in range(8))]
    for kit,item in IDS.items():
        p,d,tex=rows[kit]
        entry=catalog.split('<Key>hash_'+item+'</Key>',1)[1].split('</Value>',1)[0]
        require('hash_5E6761A0' in entry and 'hash_'+kit in entry,kit+' catalog mismatch')
        idx=raw.find(bytes.fromhex(p)[::-1])
        require(idx>=8 and raw.count(bytes.fromhex(p)[::-1])==1,'ambiguous material')
        require(struct.unpack_from('<QII',raw,idx-8)==(MODEL,int(p,16),int(d,16)),'wrong kit geometry')
        require(struct.unpack_from('<II7Q',raw,idx+8)==(7,7,*tex),'texture slot mismatch')
        offsets[kit]=idx
        samples_by_slot=samples(colors,p)
        lines.append(','.join([item,kit,p,d]+[samples_by_slot.get(i,'') for i in range(8)]))
    # Change just the differing references. Do not change inventory IDs, pointers, slots or model.
    changes=[]
    post=bytearray(raw)
    for kit,offset in offsets.items():
        for shift,length in [(0,8)]+[(16+8*i,8) for i in range(7)]:
            pos=offset+shift
            goal=offsets[BLACK]+shift
            before=raw[pos:pos+length]
            after=raw[goal:goal+length]
            if before==after:continue
            changes.append(dict(offset=pos,find=before.hex(' '),replace=after.hex(' ')))
            post[pos:pos+length]=after
    require(len({bytes(post[i:i+72]) for i in offsets.values()})==1,'unmatched visual references')
    name='BlackGear-Duffle-Lab'
    manifest=dict(name=name,version='0.1.0',build='1.0.2.1',files=[PATCH],
                  description='Experimental. Changes shared player duffle kit appearances. Other users of these kits may be affected.')
    patch=dict(sha256=BASE,patches=sorted(changes,key=lambda c:c['offset']))
    out=OUT/'research'
    out.mkdir(exist_ok=True)
    (out/'duffles.csv').write_text('\n'.join(lines)+'\n',encoding='ascii')
    with ZipFile(out/(name+'.zip'),'w',ZIP_DEFLATED) as z:
        z.writestr('vicerpf-mod.json',json.dumps(manifest,indent=2))
        z.writestr(PATCH,json.dumps(patch,indent=2))
    # Independent replay from the zip. The local verification copy never ships.
    replay=bytearray(raw)
    with ZipFile(out/(name+'.zip')) as z:
        for op in json.loads(z.read(PATCH))['patches']:
            i=op['offset']
            require(replay[i:i+8]==bytes.fromhex(op['find']),'unexpected bytes')
            replay[i:i+8]=bytes.fromhex(op['replace'])
    require(replay==post,'replay failed')
    (src/'preview.psin').write_bytes(replay)
    print('PASS: 15 kits,',len(changes),'guarded edits,',sum(a!=b for a,b in zip(raw,replay)),'changed bytes')
if __name__=='__main__':
    build(Path(sys.argv[1]))
