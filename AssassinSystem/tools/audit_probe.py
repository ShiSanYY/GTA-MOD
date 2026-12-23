"""Correlate a local phone trace with the exported catalog, without printing chat data."""
from pathlib import Path
import argparse
from collections import defaultdict
import re
import xml.etree.ElementTree as ET

def entries(node):
    return {k.text.removeprefix('hash_'):v for k,v in zip(node[::2],node[1::2])}

def report(run,db):
    catalog=ET.parse(db).getroot()
    log=(run/'mods/ViceHook.log').read_text(encoding='utf8',errors='replace')
    paths=(run/'observer/oml.log').read_text(encoding='utf8',errors='replace').splitlines()
    layout='message slots={} version={}'.format(catalog.find('saveDataSize').get('value'),
                                               catalog.find('version').get('value'))
    if layout not in log:
        raise ValueError('trace and exported catalog layouts differ')
    tables={k:entries(catalog.find(t)) for k,t in [('M','hash_CC1E1C91'),('T','threads'),('G','participants')]}
    batches=defaultdict(list)
    losses=set()
    for stamp,lost,line in re.findall(r'^\[([\d.:]+)\] \[Assassin\] trace lost=(\d+) (.*)$',log,re.M):
        if int(lost):
            losses.add(stamp)
        batches[stamp].extend(re.findall(r'\b([MTGRHALC])([0-9A-F]{8})\b',line))
    print(layout,'batches reporting loss',len(losses))
    for kind,table in tables.items():
        keys={key for batch in batches.values() for t,key in batch if t==kind}
        print(kind,'unique',len(keys),'found',len(keys & table.keys()))
    triples=[]
    for stamp,seq in batches.items():
        if stamp in losses:
            continue
        for (a,t),(b,m),(c,g) in zip(seq,seq[1:],seq[2:]):
            if a+b+c=='TMG':
                triples.append(t==g and g in tables['G'] and t in tables['T'] and
                               m in tables['M'] and tables['M'][m].findtext('threadHash')=='hash_'+t)
    print('adjacent T-M-G matches',sum(triples),'of',len(triples))
    names=re.compile(r'cellphone_(?:texts|contacts)|/global(?:\.\w+)?$|52fdc36226b76ab0|aa80bc769d1e8141|0691181643bace08',re.I)
    for prefix in ['open ','SERVE ']:
        rows=[s for s in paths if s.startswith(prefix)]
        print(prefix.strip(),len(rows),'phone or global candidates',sum(bool(names.search(s)) for s in rows))
    for line in log.splitlines():
        if 'roam gate=' in line or 'focus: another program' in line or 'phone=1 gps=' in line:
            print(line)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('run',type=Path)
    p.add_argument('database',type=Path)
    args=p.parse_args()
    report(args.run,args.database)
