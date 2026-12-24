from pathlib import Path
import sys,json,hashlib,collections
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'save-garage-main'/'engine'))
import xboxsave,guns,garage,levels,growth,items,weaponunlocks,featurelib as fl,money,itemcatalog
original=(ROOT/'original.jsav').read_bytes()
assert guns._active_character(original)=='jason'
out=original
log=[]
def apply(fn,choice):
 global out
 out,changes=fn(out,choice)
 log.extend(changes)
 print(fn.__module__,len(changes),len(out),flush=True)
apply(growth.apply,{'jason':{k:100 for k in growth.CAPACITY}})
apply(levels.apply,{'jason':{'cardio':3,'focus':3}})
# Scope unlock changes to the requested weapons, rather than the editor's
# default sweep of every owned garment and weapon for both characters.
weaponunlocks.after_edit=lambda b:(b,[])
ids=['63701876','29eb8ae0','a96d4140','8a47693c']
apply(guns.apply,{'jason':[ids[0]],'experimental':{'jason':ids[1:]},
 'variants':{'jason':ids},'mods':{'jason':ids},'named':True})
adds=[]
for h,c in items.ITEMS.items():
 if c['k'] in items.PART_KINDS or c['k']=='weapon_kit':
  for gun in ids:
   if gun in c.get('g',[]) and 'J' in c['c']:
    adds.append({'owner':'jason','item':f'{h:08x}','gun':gun})
apply(items.apply,{'add':adds})
s=fl.Save(out)
_,invs=guns._inventories(s.text(money.SEC_INV))
view=guns._view(invs[guns.NTH['jason']],'jason')
rows=view['rows']
target_guids={r['guid'] for r in rows if r['list']==3 and f"{r['item']:08x}" in ids}
kit_ids={r['item'] for r in rows if r['parent_guid'] in target_guids}
found,lists=weaponunlocks._lists(s)
grouped=collections.defaultdict(list)
for k in kit_ids:
 if k in found:
  n,pos,old=found[k]
  if old|15!=old:grouped[n].append((pos,old,old|15))
for n,edits in grouped.items():
 span,tokens=lists[n]; tokens=list(tokens)
 for pos,old,new in edits:
  assert tokens[pos]==str(old).encode()
  tokens[pos]=str(new).encode()
 text=s.secs[n]; s.secs[n]=text[:span[0]]+b','.join(tokens)+text[span[1]:]
out=s.build()
before=fl.Save(original); after=fl.Save(out)
_,old_invs=guns._inventories(before.text(money.SEC_INV))
_,new_invs=guns._inventories(after.text(money.SEC_INV))
assert old_invs[0]==new_invs[0], 'Lucia inventory changed'
assert old_invs[2:]==new_invs[2:], 'Non-player inventory changed'
assert garage.read(original)['vehicles']==garage.read(out)['vehicles']
for fn in (growth.read,levels.read):
 assert fn(original)['characters'][0]==fn(out)['characters'][0]
now=items.read(out)['characters'][1]
for gun in ids:
 assert gun in now['guns'] and now['guns'][gun]['base']
 for add in (a for a in adds if a['gun']==gun):
  assert add['item'] in now['guns'][gun]['parts']+now['guns'][gun]['kits'],add
for caps in growth.read(out)['characters'][1]['capacities'].values():assert caps['value']==100 and caps['consistent']
assert levels.read(out)['characters'][1]['levels']['cardio']['value']==3
assert levels.read(out)['characters'][1]['levels']['focus']['value']==3
try:
 garage.apply(out,{'replace':[{'key':'5f10e34c','model':'f3a5f200','standout':'1220ebb7'}],'experimental':True})
except Exception as e:
 print('vehicle replacement blocked:',str(e))
else: raise AssertionError('Unexpected garage support: inspect before proceeding')
balances=money.scan(out)['items']
changes=[dict(x,newValue=x['max']) for x in balances if (x['kind']=='cash' and x['inv']==1) or x['kind']=='stash' or x['kind']=='bank']
apply(money.patch,changes)
final_balances=money.scan(out)['items']
for change in changes:
 match=next(x for x in final_balances if x['kind']==change['kind'] and x['inv']==change['inv'])
 assert match['value']==change['newValue']
print('BALANCES',final_balances)
keys=xboxsave.parse_keys((ROOT/'key-source.txt').read_bytes())
src=next(p for p in (ROOT/'backup-20261210-003445').rglob('0') if 'SARC0015' in str(p))
encoded=xboxsave.encode(out,src.read_bytes(),keys)
decoded,header=xboxsave.decode(encoded,keys)
assert decoded==out
(ROOT/'edited.jsav').write_bytes(out)
(ROOT/'edited-ASAV').write_bytes(encoded)
(ROOT/'edited-header').write_bytes(xboxsave.save_game_header(encoded))
(ROOT/'changes.json').write_text(json.dumps(log,ensure_ascii=False,indent=2),encoding='utf-8')
(ROOT/'edited-items.json').write_text(json.dumps(now,ensure_ascii=False,indent=2),encoding='utf-8')
print('VERIFIED',len(encoded),'bytes', {g:{'kits':len(now['guns'][g]['kits']),'parts':len(now['guns'][g]['parts'])} for g in ids})
