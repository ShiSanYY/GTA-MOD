"""Reproducible local-only asset trial. All output stays under build, never the game."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[1]
generator=root/'tools/phone_assets.py'
model=runpy.run_path(str(generator))

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--cli',type=Path,default=Path('E:/GTA/ModsDev/_tools')/'openrage-0.2.0-windows-x64/openrage-cli.exe')
    args=p.parse_args()
    config=Path(os.environ['APPDATA'])/'app.skuza.vodka/launcher-config.json'
    game=Path(json.loads(config.read_text(encoding='utf-8-sig'))['paths']['gameDir']).resolve(strict=True)
    cli=args.cli.resolve(strict=True)
    story=game/'pack/story000/story000.rpf'
    data=game/'data.rpf'
    stats=[(p.stat().st_size,p.stat().st_mtime_ns) for p in (story,data)]
    env=dict(os.environ,OPENRAGE_GTA6_EXE=str(game/'game_scarlett_master.exe'),
             OPENRAGE_GTA6_NAMES=str(cli.parent/'gta6_names'))
    folder=(root/'build').resolve()
    if folder.is_relative_to(game) or not folder.is_relative_to(root):
        raise ValueError('build must be in this project and outside the installation')
    folder.mkdir(exist_ok=True)
    d=Path(tempfile.mkdtemp(prefix='phone-assets-',dir=folder))
    print('Local scratch:',d,flush=True)
    def run(*argv):
        result=subprocess.run([str(cli),*map(str,argv)],env=env,cwd=d,stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT,timeout=240)
        if result.returncode:
            raise RuntimeError(result.stdout.decode('utf8',errors='replace')[-1800:])
    def export(archive,out,fmt):
        run('rpf9','export',archive,'--out',out,'--as',fmt,'--jobs',3)
    def generate(target,verify=False):
        subprocess.run([sys.executable,'-I',str(generator),str(d/'open/script_data'),
                        str(d/'open/chinesesimp_final'),str(target),*(['--verify'] if verify else [])],check=True)
    for archive,path in [(story,'levels/americas/script_data'),(data,'data/lang/chinesesimp_final')]:
        run('rpf9','extract',archive,d/'archives','--entry',path)
        inner=d/'archives'/path
        export(inner,d/'open','open')
        if archive==story:
            export(inner,d/'native','native')
    stage=d/'stage'
    generate(stage)
    loose=d/'local-only'
    loose.mkdir()
    check=d/'readback'
    (check/'script_data').mkdir(parents=True)
    (check/'chinesesimp_final').mkdir()
    for name in ['cellphone_contacts','cellphone_texts']:
        run('meta','from-xml',stage/'script_data'/(name+'.xml'),loose/name,
            '--like',d/'native/script_data'/name)
        # Map iteration can change order on export. Compare all keys and values below.
        run('meta','to-xml',loose/name,check/'script_data'/(name+'.xml'),'--anyway')
    # Use a throwaway archive only as a text-table compiler. It must never be mounted.
    (d/'compiler').mkdir()
    tmp=d/'compiler/check-cn.rpf'
    run('gta6','text','add',d/'archives/data/lang/chinesesimp_final',
        model['key']('anonymous_label').replace('hash_','0x'),'无名','--entry','global','--out',tmp)
    source=d/'translation/check-cn.rpf'
    source.mkdir(parents=True)
    (source/'global.json').write_bytes((stage/'chinesesimp_final/global.json').read_bytes())
    run('rpf9','import',tmp,'--from',source.parent,'--out',d/'compiled')
    for fmt,file in [('open','global.json'),('native','global')]:
        export(d/'compiled/check-cn.rpf',d/fmt,fmt)
        output=check/'chinesesimp_final'/file if fmt=='open' else loose/file
        output.write_bytes((d/fmt/'check-cn.rpf'/file).read_bytes())
    generate(check,True)
    if stats!=[(p.stat().st_size,p.stat().st_mtime_ns) for p in (story,data)]:
        raise RuntimeError('source changed during build')
    manifest={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in loose.iterdir()}
    (d/'verified.json').write_text(json.dumps(manifest,indent=2),encoding='utf8')
    print('PASS local resource roundtrip only. No installation or in-game delivery.',flush=True)

if __name__=='__main__':
    main()
