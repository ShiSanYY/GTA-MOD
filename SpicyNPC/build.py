"""Rebuild and test the local Chinese package. Does not write to VODKA."""
import json, re, shutil, hashlib, subprocess, os
from pathlib import Path as P
root=P(__file__).resolve().parent
dev=root.parent
v=dev.parent/"VODKA"
sdk=dev/"_tools/VISE-offline-0.9.5"
st=dev/"StoryExtensions"
sp=st/"src/SpicyNPC"
work=root/"build"
work.mkdir(exist_ok=True)
os.environ["TMP"]=os.environ["TEMP"]=str(work)
meta=json.loads((st/"sources.json").read_text(encoding="utf-8-sig"))["mods"]["345"]
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):
    return p.read_text(encoding="utf-8-sig")
def write(p,s):
    p.parent.mkdir(parents=True,exist_ok=True)
    p.write_bytes(s.encode("utf8"))
def copy(src,dst):
    dst.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(src,dst)
def replace(s,a,b,n=1):
    assert s.count(a)==n,(a,s.count(a))
    return s.replace(a,b)
assert len(meta["files"])==21 and len(meta["sdkFiles"])==6
for src,table in ((sp,meta["files"]),(sdk,meta["sdkFiles"])):
    for file,sha in table.items():
        assert digest(src/file)==sha.lower(),file
assert digest(v/"plugins/vise-luau.asi")==digest(sdk/"bin/vise-luau.asi")
def test(scripts,tests,libs,label):
    args=[sdk/"bin/vise-mod-test.exe",scripts,"--tests",tests,"--lib",libs,"--plugin",v/"plugins/vise-luau.asi","--natives",v/"profiles/natives.1.0.2.1.json","--verbose"]
    r=subprocess.run(args,cwd=work,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    (work/(label+".log")).write_bytes(r.stdout)
    s=r.stdout.decode("utf8","replace")
    print(label,s.strip().splitlines()[-1])
    if r.returncode or not re.search(r'[1-9]\d* passed, 0 failed',s):raise RuntimeError(label)
    return s
# Resolve the packaged adult-model list with the local VISE SDK at build time.
copy(sp/"scripts/lib/spicynpc_adult_models.luau",work/"gen/lib/spicynpc_adult_models.luau")
copy(sdk/"scripts/lib/vise_helpers.luau",work/"gen/lib/vise_helpers.luau")
copy(root/"tools/validate.luau",work/"gen/validate.luau")
copy(root/"tools/validate.test.luau",work/"genTests/validate.test.luau")
log=test(work/"gen",work/"genTests",sdk/"scripts/lib","model")
ids=[k.lower()[2:] for line in log.splitlines() if "MODEL_CHECK " in line for k in re.findall(r'0x[0-9A-Fa-f]{16}',line)]
assert len(set(ids))==len(ids)==789 and "MODEL_COUNT 789" in log
out=work/"package"
if out.exists():raise RuntimeError("Use an empty staging folder")
aliases={P(file).stem:"snpc_"+P(file).stem for file in meta["sdkFiles"]}
def scope(s):
    for name,alias in aliases.items():
        s=s.replace('"'+name+'"','"'+alias+'"')
    return s
for file in meta["sdkFiles"]:
    write(out/"scripts/lib"/(aliases[P(file).stem]+".luau"),scope(read(sdk/file)))
for file in meta["files"]:
    src=sp/file
    if src.suffix==".png": copy(src,out/file);continue
    s=read(src)
    if src.name=="spicynpc_adult_models.luau":
        s="-- Derived from the package's adult model list via VISE SDK 0.9.5.\nreturn {\n"+''.join('  ["'+k+'"]=true,\n' for k in ids)+"}\n"
    elif src.name=="spicynpc_outfit.luau":
        s=replace(s,'local sessions = {}','local sessions = {}\nlocal adult = require("spicynpc_adult_models")')
        s=replace(s,'local function valid_collection(c)','function M.eligible(ped)\n  local k = model_key(ped)\n  return k ~= nil and adult[k] == true\nend\nlocal function valid_collection(c)')
        s=replace(s,'  if not k then return false end\n  local c = copy(ped)','  if not k or not adult[k] then return false end\n  local c = copy(ped)')
        s=re.sub(r'  -- Intimate styling:.*','  -- Require a verified adult model before changing an outfit.',s)
    elif src.name=="spicynpc.luau":
        s=scope(s).replace("zh-CN.2","zh-CN.3")
        s=re.sub(r'\b[Ff]2\b',lambda m:m[0][0]+"3",s)
        s=replace(s,'local function dance_loop(p, ped, me, face_me)','local function dance_loop(p, ped, me, face_me)\n  if not Outfit.eligible(ped) then return end')
        s=replace(s,'local function can(a, p) return points(p) >= a.min','local function can(a, p, ped)\n  if (a.id == "dance" or a.id == "party") and not Outfit.eligible(ped) then return false end\n  return points(p) >= a.min')
        s=replace(s,'if can(a, p) then','if can(a, p, target) then',2)
        assert 'local LANG_OVERRIDE = "zh"' in s and 'just_pressed("F3")' in s
    elif "spicynpc_lang" in file:
        s=s.replace("F2","F3").replace("zh-CN.2","zh-CN.3")
    write(out/file,s)
assert len(list(out.rglob("*.luau")))==15
copy(sdk/"scripts/lib/vise_test.luau",work/"testlib/vise_test.luau")
cases=read(st/"tests/SpicyNPC/spicynpc.test.luau").replace("F2","F3").replace("zh-CN.2","zh-CN.3")
cases=replace(cases,'    T.press("F9")','    T.press("F2")\n    T.press("F9")')
cases+='''
T.test("adult model table accepts only registered keys",function()
    local allowed=require("spicynpc_adult_models")
    T.equal(allowed["cf33e8150110e5c8"],true)
    T.equal(allowed["0000000000000000"],nil)
    local outfit=require("spicynpc_outfit")
    T.equal(outfit.eligible(0),false)
end)
'''
write(work/"tests/spicynpc.test.luau",cases)
test(out/"scripts",work/"tests",work/"testlib","spicy")
combined=work/"combined"
for f in (v/"scripts").rglob("*"):
    if f.is_file() and f.suffix in (".luau",".png") and ".data" not in f.parts and not f.name.startswith(("spicynpc","snpc_")) and "spicynpc" not in f.parts:
        copy(f,combined/f.relative_to(v/"scripts"))
for f in (out/"scripts").rglob("*"):
    if f.is_file():
        dest=combined/f.relative_to(out/"scripts")
        assert not dest.exists(),dest
        copy(f,dest)
test(combined,work/"tests",work/"testlib","together")
test(combined,dev/"AssassinSystem/tests/contract",work/"testlib","wuming")

