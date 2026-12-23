from pathlib import Path as P
import re,pefile,hashlib,json
import configparser
root=P('trial-0.1.0')
assert not list((root/'plugins').glob('prone-firing.*'))
c=configparser.ConfigParser()
c.read(root/'vise.ini',encoding='utf8')
assert c.getboolean('vise','enable_luau_watch') and not c.getboolean('vise','enable_plugin_watch')
assert not list((root/'scripts').glob('helpme*'))
assert not list((root/'plugins').glob('StreetLaw*'))
assert (root/'plugins/vise-luau.asi').is_file()
print('PASS Luau ready and removed plugin entries absent')
assert not list((root/'scripts').glob('spicynpc*'))
assert not list((root/'scripts/lib').glob('spicynpc*'))
def pe(p):
 x=pefile.PE(str(p),fast_load=True);x.parse_data_directories(directories=[0,1]);return x
def exports(x):return {e.name for e in x.DIRECTORY_ENTRY_EXPORT.symbols}
def imp(x):return {d.dll.lower():{e.name for e in d.imports} for d in x.DIRECTORY_ENTRY_IMPORT}
for n in ('trial-0.1.0/plugins/AutoIndicators.asi','trial-0.1.0/mods/gore_limit.asi'):
 x=pe(n);print(n,sorted(exports(x))[:4] if hasattr(x,'DIRECTORY_ENTRY_EXPORT') else [],[d for d in imp(x) if not d.startswith(b'api-')])
game=P('../../GTA6-UserData/Game-Plugins/game_scarlett_master.exe')
assert hashlib.sha256(game.read_bytes()).hexdigest()==json.loads(P('trial-0.1.0/profiles/1.0.2.1.json').read_text())['sha256']
f=P('src/up56/src/gore_limit.cpp').read_text()
sites=re.findall(r'\{(0x\w+), \{([^}]+)\},\s*\{[^}]+\}, (\d),',f)
assert len(sites)==9
for p in [game,P('../../VODKA/cache/images/larp-image-b99f876b74d4a77f.dll')]:
 x=pefile.PE(str(p),fast_load=True)
 assert x.FILE_HEADER.TimeDateStamp==1794606036
 assert sum(x.get_data(int(i,0),int(n))==bytes(int(b,0) for b in seq.split(', '))[:int(n)] for i,seq,n in sites)==9
 print(p.name,"9/9")
bridge=exports(pe("trial-0.1.0/ViceHook.dll"))
for p in P('../../VODKA/mods').glob('*.asi'):
 imports=imp(pe(p))[b'vicehook.dll'];assert not imports-bridge;print(p.name,len(imports))

