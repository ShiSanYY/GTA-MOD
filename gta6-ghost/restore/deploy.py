"""Install or revert this one event patch in the configured, stopped game."""
import json, os, shutil, subprocess, sys, tempfile, datetime
from pathlib import Path
import build as b

def stopped():
    subprocess.run(['powershell.exe','-NoProfile','-NonInteractive','-Command',
        'if (Get-Process -Name vodka,larp,game_scarlett_master -ErrorAction SilentlyContinue) { exit 23 }'],check=True)
    cfg=json.loads((Path(os.environ['APPDATA'])/'app.skuza.vodka/launcher-config.json').read_text(encoding='utf-8-sig'))['paths']
    b.require(Path(cfg['gameDir'])==b.game,'Launcher directory changed')
    # A launcher-only run can truncate ViceHook.log before it records the game.
    b.check_build()
    log=(Path(cfg['larpExe']).parent/'mods'/'ViceHook.log').read_bytes()[:1600]
    if b'Xbox Series' in log:
        b.require(b'1794606036 (Xbox Series 1.0.2.1)' in log,'Unexpected logged build')

def main(folder,action):
    stopped()
    info,=json.loads((folder/'build.json').read_text())
    live=b.game/b.jobs[1][0]
    b.require(live==Path(info['path']) and action in ('install','revert'),'Target')
    orig=folder/'original'/live.name
    staged=folder/live.name
    prev,nxt=('before','after') if action=='install' else ('after','before')
    supported={
        '4d7f87158a1be7e5e4f15ef195ddaa804be94d2ecaafaa9172150f7b6b8abf94': b.jobs[1][3],
        '52184c50a0f7945c0c048743f370d95ae7f4e5d0b90c703ea0512eed77bb4c07': b.three_resource,
    }
    b.require(info['before'] in supported and supported[info['before']]==info['resourceBefore'],'Unsupported original')
    b.require(live.stat().st_nlink==1 and not live.is_symlink(),'Shared archive')
    stamp=lambda p:(p.stat().st_ino,p.stat().st_size,p.stat().st_mtime_ns)
    baseline=(stamp(live),stamp(orig))
    b.require(not orig.samefile(live) and b.sha(orig)==info['before'],'Backup mismatch')
    print('Original backup checked',flush=True)
    b.require(b.sha(live)==info[prev],'Live archive changed')
    if action=='revert':
        b.require(not staged.exists(),'staging path in use')
        shutil.copy2(orig,staged)
    staged_stamp=stamp(staged)
    b.require(b.sha(staged)==info[nxt] and staged.stat().st_nlink==1 and not staged.is_symlink(),'Build changed')
    manifest=dict(info,build=1794606036,game='Xbox 1.0.2.1',action=action,backup=str(orig),date=datetime.datetime.now().isoformat())
    record=folder/(action+'.json')
    record.write_text(json.dumps(manifest,indent=2))
    stopped()
    b.require(baseline==(stamp(live),stamp(orig)) and staged_stamp==stamp(staged),'File changed during verification')
    os.replace(staged,live)
    print('Switched. Verifying installed archive',flush=True)
    b.require(b.sha(live)==info[nxt],'Readback')
    with tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parents[1]) as tmp:
        _,path,key,_=b.jobs[1]
        result=b.extract(live,Path(tmp)/'live',path,key)
        b.require(b.sha(result)==info['resource'+nxt.title()],'Installed entry mismatch')
        if action=='install':
            b.validate(b.xml(b.extract(orig,Path(tmp)/'before',path,key)),b.xml(result),
                       info['resourceBefore']==b.three_resource)
    manifest.update(verified=True,checked=datetime.datetime.now().isoformat())
    record.write_text(json.dumps(manifest,indent=2))
    print('PASS',manifest)

if __name__=='__main__': main(Path(sys.argv[1]).resolve(),sys.argv[2])
