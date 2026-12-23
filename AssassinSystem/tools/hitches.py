"""Compare VODKA's logged host FPS and long frames during a visible gameplay window."""
from datetime import datetime
from pathlib import Path
import argparse
import re
import statistics as stats

def read(path):
    data=path.read_bytes()
    text=data.decode('utf-16' if data.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig',errors='replace')
    return re.sub(r'\x1b\[[0-9;]*m','',text)

def sec(t):
    return t.hour*3600+t.minute*60+t.second+t.microsecond/1e6

def delta(t,anchor):
    return (t-anchor+43200)%86400-43200

def visible_segments(state):
    gates=re.findall(r'^\[(\d\d:\d\d:\d\d\.\d+)\] \[Assassin\] roam gate=([\w-]+) inView=(\d)',state,re.M)
    start=None
    for stamp,gate,visible in gates:
        t=sec(datetime.strptime(stamp,'%H:%M:%S.%f'))
        active=visible=='1' and gate in ('ready','flow-not-requested','trial-clear')
        if start is None and active:
            start=t
            origin=stamp
        elif start is not None and not active:
            yield origin,start,delta(t,start)
            start=None
    if start is not None:
        yield origin,start,float('inf')

def report(folder,seconds,segment=1):
    spans=list(visible_segments(read(folder/'mods/ViceHook.log')))
    if not 1<=segment<=len(spans):
        print(folder.name,'visible segments available:',len(spans))
        return
    origin,start,duration=spans[segment-1]
    window=min(duration,seconds)
    fps=[]
    stalls=[]
    last=0
    for line in read(folder/'stderr.log').splitlines():
        match=re.match(r'^(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d+Z)\s+',line)
        if not match:
            continue
        t=delta(sec(datetime.fromisoformat(match[1]).astimezone()),start)
        last=max(t,last)
        if not 0<=t<window:
            continue
        if f:=re.search(r'larp_gpu::host: ([\d.]+) fps',line):
            fps.append(float(f[1]))
        if h:=re.search(r'hitch: .*?\bdt_ms=([\d.]+)',line):
            if float(h[1])>=200:
                stalls.append((t,float(h[1])))
    print(folder.name,origin,'duration',round(min(window,last),2),'sec')
    print('host FPS samples',fps,'median',stats.median(fps) if fps else 'unavailable')
    print('frames >=200 ms',len(stalls),'median ms',round(stats.median(x[1] for x in stalls),2) if stalls else '-',
          'median spacing sec',round(stats.median(y[0]-x[0] for x,y in zip(stalls,stalls[1:])),3) if len(stalls)>1 else '-')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('folders',type=Path,nargs='+')
    parser.add_argument('--seconds',type=int,default=20)
    parser.add_argument('--segment',type=int,default=1,help='1-based foreground segment after loading or returning to the game')
    args=parser.parse_args()
    if min(args.seconds,args.segment)<1:
        parser.error('seconds and segment must be positive')
    for folder in args.folders:
        report(folder,args.seconds,args.segment)
