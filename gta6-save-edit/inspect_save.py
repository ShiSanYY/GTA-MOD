from pathlib import Path
import sys,json,hashlib
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'save-garage-main'/'engine'))
import xboxsave, guns, garage, levels, growth, player
keydata=(ROOT/'key-source.txt').read_bytes()
assert hashlib.sha256(keydata).hexdigest()==xboxsave.KEYS_SOURCE_SHA256
keys=xboxsave.parse_keys(keydata)
for p in (ROOT/'backup-20261210-003445').rglob('0'):
 if 'SARC' not in str(p): continue
 raw=p.read_bytes()
 data,h=xboxsave.decode(raw,keys)
 print(p.parent.parent.name,h)
 if h.slot!='SARC0015': continue
 (ROOT/'original.jsav').write_bytes(data)
 for name,fn in [('guns',guns.read),('garage',garage.read),('levels',levels.read),('growth',growth.read),('player',player.read)]:
  result=fn(data)
  (ROOT/(name+'.json')).write_text(json.dumps(result,indent=2,ensure_ascii=False),encoding='utf-8')
 print('active',guns._active_character(data))
