"""Recreate the trial inputs from the pinned official files and local source. No installers."""
from pathlib import Path as P
import hashlib, json, os, shutil, sys, zipfile, urllib.request
root=P('E:/GTA/ModsDev/StoryExtensions')
if P(__file__).resolve().parent!=root or P.cwd().resolve()!=root: raise ValueError('Unexpected project path')
B=root/'build'
os.environ['TEMP']=os.environ['TMP']=str(B/'tmp')
(B/'tmp').mkdir(exist_ok=True,parents=True)
data=json.loads((root/'sources.json').read_text(encoding='utf-8'))
R=P(data['trial'])
V=P('E:/GTA/VODKA')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def require(value,reason):
 if not value:raise ValueError(reason)
def trial_radio(v):
 # The isolated trial still expects a VODKA DLL, not the VISE replacement.
 p=v/'mods/RadioWheel.dll'
 if p.exists():return p
 p=v.parent/'GTA6-UserData/Backups/RadioInput-0.2.0/RadioWheel.dll'
 require(p.is_file() and p.resolve()==p and sha(p)=='3919e3e51d8825768c83a864d102aff19a72407072c2fd973ca77b81f38523ab',p)
 return p
def fetch(info):
 p=B/'packages'/info['url'].split('/')[-1]
 if not p.exists():
  p.parent.mkdir(parents=True,exist_ok=True)
  with urllib.request.urlopen(info['url'],timeout=60) as r: b=r.read()
  require(hashlib.sha256(b).hexdigest()==info['sha256'],p)
  p.write_bytes(b)
 require(sha(p)==info['sha256'],p)
 return p
def member(z,suffix):
 matches=[e for e in z.namelist() if e==suffix or e.endswith('/'+suffix)]
 require(len(matches)==1,suffix)
 return z.read(matches[0])
hashes={}
def put(name,b):
 p=R/name
 require(p.resolve().is_relative_to(R) and not p.exists(),p)
 p.parent.mkdir(parents=True,exist_ok=True)
 with p.open('xb') as f:f.write(b)
 hashes[name]=sha(p)
 require(hashes[name]==hashlib.sha256(b).hexdigest(),name)
def local(name,path):
 p=P(path)
 require(p.is_file() and p.resolve()==p.absolute(),p)
 put(name,p.read_bytes())
if __name__=='__main__':
 require(R.parent==root and R.name=='trial-0.1.0' and R.resolve()==R and (R/'source-before.csv').is_file() and not (R/'vise.ini').exists(),'Prepare a clean isolated trial')
 mods=data['mods']
 with zipfile.ZipFile(fetch(next(i for i in data['VISE']['packages'] if 'Runner-Bundle' in i['url']))) as z:
  for n in data['VISE']['runtime']+['licenses/'+s+'.txt' for s in ('VISE','Luau','vicehook')]:
   if n!='vise.ini':put(n,member(z,n))
 local('vise.ini','src/vise.ini')
 vise=(V/'vise_core.dll').is_file()
 asi_dir=V/('plugins' if vise else 'mods')
 local('ViceHook.ini',V/('ViceHook.ini' if vise else 'mods/ViceHook.ini'))
 for n in ['Kerosene.asi','BlackGear.asi','NativeAutoDrive.asi']:
  local('plugins/'+n,asi_dir/n)
 local('mods/RadioWheel.dll',trial_radio(V))
 for p in sorted((asi_dir/'Kerosene').rglob('*')):
  if p.is_file() and p.suffix.lower() not in ['.dll','.asi','.exe','.bat','.sh','.log','.zip']:
   local('plugins/'+p.relative_to(asi_dir).as_posix(),p)
 for k in ['309','56']:
  m=mods[k];src=P(m['folder'])
  f=fetch(m['upstream'])
  local('licenses/up'+k+'.txt',src/'LICENSE')
  if k=='56':local(m['entry'],f)
  elif k=='309':
   local(m['entry'],B/'AutoIndicators.dll')
   local('licenses/AutoIndicators-NOTICE.md',src/'THIRD-PARTY-NOTICES.md')
 local('mods/gore_limit.ini','src/up56/gore_limit.ini')
 local('plugins/AutoIndicators/AutoIndicators.ini','src/up309/AutoIndicators/AutoIndicators.ini')
 local(mods['198']['entry'],B/'breach/DoorBreach.dll')
 local('licenses/up198.txt','src/up198/LICENSE')
 for n in ['vodka.exe','SDL3.dll','bindings.ini']:hashes[n]=sha(R/n)
 for p in (R/'shader-replace').rglob('*.dxil'):hashes[p.relative_to(R).as_posix()]=sha(p)
 with (R/'install.json').open('x',encoding='utf8') as f:json.dump(hashes,f,ensure_ascii=False,indent=2)
 print('Verified files',len(hashes))
