"""Offline GTA VI 1.0.2.1 build. Does not install. Requires the user's existing OpenRage CLI."""
from pathlib import Path
import hashlib, json, os, re, struct, subprocess, sys, tempfile

cli = Path('E:/GTA/ModsDev/_tools')/'openrage-0.2.0-windows-x64/openrage-cli.exe'
game = Path(json.loads((Path(os.environ['APPDATA'])/'app.skuza.vodka/launcher-config.json').read_text(encoding='utf-8-sig'))['paths']['gameDir'])
exe = game/'game_scarlett_master.exe'
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'BlackGear/tools'))
from vehicles import model
extra=['bison1800','bison3800','bison900','bobcatxl','contender','montagnepu','rancher','rebel','reclaimerclassic','reclaimer','riata','sandkingxt','sandking_4dr']
extra.extend(['bison','walton','yosemite1500'])
targets={'comet7','caracara4x4','carbonizzare','contender'}
base=json.loads((Path(__file__).resolve().parents[1]/'evidence.json').read_text(encoding='utf-8-sig'))
deny=[int(x,16) for x in base['modelFilter']]
three_deny=[x for x in deny if x!=model('carbonizzare')]+[model(n) for n in extra]
newdeny=[x for x in three_deny if x!=model('contender')]
three_resource='66c91326bd5e190bad37b18a289f511b8834b077a274cb158d225bef3664484e'
stock_backup=Path('E:/GTA/GTA6-UserData/Backups/HauntedRoad-20261220-3cars/original/story000.rpf')
tags=['hash_267CA92D','hash_0504AC68']
jobs = [
 ('packs.rpf','packs/base/data/vehicles/vehicle_metadata','6c515f365f7bdf08','717a52e0b179bbf69d17e1f9d8a330000bc6868a20069e616e0f0629a556d83b'),
 ('pack/story000/story000.rpf','levels/americas/worldevents/worldeventsstory000','24d8a811d6e1dab7','6d889e8f946cc134a59cf6833d79c03ca149764d98e72eac4a2a634cb299de46')]
def require(cond,reason):
    if not cond: raise ValueError(reason)
def check_build():
    with exe.open('rb') as f:
        require(f.read(2)==b'MZ','Missing game executable header')
        f.seek(60)
        f.seek(int.from_bytes(f.read(4),'little'))
        sig,cpu,_,stamp=struct.unpack('<4sHHI',f.read(12))
        require((sig,cpu,stamp)==(b'PE\0\0',0x8664,1794606036),'Unexpected game build')
def sha(p):
    with p.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest()
def run(*args):
    r=subprocess.run([cli,*args],capture_output=True)
    if r.returncode: raise RuntimeError((r.stdout+r.stderr)[-1800:])
    return r.stdout
def extract(src,folder,path,key):
    run('rpf9','extract',src,folder,path,'--entry','0x'+key,'--exe',exe,'--decrypt')
    return next(folder.rglob('hash_'+key))
def xml(p):
    return run('meta','to-xml',p,'--anyway').decode('utf8')
def audit(work):
    rel,path,key,digest=jobs[0]
    p=extract(game/rel,work/'vehicles',path,key)
    require(sha(p)==digest,'vehicle metadata version mismatch')
    txt=xml(p)
    types={}
    specs=[]
    for m in re.finditer(r'<Item type="CVehicle(Spec|Type)Data">',txt):
        row=txt[m.end():m.end()+18000]
        field='vehicleType' if m[1]=='Spec' else 'hash_0B939623'
        name=re.search('<'+field+'>([^<]+)',row)[1].lower()
        tg=re.search(r'<vehicleTags(?:/>|>(.*?)</vehicleTags>)',row,re.S)
        require(tg,name)
        v=set(re.findall('<Item>([^<]+)',tg[1] or ''))
        if m[1]=='Spec': specs.append((name,v))
        else: types[name]=v
    print('Vehicle types/specs:',len(types),len(specs),flush=True)
    require(len(specs)==367 and len(types)==327,'census')
    delta=[]
    upgrade=[]
    related=set()
    for n,v in specs:
        flags=types[n]|v
        if flags.intersection(tags): related.add(n)
        def test(allow,excluded):
            return bool(flags.intersection(allow) and not flags.intersection(base['forbidden']) and model(n) not in excluded)
        before=test(base['allowed'],deny)
        previous=test(base['allowed']+tags,three_deny)
        after=test(base['allowed']+tags,newdeny)
        if before!=after: delta.append((n,after))
        if previous!=after: upgrade.append((n,after))
    require(related==(targets-{'carbonizzare'})|set(extra)|{'growler'},related)
    require(sorted(delta)==sorted((n,True) for n in targets),delta)
    require(upgrade==[('contender',True)],upgrade)
    print('Changes from three-car patch:',upgrade,flush=True)
    print('Eligibility changes:',delta,flush=True)

def world(d,models=newdeny):
    # PSIN uses shared read-only value arrays. Use the duplicates belonging to
    # the highway event so both expanded lists stay inside the same blocks.
    needle=bytes.fromhex('c65c83b92c40ed20e80c1a5c6a1d9a3835f9d9793d23c3189a5736baadb3da4ae84bf171c5b0fb79')
    loc=[m.start() for m in re.finditer(re.escape(needle),d)]
    require(len(loc)==12,'wrong condition count')
    def ptr(i): return ((i-0x195d00)<<20)|0x19
    for pos in loc:
        v=struct.pack('<IIQIIQ',8,8,ptr(pos),2,2,ptr(pos+32))
        require(d.count(v)==1,'condition pointer')
        j=d.index(v)
        struct.pack_into('<IIQIIQ',d,j,10,10,ptr(loc[0]),2,2,ptr(loc[1]+32 if pos==loc[0] else pos+32))
    struct.pack_into('<II',d,loc[0]+32,*[int(x[5:],16) for x in tags])
    old=struct.pack('<21Q',*deny)
    pos=[m.start() for m in re.finditer(re.escape(old),d)]
    require(len(pos)==12 and pos[3]-pos[2]==len(old),'model lists')
    def ref(i): return ((i-0x1af4c0)<<20)|0x1e
    for s in pos:
        field=struct.pack('<IIQ',21,21,ref(s))
        require(d.count(field)==1,'model pointer')
        j=d.index(field)
        struct.pack_into('<IIQ',d,j,len(models),len(models),ref(pos[2]))
    require(len(models)<=2*len(deny),'model lists overflow')
    struct.pack_into(f'<{len(models)}Q',d,pos[2],*models)
def validate(a,b,upgrade=False):
    def extend(text,field,values):
        matches=list(re.finditer('<'+field+'>(.*?)</'+field+'>',text,re.S))
        cnt=0
        for m in reversed(matches):
            before=text[:m.start()]
            event=re.findall('<hash_77A7B28A>hash_([A-F0-9]+)',before[-9000:])
            if not event or event[-1] not in ('17C58B1E','2A17B397'):continue
            if field=='hash_B6B16457':
                items=[int(v) for v in re.findall(r'<Item value="([0-9]+)"/>',m[1])]
                if items!=(three_deny if upgrade else deny):continue
            elif re.findall('<Item>([^<]+)',m[1])!=base['allowed']:continue
            indent=re.search(r'\n( +)<Item',m[1])[1]
            j=text.rfind('\n',m.start(),m.end())
            if field=='hash_B6B16457':
                text=text[:m.start(1)]+text[j:]
                j=m.start(1)
            text=text[:j]+''.join('\n'+indent+v for v in values)+text[j:]
            cnt+=1
        require(cnt==12,(field,cnt))
        return text
    expected=a if upgrade else extend(a,'hash_BE2C2ADD',['<Item>'+t+'</Item>' for t in tags])
    expected=extend(expected,'hash_B6B16457',['<Item value="'+str(i)+'"/>' for i in newdeny])
    require(expected==b,'world XML mismatch')
    print('Verified 12 road conditions. No other XML changes.',flush=True)
def patch(k,work,out=None):
    check_build()
    rel,path,key,digest=jobs[k]
    src=game/rel
    original=extract(src,work/'orig',path,key)
    current=sha(original)
    stock=original if current==digest else extract(stock_backup,work/'stock',path,key)
    require(sha(stock)==digest,'stock resource version mismatch')
    d=bytearray(stock.read_bytes())
    audit(work)
    upgrade=current==three_resource
    if upgrade:
        prior=d.copy()
        world(prior,three_deny)
        require(prior==original.read_bytes(),'three-car patch mismatch')
    world(d)
    mod=work/('hash_'+key)
    mod.write_bytes(d)
    validate(xml(stock),xml(mod))
    if current==sha(mod) and out is None:
        print('Four-car patch already installed and verified.')
        return
    require(current==digest or upgrade,'resource version mismatch')
    if upgrade: validate(xml(original),xml(mod),True)
    args=[src,'--entry',path+'/hash_'+key,'--with',mod,'--exe',exe,'--quiet']
    print(run('rpf9','fits',*args)[-400:],flush=True)
    if out is None: return
    dest=out/src.name
    require(not dest.exists(),'destination exists')
    run('rpf9','patch',*args,'--out',dest)
    print(run('rpf9','verify-patch',src,dest,'--exe',exe)[-400:],flush=True)
    check=extract(dest,work/'readback',path,key)
    require(check.read_bytes()==d,'readback')
    validate(xml(original),xml(check),upgrade)
    return dict(path=str(src),before=sha(src),after=sha(dest),resourceBefore=current,resourceAfter=sha(check))
if __name__=='__main__':
    out=Path(sys.argv[1]) if len(sys.argv)>1 else None
    if out: out.mkdir(exist_ok=False)
    receipts=[]
    for k in [1]:
        with tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parents[1]) as tmp:
            receipts.append(patch(k,Path(tmp),out))
    if out: (out/'build.json').write_text(json.dumps(receipts,indent=2))
