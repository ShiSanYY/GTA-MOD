"""Build an isolated stock animation view. Keep older graph utilities for rollback audits only."""
from pathlib import Path
import hashlib, json, os, shutil, stat, struct, subprocess, sys, tempfile

ROOT=Path(__file__).resolve().parent
GAME=Path("E:/GTA/GTA6-UserData/Game-Plugins")
TOOLS=Path("E:/GTA/ModsDev/_tools")
TOOL=TOOLS/"openrage-0.2.0-windows-x64/openrage-cli.exe"
SCRATCH=ROOT/"build/tmp"
VIEW=ROOT/"test-game-0.2.10"
REPORT=ROOT/"native-0.2.10.json"
LEGACY_VIEW=ROOT/"test-game-0.2.7"
ARCHIVE=GAME/"data.rpf"
BASE="494A5DF9E897AD3C73688F6D39F4DA208A0CBE7F04B95EB0786CEF2883287417"
LEGACY_EXPECTED="6B25A108C5966CAD3537F0FD5F33E01FAB4BEEAE1889D1DEC2DDCA00D6765E28"
PATH="data/loco/collections/"
MOTIONS="257FD377B7CD69F404CDAE9C4DFE786170C15FCE318DD8BB40BA5937A5C0450F"
CONDITIONS="2A51F111CFC6CD4D1A58224E5EEAA068316B6C7FB7EB5E9ECBED1D8CCBCE54CE"
# Native variety's third word identifies the movement dictionary. Preserve
# native playback, motion order, weights, transition curves and durations.
RUN,WALK,IDLE=0x6103EF85,0x9F42C762,0xF33E7E8B
TARGET={IDLE:0xA4E80522,WALK:0xB58CADAE,RUN:0xB58CADAE}
GROUPS=[(RUN,2),(WALK,2),(IDLE,2),(WALK,2),(RUN,3),(RUN,3),(WALK,2),(IDLE,2),(IDLE,3)]

def check(ok,why):
    if not ok: raise RuntimeError(str(why))

def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest().upper()

def local(path):
    check(path.resolve()==path and not path.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT,path)

def select(m,c):
    check(hashlib.sha256(m).hexdigest().upper()==MOTIONS,"motions changed")
    check(hashlib.sha256(c).hexdigest().upper()==CONDITIONS,"conditions changed")
    m,c=bytearray(m),bytearray(c)
    off=0x211F50
    changes=[]
    for group,count in GROUPS:
        for _ in range(count):
            clip,prop,gait=struct.unpack_from("<III",m,off)
            check((prop,gait)==(0x7CFB6740,group),"motion group layout")
            if clip!=TARGET[gait]:
                struct.pack_into("<I",m,off,TARGET[gait])
                changes.append(off)
            off+=12
    check(off==0x21204C and len(changes)==18,"unexpected clip selection")
    # searches -> 68CF01D2/169BBC92 -> C8A7C28D -> nine motion groups.
    # The existing per-ped boolean is now read from the script section.
    check(struct.unpack_from("<5I",c,0x64B08)==(0x169BBC92,0,0,1,0x461E92AF),"gate")
    check(struct.unpack_from("<I",c,0x50668)[0]==0xE7A8CDF1,"SCRIPT section")
    struct.pack_into("<I",c,0x64B18,0xE7A8CDF1)
    # Human/FidgetTimers already owns 40F3E477 (3..8). Never change the
    # global timer, clear BlockFidgets, or bypass weapon and mode filters.
    # The last window used the long 8..15 signal and stopped at 75 even
    # though PainTimer.Duration is 100. Include the final 100 endpoint.
    check(struct.unpack_from("<I8xffII",c,0x208c0)==
          (0x445B063D,50.,75.,0x101,0x461E92AF),"late timer")
    check(struct.unpack_from("<5I",c,0x64ae0)==
          (0xDF6DBF31,0,0,1,0x461E92AF),"late pulse")
    struct.pack_into("<f",c,0x208d0,101.)
    struct.pack_into("<I",c,0x64ae0,0x40F3E477)
    # Run 86DE7AD9 checks the late window but all three nested variants
    # check the middle one. Point just these variants at their parent.
    late=(0x68CF01D2,0x8686730B)
    check(struct.unpack_from("<II",m,0x670760)==late,"run parent")
    for pos in (0x670768,0x670770,0x670778):
        check(struct.unpack_from("<II",m,pos)==(late[0],0xBBD735BB),"run child")
        struct.pack_into("<II",m,pos,*late)
    return {"motions":m,"conditions":c}

def call(*args):
    env=dict(os.environ,TEMP=str(SCRATCH),TMP=str(SCRATCH),
             OPENRAGE_GTA6_EXE=str(GAME/"game_scarlett_master.exe"),
             OPENRAGE_GTA6_KEYS=str(TOOLS/"archive-keys.dat"))
    p=subprocess.run([TOOL,"rpf9",*args],cwd=ROOT,env=env,capture_output=True)
    if p.returncode: raise RuntimeError((p.stderr+p.stdout).decode(errors="replace")[-800:])

def extract(archive,dest):
    for name in ("motions","conditions"):
        call("extract",archive,dest,"--entry",PATH+name,"--decrypt")
    return [(dest/PATH/name).read_bytes() for name in ("motions","conditions")]

def build():
    check(not VIEW.exists() and not REPORT.exists(),"test game already exists")
    SCRATCH.mkdir(parents=True,exist_ok=True)
    local(SCRATCH)
    with tempfile.TemporaryDirectory(dir=SCRATCH,prefix="iv-") as folder:
        tmp=Path(folder)
        # Start with an independent byte-for-byte copy, never the old
        # post-hospital overrides. Preserve installed unrelated data edits.
        view=tmp/"game"
        view.mkdir()
        output=view/"data.rpf"
        shutil.copyfile(ARCHIVE,output)
        check(output.stat().st_nlink==1 and digest(output)==BASE,"stock data.rpf copy")
        shared=[]
        copies={}
        for src in GAME.rglob("*"):
            local(src)
            if not src.is_file() or src==ARCHIVE or src.suffix.lower() in (".log",".ini",".seed"):continue
            rel=src.relative_to(GAME).as_posix()
            dst=view/rel
            dst.parent.mkdir(exist_ok=True,parents=True)
            if src.suffix.lower() in (".rpf",".ttpf") and src.stat().st_size>=32*1024*1024:
                dst.hardlink_to(src)
                shared.append(rel)
            else:
                shutil.copyfile(src,dst)
                copies[rel]=digest(src)
                check(digest(dst)==copies[rel],rel)
        check(digest(ARCHIVE)==BASE,"source changed")
        info=dict(source=BASE,isolated=digest(output),shared=shared,copies=copies)
        check(info["isolated"]==BASE,"unexpected output")
        view.rename(VIEW)
        REPORT.write_text(json.dumps(info,indent=2),encoding="utf8")

def verify():
    local(VIEW)
    local(REPORT)
    info=json.loads(REPORT.read_text(encoding="utf8"))
    file=VIEW/"data.rpf"
    local(file)
    check(file.stat().st_nlink==1 and not file.samefile(ARCHIVE),"shared data.rpf")
    check(info.get("source")==BASE and info.get("isolated")==BASE and digest(file)==BASE,
          "expected an unmodified data.rpf and matching isolation manifest")
    for rel in info["shared"]:
        check(rel not in ("data.rpf","game_scarlett_master.exe") and (GAME/rel).samefile(VIEW/rel),rel)
    for rel in ("game_scarlett_master.exe","script.rpf"):
        check(digest(GAME/rel)==digest(VIEW/rel)==info["copies"][rel],rel)
    print("PASS original animation data.rpf", info["isolated"],"shared streaming files",len(info["shared"]))

if __name__=="__main__":
    check(ROOT==Path("E:/GTA/ModsDev/InjuryVisualization"),ROOT)
    cfg=json.loads((Path(os.environ["APPDATA"])/"app.skuza.vodka/launcher-config.json").read_text(encoding="utf-8-sig"))
    check(Path(cfg["paths"]["gameDir"])==GAME,"gameDir changed")
    local(GAME)
    local(ARCHIVE)
    check(digest(ARCHIVE)==BASE,"installed data.rpf changed, review before rebuilding")
    if sys.argv[1:]==["--preflight"]:
        check(BASE!=LEGACY_EXPECTED,"pain mapping must not be active")
        if VIEW.exists() or REPORT.exists():verify()
        print("PASS installed data hash, no motion patches")
        sys.exit(0)
    if sys.argv[1:]==["--build"]:build()
    else:check(sys.argv[1:]==["--check"],"use --build or --check")
    verify()
