"""Prepare an offline interaction-data copy for 1.0.2.1. Does not install or edit a live archive."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile

BASE = 'e5af629ef458bb7be55cae3dc890c69613c8028060ac765d54a4ccd73991640c'
RESOURCE = 'b5933af9af2bd64fdba92511f987f30ef1b612ed1331c1c4bd70bdd4d3ac9d4d'
MODIFIED = 'd1bf0d1fb4b308072675818ba066eb824ee0b71c595e7abe1b42407f0a435bba'
ENTRY = 'data/ai/entityinteractiondata'
TARGET = '8BCE06CA'
FIELDS = ((1652424, 'DDDB48F9'), (2801360, '49817119'))

def require(ok, what):
    if not ok:
        raise ValueError(what)

def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

def edit(data):
    require(hashlib.sha256(data).hexdigest() == RESOURCE, 'unexpected interaction data')
    after = bytearray(data)
    for offset, original in FIELDS:
        value = bytes.fromhex(original)[::-1]
        require(data.count(value)==1 and data[offset:offset+4]==value, 'wrong kit field')
        after[offset:offset+4] = bytes.fromhex(TARGET)[::-1]
    require(hashlib.sha256(after).hexdigest()==MODIFIED, 'unexpected output')
    return after

def validate_xml(before, after):
    start = before.index('<Key>hash_1DEA0C04</Key>')
    end = before.index('</Value>', start)
    record = before[start:end]
    require('<hash_3C5FE332>hash_DDDB48F9</hash_3C5FE332>' in record and
            '<Override>hash_49817119</Override>' in record and
            '<Override>hash_88632B9E</Override>' in record and
            '7715711471892928598' in record, 'unexpected interaction selector')
    require(before.count('<hash_201FE979>hash_1DEA0C04</hash_201FE979>') == 76, 'wrong prop list')
    for _, kit in FIELDS:
        record = record.replace('hash_'+kit, 'hash_'+TARGET)
    require(after == before[:start]+record+before[end:], 'unexpected XML difference')

def prepare(cli, exe, archive, dest):
    require(not dest.exists() and archive.resolve()!=dest.resolve(), 'choose a new output path')
    require(digest(archive)==BASE, 'archive differs from the supported build')
    def run(*args):
        subprocess.run([cli, *args], check=True)
    with tempfile.TemporaryDirectory(prefix='BlackGear04-') as folder:
        work = Path(folder)
        def extract(src, name):
            run('rpf9','extract',src,work/name,'--entry',ENTRY,'--exe',exe,'--decrypt')
            path = work/name/ENTRY
            out = work/(name+'.xml')
            run('meta','to-xml',path,out,'--anyway')
            return path.read_bytes(),out.read_text(encoding='utf8')
        src,xml = extract(archive,'before')
        new = edit(src)
        payload = work/'interaction'
        payload.write_bytes(new)
        run('rpf9','patch',archive,'--entry',ENTRY,'--with',payload,'--exe',exe,'--out',dest,'--quiet')
        run('rpf9','verify-patch',archive,dest,'--exe',exe)
        actual,xml2 = extract(dest,'after')
        require(actual==new, 'readback mismatch')
        validate_xml(xml,xml2)
        require(digest(archive)==BASE,'source changed')
        print('PASS: readback matches, only two interaction fields changed. SHA256',digest(dest))

if __name__=='__main__':
    prepare(*map(Path,sys.argv[1:]))
