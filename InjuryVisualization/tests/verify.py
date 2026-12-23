"""Verify the local game version, native table and plugin, then run the test host."""
import ctypes, hashlib, json, os, re, sys
from pathlib import Path
import pefile

paths=json.loads((Path(os.environ["APPDATA"])/"app.skuza.vodka/launcher-config.json").read_text(encoding="utf-8-sig"))["paths"]
runtime=Path(paths["larpExe"]).parent
assert runtime==Path("E:/GTA/VODKA") and Path(paths["gameDir"])==Path("E:/GTA/GTA6-UserData/Game-Plugins")
def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest().upper()

# Target the installed VISE profile, never a test launcher or stale ViceHook log.
assert digest(runtime/"ViceHook.dll")=="4DCA0B91E0B6816043AE2F21292849BA566F6AFBCFDD2FFD352B56145A00DE35"
assert digest(runtime/"vise_core.dll")=="E6BE3DD322D589592863E6FE5FC70BD42A1553FD83CB18DC6ECC103776349CF3"
assert digest(runtime/"vodka.exe")=="815B6AB5012F08F1CB6D917CE56204DA7303AA794B2C5EF74B22354AB74ECB87"
profile=json.loads((runtime/"profiles/natives.1.0.2.1.json").read_text(encoding="utf-8-sig"))
assert profile["build"]=="1.0.2.1"
mapped={int(row["hash"],16):row for row in profile["natives"]}
imagePath=Path(paths["cacheDir"])/"images/larp-image-b99f876b74d4a77f.dll"
assert digest(imagePath)=="3345A1906BCB0841879332CB0B2C453FE5191981073399633A3DAA2CAA646898"
image=pefile.PE(str(imagePath),fast_load=True)
assert image.FILE_HEADER.TimeDateStamp==1794606036 and image.OPTIONAL_HEADER.SizeOfImage==0xB06D000
bridge=Path("src/bridge.hpp").read_text()
for symbol,rva in [("caller",0x3E90E11),("writer",0x3E95DE0)]:
    chunk=re.search(symbol+r"\[\]=\{([^}]+)",bridge)[1]
    expected=bytes(int(x,0) for x in chunk.split(","))
    assert image.get_data(rva,len(expected))==expected
def target(end):
    return end+int.from_bytes(image.get_data(end-4,4),"little",signed=True)
assert target(0x3E90E11+11)==0x3E95DE0
assert target(0x3E95DE0+6)==target(0x3E95DE0+14)==0x9E40E38
db=json.loads(Path(sys.argv[1]).read_text(encoding="utf8"))
def joaat(s):
    v=0
    for b in s.lower().encode("ascii"):
        v=((v+b)*1025)&0xffffffff
        v^=v>>6
    v=(v*9)&0xffffffff
    return ((v^(v>>11))*32769)&0xffffffff
pairs=set()
for row in Path("src/clips.inc").read_text().splitlines():
    hero,gait,d,c,label,part=row.strip("{},").split(",")
    pair=(int(d[:-1],16),int(c[:-1],16))
    assert pair==(joaat(label.strip('"')),joaat(part.strip('"'))) and pair not in pairs
    assert ("@female_" in label)==(hero=="Lucia") and "@"+gait.lower() in label
    pairs.add(pair)
assert len(pairs)==117
print("PASS 117 unique animation dictionary and clip pairs",flush=True)
source=Path("src/plugin.cpp").read_text(encoding="utf8")
assert all(x not in source for x in ["driving.hpp","pain.hpp","hold.hpp","painKey","PainObserver","observe.hpp","playPose","stopPose"])
assert len([p for p in pairs if p[0] in {0x9C69E9F7,0x09287281,0xED3AFB0C}])==18
# Historical assets are retained for the previous test version only.
driving=Path("src/driving.hpp").read_text(encoding="utf8")
families=re.findall(r'\{"(\w+)",(0x[0-9A-F]+),(0x[0-9A-F]+)\}',driving)
assert len({name for name,_,_ in families})==len(families)==8
for family,normal,hurt in families:
    for mode,num in [("normal",normal),("injured",hurt)]:
        path=f"gameplay@vehicles@car@in_seat@{family}@default@front_left@{mode}@base"
        assert joaat(path)==int(num,16),path
parts=re.search(r'posture\[\]=\{([^}]+)\}',driving)[1].split(",")
assert [int(x,16) for x in parts]==[joaat(n) for n in ("still","sit_slow","sit_fast")]
print("PASS no driver module linked, historical dictionary checks",flush=True)
table={int(k,16):v for g in db.values() if isinstance(g,dict) for k,v in g.items()}
rows=Path("src/natives.inc").read_text().splitlines()
for row in rows:
    num,i,o,name=re.fullmatch(r"N\(\w+,(0x\w+)ULL,(\d+),(\d+)\) // (\w+)",row).groups()
    item=table[int(num,16)]
    entry=mapped[int(num,16)]
    assert entry["name"].split("::")[-1]==name and 0<int(entry["rva"],16)<image.OPTIONAL_HEADER.SizeOfImage,row
    assert (item["name"],item["arg_cells"],item["return_cells"])==(name,int(i),int(o)),row
    if int(o)==0:
        assert name in {"_FAKE_SET_PED_LOCO_INJURED",
                        "_SET_HEALTH_RECHARGE_MULTIPLIER","SET_ENTITY_HEALTH","SET_ENTITY_CAN_BE_DAMAGED"}
assert not any(keyword in row for row in rows for keyword in
               ["SET_PED_BLACKBOARD","REMOVE_PED_BLACKBOARD","PLAY_ENTITY_SCRIPTED_ANIM","STOP_ANIM_TASK","ANIM_DICT","SET_ENTITY_ANIM"])
print("PASS severity only, no gesture playback, stopping, blackboard flags or timing writes",flush=True)
for line in Path("src/reserve.inc").read_text().splitlines():
    label,rva,raw=re.fullmatch(r"SIG\((\w+),(0x\w+),(.+)\)",line).groups()
    sig=bytes(int(b,16) for b in raw.split(","))
    assert image.get_data(int(rva,16),len(sig))==sig,label
print("PASS reserve signatures and commit call",flush=True)
path=Path("build/InjuryVisualization.dll").resolve()
# Import names alone cannot distinguish stale builds using other native IDs.
def severity_only(binary):
    return ((0xA7167B7E74C34F7E).to_bytes(8,"little") in binary and
            all(n.to_bytes(8,"little") not in binary for n in (0xE734F08A346BFE06,0xACC865CD59098413)))
binary=path.read_bytes()
assert severity_only(binary),"missing severity native or stale eligibility writes"
assert b"INJURY_ANIMATION_TRIAL" not in binary and b"hookInstall" not in binary
assert b"simResolve" not in binary and b"0.3.0 ready." in binary
assert not severity_only(binary+(0xE734F08A346BFE06).to_bytes(8,"little"))
assert not severity_only(binary.replace((0xA7167B7E74C34F7E).to_bytes(8,"little"),b""))
plugin=pefile.PE(str(path))
assert {b"vise_plugin_init",b"vise_plugin_shutdown"}<={s.name for s in plugin.DIRECTORY_ENTRY_EXPORT.symbols}
imports={f.name for lib in plugin.DIRECTORY_ENTRY_IMPORT if lib.dll.lower()==b"vicehook.dll" for f in lib.imports}
assert imports==set(Path("src/ViceHook.def").read_bytes().split(b"EXPORTS")[1].split())
assert plugin.FILE_HEADER.Machine==image.FILE_HEADER.Machine==0x8664
mock=Path("build/mock/ViceHook.dll").resolve()
for lib in [runtime/"ViceHook.dll",mock]:
    host=pefile.PE(str(lib))
    assert imports<={sym.name for sym in host.DIRECTORY_ENTRY_EXPORT.symbols}
print(f"PASS build 1794606036, mission flag, {len(rows)} native signatures, {len(imports)} host imports",flush=True)
host=ctypes.WinDLL(str(mock))
host.exercise.argtypes=[ctypes.c_wchar_p,ctypes.c_int]
host.exercise.restype=None
host.exercise(str(path),0)
host.exercise(str(Path("build/mock/health-test.dll").resolve()),1)
