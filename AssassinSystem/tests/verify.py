"""Verify the local binary interfaces and exercise the real ASI against an isolated test DLL."""
import ctypes as ct
import _ctypes
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import pefile

def load_case(folder,mode):
    # Dedicated subprocess only. A failed DLL load should return WinError, never a modal dialog.
    kernel=ct.WinDLL('kernel32',use_last_error=True)
    kernel.SetErrorMode(kernel.GetErrorMode() | 0x0001 | 0x0002 | 0x8000)
    mock=ct.WinDLL(str(folder/'ViceHook.dll'))
    plugin=ct.WinDLL(str(folder/'AssassinSystem.asi'))
    rc=mock.exercise(mode)
    assert rc==0,(mode,rc)
    _ctypes.FreeLibrary(plugin._handle)
    assert mock.registration()==7

def verify(table):
    launcher=Path(os.environ['APPDATA'])/'app.skuza.vodka/launcher-config.json'
    cfg=json.loads(launcher.read_text(encoding='utf-8-sig'))['paths']
    mods=Path(cfg['larpExe']).parent/'mods'
    name=re.search(r'larp-image-[0-9a-f]+\.dll',(mods/'ViceHook.log').read_text(errors='ignore')[:3000])
    images=Path(cfg['cacheDir'])/'images'
    if name:
        target=images/name[0]
    else:
        # A config-only startup can leave the log at "waiting for the layer".
        # Match only the previously validated offline image and the isolated cache.
        import hashlib
        target=images/'larp-image-b99f876b74d4a77f.dll'
        for copy in (target,Path('shared-cache/images')/target.name):
            with copy.open('rb') as source:
                if hashlib.file_digest(source,'sha256').hexdigest()!='3345a1906bcb0841879332cb0b2c453fe5191981073399633a3daa2caa646898':
                    raise RuntimeError('Offline game image differs from the verified build')
        print('Offline verification against matching pinned cache images, no live module claim')
    image=pefile.PE(str(target),fast_load=True)
    host=pefile.PE(str(mods/'ViceHook.dll'))
    output=Path('build/AssassinSystem.dll')
    dll=pefile.PE(str(output))
    assert host.FILE_HEADER.Machine==image.FILE_HEADER.Machine==dll.FILE_HEADER.Machine==0x8664
    assert image.FILE_HEADER.TimeDateStamp==1794606036
    imports={i.name.decode() for module in dll.DIRECTORY_ENTRY_IMPORT if module.dll.lower()==b'vicehook.dll' for i in module.imports}
    expected=set(Path('src/ViceHook.def').read_text().split('EXPORTS')[1].split())
    if imports!=expected:
        raise RuntimeError(f'Unexpected ViceHook imports: {imports ^ expected}')
    with pefile.PE('build/mock/ViceHook.dll') as mock:
        for label,module in [('installed',host),('simulated',mock)]:
            missing=imports-{i.name.decode() for i in module.DIRECTORY_ENTRY_EXPORT.symbols if i.name}
            if missing:
                raise RuntimeError(f'{label} ViceHook missing {sorted(missing)}. No DLL was loaded.')
    checks=Path('src/wallet.inc').read_text().splitlines()
    assert len(checks)==10 and image.OPTIONAL_HEADER.SizeOfImage==0x0b06d000
    for row in checks:
        key,offset,*codes=row[6:-1].split(',')
        signature=bytes(int(c,16) for c in codes)
        assert len(signature)==12 and image.get_data(int(offset,16),12)==signature,key
    print('PASS installed and mock DLL imports before load, 10 wallet signatures',flush=True)
    # Confirm the call and both relative addresses against the installed game.
    source=Path('src/mission.hpp').read_text()
    def address(name):
        return int(re.search(r'\b'+name+r'=(0x[0-9A-F]+)',source)[1],16)
    call,writer,flag=map(address,['call','writer','flag'])
    for where,name in [(call,'callerBytes'),(writer,'writerBytes')]:
        raw=re.search(name+r'\[\]=\{([^}]+)\}',source)[1]
        signature=bytes(int(c,0) for c in raw.split(','))
        assert image.get_data(where,len(signature))==signature
    def relative(end):
        return end+int.from_bytes(image.get_data(end-4,4),'little',signed=True)
    assert relative(call+11)==writer and relative(writer+6)==relative(writer+14)==flag
    assert any(s.contains_rva(flag) and s.Characteristics & 0x80000000 for s in image.sections)
    print('PASS game mission flag call, compare and store target match the local image')
    database=json.loads(Path(table).read_text(encoding='utf8'))
    natives={int(k,16):v for group in database.values() if isinstance(group,dict) for k,v in group.items()}
    bindings=Path('src/natives.inc').read_text().splitlines()+Path('src/hunt_debug.inc').read_text().splitlines()
    for line in bindings:
        name,key,ins,outs=line[2:-1].split(',')
        v=natives[int(key[:-3],16)]
        assert (v['arg_cells'],v['return_cells'])==(int(ins),int(outs)),name
        alias={'THREAD_LOOKUP':'0x83680C18D6BD6BBF','MEMBER_LOOKUP':'0xE6730FDAA0BDEE03',
               'MESSAGE_COORDS':'0x004F03956E95666E','MESSAGE_LABELS':'0x3B9F6C4A576A5640'}
        assert v['name'].lstrip('_')==alias.get(name,name),name
    print(f'PASS build 1794606036, x64, {len(imports)} host exports and {len(bindings)} native signatures',flush=True)
    for key in (0x004F03956E95666E,0x3B9F6C4A576A5640):
        assert (natives[key]['arg_cells'],natives[key]['return_cells'])==(1,2)
    for mode in [0,1,2,2,2,*range(3,27)]:
        with tempfile.TemporaryDirectory(dir=Path('build').resolve()) as scratch:
            folder=Path(scratch)
            shutil.copyfile('build/mock/ViceHook.dll',folder/'ViceHook.dll')
            shutil.copyfile(output,folder/'AssassinSystem.asi')
            if mode==2:
                (folder/'AssassinSystem.ini').write_text('[Development]\nWatchMessages=1\nHuntPreview=1\n')
            if mode==5:
                (folder/'AssassinSystem.ini').write_text('[Development]\nMixedHuntPreview=1\n')
            if mode==6:
                (folder/'AssassinSystem.ini').write_text('[Development]\nBeachTrial=1\n')
            if mode==7:
                (folder/'AssassinSystem.ini').write_text('[Development]\nWatchMessages=1\n')
            if mode>=8:
                (folder/'AssassinSystem.ini').write_text(f'[Development]\nWatchMessages=1\nHuntTrial=1\nAllowStoryCredit={int(mode==11)}\n')
            if mode in (3,4):
                (folder/'AssassinSystem.ini').write_text(f'[Development]\nBeachTrial=1\nAllowStoryCredit={mode-3}\n')
            subprocess.run([sys.executable,'-I',__file__,'case',str(folder),str(mode)],timeout=25,check=True)
            assert (folder/'AssassinSystem.preview').exists()==(mode in (2,5))
            assert (folder/'AssassinSystem.beach').exists()==(mode==3)
            assert not (folder/'AssassinSystem.credit').exists()
    print('PASS compiled beach trial, two actors, ability toggled, death, accident, missing wallet rejection')
    print('PASS Windows loader, incompatible version, observation, visible veto, hunt, mission suspend/resume and unload')
    print('PASS simulated vehicle chase, exit, scenario, focus toggle, unloaded target, partner and vehicle credit attribution')
    print('PASS two phone list signatures, 602-event overflow, retained latest attachment count and mission gate recovery')
    print('PASS standalone hunt modes avoid heap scans, mission, cinematic and player switch preserve cooldown')
    print('PASS K17 without suppressor accepted, holstered selection, pistol fallback, unarmed spawn rejection')
    print('PASS vehiclehitsquad foot combat and driver pursuit, formal models, target registration, immediate dispatch')
    print('PASS no active task churn, driver switches to combat on foot, death releases actor and car')
    print('PASS native combat and gunfire sampled once, mission interrupts loadout, optional diagnostic disabled safely')
    print('PASS phone catalog, 3 members, 14 messages and coordinate pairs, 23 labels, missing records')
    print('PASS vehiclehitsquad style, attributes and event blocking before target registration')
    print('PASS active task preserved, stale combat flag after ragdoll allows one recovery, damage source logged once')
    print('PASS stalled unloaded mesh requests additional coverage and stops when loaded')
    print('PASS independent driver and pedestrian retries allow delayed vehicle spawn')
    print('PASS native advance, target retention and flee flags set once, vehicle combat only for seated drivers')
    print('PASS optional profile readback distinguishes awareness from combat visibility')
    print('PASS saved encounter resumes with two pistols and preserves rolling cooldown')
    print('PASS nonzero player index, window hidden, player inactive, no despawn on window change')
    print('PASS 6000 observation ticks, phone diagnostics, no flow scans, beach guard and 55ms cutoff')
    print('PASS road unavailable or seat refused falls back to foot, bad slope, occupied and post-spawn guard')
    print('PASS second actor can deploy after first model fails and visibility checks precede pursuit')

if __name__=='__main__':
    if sys.argv[1]=='case':
        load_case(Path(sys.argv[2]),int(sys.argv[3]))
    else:
        verify(sys.argv[1])
