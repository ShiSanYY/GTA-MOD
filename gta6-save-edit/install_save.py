from pathlib import Path
import sys,hashlib,json,os
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'save-garage-main'/'engine'))
import xboxsave,growth,levels,items,money,garage
live=Path.home()/'Downloads'/'larp-v1.3.0-正式版-release-windows-FULL'/'Larp'/'data'
backup=ROOT/'backup-20261210-003445'
src=next(p for p in backup.rglob('0') if 'SARC0015' in str(p))
target=live/src.relative_to(backup)
for p in backup.rglob('*'):
 if p.is_file() and 'saves' in p.parts:
  assert (live/p.relative_to(backup)).read_bytes()==p.read_bytes(),f'Save changed since backup: {p.name}'
keys=xboxsave.parse_keys((ROOT/'key-source.txt').read_bytes())
payload=(ROOT/'edited-ASAV').read_bytes()
data,h=xboxsave.decode(payload,keys)
head=(ROOT/'edited-header').read_bytes()
assert head==xboxsave.save_game_header(payload)
try:
 for dest,content in [(target,payload),(target.with_name('1'),head)]:
  temp=dest.with_name(dest.name+'.edit-tmp')
  temp.write_bytes(content)
  os.replace(temp,dest)
 assert xboxsave.decode(target.read_bytes(),keys)[0]==data
 assert target.with_name('1').read_bytes()==xboxsave.save_game_header(target.read_bytes())
except BaseException:
 target.write_bytes(src.read_bytes())
 target.with_name('1').write_bytes(src.with_name('1').read_bytes())
 raise
changed=[]
for p in backup.rglob('*'):
 if p.is_file() and 'saves' in p.parts:
  q=live/p.relative_to(backup)
  if q.read_bytes()!=p.read_bytes():changed.append(str(q))
assert set(changed)=={str(target),str(target.with_name('1'))}
receipt={'slot':h.slot,'title':h.title,'active':'jason','changed':changed,'backup':str(backup),'sha256':hashlib.sha256(payload).hexdigest(),'money':money.scan(data)['items'],'vehicle':'unchanged: bad_spot, no standard garage','verified':'ASAV integrity, decode roundtrip, header consistency, only two slot files changed; not tested in game'}
(ROOT/'installed-receipt.json').write_text(json.dumps(receipt,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(receipt,ensure_ascii=True,indent=2))
