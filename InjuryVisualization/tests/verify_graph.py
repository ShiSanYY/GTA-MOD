"""Historical 0.2.7-0.2.9 offline validation of both motion and nested variety eligibility on this build."""
import hashlib, re, runpy, struct, subprocess, tempfile
from pathlib import Path
from xml.etree import ElementTree as ET
from collections import Counter
from itertools import zip_longest

n=runpy.run_path(str(Path(__file__).resolve().parents[1]/"native_data.py"))
def check(ok,why):
    if not ok: raise RuntimeError(why)

# Physical order of motion descriptors in the stock archive. The first
# idle group has unguarded variants, all others repeat the parent filter.
early,mid,late=0xF881D346,0xBBD735BB,0x8686730B
walk,run,idle=0x9F42C762,0x6103EF85,0xF33E7E8B
groups=((run,early,2),(walk,late,2),(idle,mid,2),(walk,early,2),
        (run,mid,3),(run,late,3),(walk,mid,2),(idle,early,2),(idle,late,3))
def validate(m,c):
    conditions={}
    for k,offset,pulse in ((early,0x20890,0x64ab8),(mid,0x208f0,0x64b30),(late,0x208c0,0x64ae0)):
        name,lo,hi,flags,section=struct.unpack_from("<I8xffII",c,offset)
        check(name==0x445B063D and section==0x461E92AF,"not animation PainTimer")
        check(flags==(0x100 if k==early else 0x101),"range flags")
        check(struct.unpack_from("<5I",c,pulse)==(0x40F3E477,0,0,1,0x461E92AF),"pulse")
        conditions[k]=(lo,hi)
    check(conditions=={early:(0,25),mid:(25,50),late:(50,101)},"late coverage")
    check(struct.unpack_from("<5I",c,0x64b08)==(0x169BBC92,0,0,1,0xE7A8CDF1),"script gate")
    off=0x211f50
    ref=0x6706e0
    seen=Counter()
    for gait,window,count in groups:
        for _ in range(1 if (gait,window)==(idle,early) else 1+count):
            check(struct.unpack_from("<II",m,ref)==(0x68CF01D2,window),"motion/variant condition mismatch")
            ref+=8
        for _ in range(count):
            expected=0xA4E80522 if gait==idle else 0xB58CADAE
            check(struct.unpack_from("<III",m,off)==(expected,0x7CFB6740,gait),"wrong clip or gait")
            seen[gait,window]+=1
            off+=12
    check(ref==0x6707c0 and off==0x21204c and len(seen)==9 and sum(seen.values())==21,"cardinality")
    # Coverage model, not an assertion about the engine's equality convention.
    for v in [0,1,24.99,25,25.01,49.99,50,50.01,60,74.99,75,75.01,90,99.99,100]:
        for g in (idle,walk,run):
            check(sum(1 for w,(a,b) in conditions.items() if a<=v<b and seen[g,w])==1,"gap or overlap")
def counterexample(m,c):
    for name,pos,old,reason in [('motions',0x67076c,mid,'motion/variant condition mismatch'),
                                ('conditions',0x208d0,0x42960000,'late coverage'),
                                ('conditions',0x64ae0,0xDF6DBF31,'pulse'),
                                ('motions',0x211f50,0x85C2CE1B,'wrong clip or gait')]:
        data=bytearray(m if name=='motions' else c)
        struct.pack_into("<I",data,pos,old)
        try: validate(data,c) if name=='motions' else validate(m,data)
        except RuntimeError as error:
            check(str(error)==reason,"wrong failure")
        else: raise RuntimeError("missed regression "+reason)

def check_injury_branches(xml):
    root=ET.parse(xml)
    def branch(key):
        matches=[v for table in root.iter() for k,v in zip(table, list(table)[1:])
                 if k.tag=='Key' and k.text=='hash_'+key and v.tag=='Value']
        check(len(matches)==1, 'ambiguous condition '+key)
        return matches[0]
    def inputs(node):
        return Counter((v.findtext('Name'),v.findtext('Section'),v.find('hash_FEFEAB7B').get('value'))
                       for v in node.iter() if v.get('type')=='hash_63ED5021')
    check(inputs(branch('169BBC92'))==Counter({('hash_169BBC92','SCRIPT','true'):1}),
          'dedicated pain condition changed')
    check(inputs(branch('D360CDD6'))==Counter({('hash_AC181C79','SCRIPT','true'):1,
                                               ('hash_D352CB28','Code','true'):2}),
          'generic injury condition changed')
    # In this build the generic computed injury value has many consumers.
    # It is not a prerequisite of the dedicated gate or any of its windows.
    general=root.findall(".//Name[.='hash_FAE7D49C']")
    check(len(general)==45, "review computed injury readers")
    for k in ('169BBC92','F881D346','BBD735BB','8686730B'):
        node=branch(k)
        names=[n.text for n in node.iter("Name")]
        check(sorted(names)==(['hash_169BBC92'] if k=='169BBC92' else
                             ['hash_40F3E477','hash_445B063D']),"unexpected pain inputs "+k)
    print("PASS separate generic injury and post-hospital condition inputs",flush=True)

def audit():
    n["SCRATCH"].mkdir(parents=True,exist_ok=True)
    check(n['digest'](n['ARCHIVE'])==n['BASE'],"review new installed data.rpf")
    with tempfile.TemporaryDirectory(dir=n["SCRATCH"],prefix="verify-graph-") as folder:
        tmp=Path(folder)
        source=n['extract'](n['ARCHIVE'],tmp/'stock')
        patch=n['select'](*source)
        m,c=patch["motions"],patch["conditions"]
        validate(m,c)
        counterexample(m,c)
        archive=n['LEGACY_VIEW']/'data.rpf'
        if archive.is_file():
            check(n['digest'](archive)==n['LEGACY_EXPECTED'],"unexpected test archive")
            check(n['extract'](archive,tmp/'trial')==[m,c],"packed resources differ")
            print("PASS exact isolated archive readback",flush=True)
        # Compare decoded fields, never re-encode from potentially lossy XML.
        for name,expected in [('motions',{'hash_A3C66D4E':18,'hash_65A8D29B':3}),
                              ('conditions',{'hash_1489A048':1,'Name':1,'Section':1})]:
            (tmp/name).write_bytes(patch[name])
            for path,label in [(tmp/'stock'/n['PATH']/name,'a'),(tmp/name,'b')]:
                subprocess.run([n['TOOL'],'meta','to-xml',path,tmp/label,'--anyway'],
                               check=True,capture_output=True)
            if name=="conditions": check_injury_branches(tmp/"b")
            changed=Counter()
            with (tmp/'a').open(encoding='utf8') as a,(tmp/'b').open(encoding='utf8') as b:
                for x,y in zip_longest(a,b):
                    if x!=y:
                        check(bool(x and y),"XML length changed")
                        tag=re.match(r"\s*<([\w]+)",x)[1]
                        check(tag==re.match(r"\s*<([\w]+)",y)[1],"XML tag changed")
                        changed[tag]+=1
            check(changed==expected,"unexpected changes "+str(changed))
    print("PASS 9 native groups / 21 candidates, late-run mismatch, pulse, timing coverage and XML diff",flush=True)
if __name__=="__main__": audit()
