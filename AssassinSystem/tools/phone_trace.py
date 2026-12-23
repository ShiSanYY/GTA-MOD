"""Read the local diagnostic log without touching the running game or the profile."""
from pathlib import Path
import argparse
import re
from collections import deque

def milliseconds(stamp):
    h,m,s,ms=map(int,re.split(r'[:.]',stamp))
    return ((h*60+m)*60+s)*1000+ms

def matches(lines):
    """Attach nearby lookup candidates to GPS changes. Never infer delivery or a click."""
    pending=[]
    events=[]
    previous=None
    day=0
    last=0
    for line in lines:
        stamp=re.match(r'^\[(\d\d:\d\d:\d\d\.\d{3})\] \[Assassin\] ',line)
        if not stamp:
            continue
        now=milliseconds(stamp[1])
        if last-now>43200000:
            day+=86400000
        last=now
        now+=day
        if 'trace lost=' in line:
            lost=int(re.search(r'trace lost=(\d+)',line)[1])
            for token in re.findall(r' [MAL][0-9A-F]{8}(?:\[\d+\])?',line):
                events.append((now,token.strip(),lost))
        if gps:=re.search(r'phone=\d gps=(\d) xy=\(([^)]+)\)',line):
            value=gps.groups()
            if previous is not None and value!=previous and value[0]=='1':
                pending.append((now,stamp[1],value[1]))
            previous=value
    for now,stamp,xy in pending:
        # The monitor flushes once per second, so a lookup can be printed after the GPS change.
        window=[(token,lost) for t,token,lost in events if -1250<=t-now<=1250]
        keys={token[1:] for token,_ in window if token.startswith('M')}
        candidates=sorted({token for token,_ in window if token[0] in 'AL' and token[1:9] in keys})
        quality='partial' if any(lost for _,lost in window) else 'observed'
        yield stamp,'GPS change',xy,'nearby M+A/L',','.join(candidates) or 'none',quality

def analyze(lines):
    recent=deque(maxlen=18)
    phone=gps=None
    ready=set()
    records=[]
    calls=0
    for s in lines:
        if '[Assassin]' not in s:
            continue
        time=s.split(']',1)[0].strip('[')
        if m:=re.search(r'watcher (\w+) ready',s):
            ready.add(m[1])
        if any(key in s for key in ('roam gate=', 'walking=', 'stock card thread=',
                                    'phone catalog ', 'ability mask=', 'message slots=')):
            records.append((time,s.split('[Assassin] ')[-1].strip()))
        if m:=re.search(r'phone=(\d) gps=(\d) xy=\(([^)]+)\)',s):
            if m[1]!=phone and m[1]=='1':
                recent.clear()
            if phone!=m[1] or gps!=m[2] or m[2]=='1':
                records.append((time,'phone',m[1],'gps',m[2],m[3]))
            phone,gps=m[1],m[2]
        if 'trace lost=' in s:
            for kind,value in re.findall(r' ([MTGRHALC])([0-9A-F]{8})\b',s):
                if kind in 'RC':
                    calls+=1
                    records.append((time,'route' if kind=='R' else 'clear',*recent))
                    recent.clear()
                elif kind!='H':
                    recent.append(kind+value)
        if 'waypoint request' in s:
            records.append((time,s.split('[Assassin] ')[-1].strip()))
    return len(ready),calls,records

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('log',type=Path)
    opts=p.parse_args()
    lines=opts.log.read_text(encoding='utf8',errors='replace').splitlines()
    ready,calls,records=analyze(lines)
    print('watchers',ready,'direct route/clear callbacks',calls)
    for event in records:
        print(*event)
    for event in matches(lines):
        print(*event)
