"""Exercise the switch logic with four tiny fixtures in an isolated directory."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import subprocess
import re

script = (Path(__file__).resolve().parents[1]/'tools/switch-version.ps1').read_text('utf8')
with TemporaryDirectory(prefix='BG-switch-') as tmp:
    sandbox=Path(tmp)
    for d in ('tools','dist/mods','game','mods','vault'):
        (sandbox/d).mkdir(parents=True)
    values={'base':b'original data','patched':b'new data','old':b'original plugin','new':b'new plugin'}
    for name,content in values.items():
        script=re.sub(r"(?m)^\$"+name+r" = '[0-9A-F]+'$", "$"+name+" = '"+hashlib.sha256(content).hexdigest()+"'", script)
    for name,d in [('root','game'),('mods','mods'),('backups','vault')]:
        script=re.sub(r"(?m)^\$"+name+" = .+$",lambda _:"$"+name+" = '"+str(sandbox/d).replace("'","''")+"'",script)
    script=script[:script.index('function Confirm-BlackGearOffline')]+'''function Confirm-BlackGearOffline {}
'''+script[script.index("if ($Action -eq 'Check')"):]
    assert 'E:\\' not in script
    path=sandbox/'tools/test.ps1'
    path.write_text(script,encoding='utf8')
    def run(action,success=True):
        p=subprocess.run(['pwsh','-NoProfile','-File',path,'-Action',action,'-Archive',sandbox/'patch'],cwd=sandbox,capture_output=True)
        assert (p.returncode==0)==success,p.stderr
    data=sandbox/'game/data.rpf'
    plugin=sandbox/'mods/BlackGear.asi'
    data.write_bytes(values['base'])
    plugin.write_bytes(values['old'])
    (sandbox/'dist/mods/BlackGear.asi').write_bytes(values['new'])
    (sandbox/'patch').write_bytes(b'wrong')
    run('Install',False)
    assert (data.read_bytes(),plugin.read_bytes())==(values['base'],values['old'])
    (sandbox/'patch').write_bytes(values['patched'])
    run('Install')
    assert (data.read_bytes(),plugin.read_bytes())==(values['patched'],values['new'])
    run('Install',False)
    run('Restore')
    assert (data.read_bytes(),plugin.read_bytes())==(values['base'],values['old'])
    print('PASS: guarded install, backup, duplicate and wrong build refusal, rollback')
