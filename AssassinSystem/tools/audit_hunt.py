"""Summarize one encounter from ViceHook logs, without attributing player movement to AI."""
from pathlib import Path
import argparse
import re

events=('trial pursuit','trial attack','trial contact','trial armed','trial combat','trial shot','trial damage','trial fallback','encounter trial finished','mission flag invalid')

def analyze(text):
    rows=[s.partition('[Assassin] ')[2] for s in text.splitlines() if '[Assassin] ' in s]
    start=[i for i,s in enumerate(rows) if s.startswith('isolated encounter trial.')]
    if not start:
        raise ValueError('No isolated encounter trial found')
    rows=rows[start[-1]:]
    spawns=[[],[]]
    distances=[[],[]]
    failures=[[],[]]
    evidence=[]
    direct=any(s.startswith('trial pursuit ') or s.startswith('0.2.') for s in rows)
    cleared=False
    errors=[]
    for s in rows:
        if s.startswith('mission flag='):
            cleared=s=='mission flag=0'
        if s.startswith(events+('trial profile','trial ai','mission flag','trial pair','trial motion','trial rejected','trial weapon','trial progress','trial mesh','trial guide','trial poll=','silencer unconfirmed','getFlowState')):
            evidence.append(s)
        if hit:=re.match(r'trial (?:attack|contact) actor=[12] area=city distance=([\d.]+)',s):
            if float(hit[1])>10:
                errors.append(s)
        if motion:=re.match(r'trial motion area=city walking=\d+ running=\d+ combat=(\d+) engaged=(\d+)',s):
            if int(motion[1])&~int(motion[2]):
                errors.append(s)
        if s.startswith(('mission flag invalid','getFlowState')) or (not direct and re.match(r'trial shot actor=[12] suppressed=0',s)):
            errors.append(s)
        match=re.search(r'^trial actor=([12]) offscreen=(\d) distance=([0-9.]+) weapon=(\w+)',s)
        if match:
            i=int(match[1])-1
            d=float(match[3])
            # The game compares squared distances before rounding to one decimal.
            if direct and match[4] not in ('suppressed','pistol'):
                errors.append(s)
            if not cleared or match[2]!='1' or not 300<=d<=500:
                errors.append(s)
            spawns[i].append((d,match[4]))
        match=re.search(r'^trial poll=\d+ alive=(\d+) distances=(-?\d+),(-?\d+).* stage=([^,]+),(.+)$',s)
        if match:
            for i in range(2):
                if int(match[1])&(1<<i):
                    value=int(match[i+2])
                    if value>=0:
                        distances[i].append(value)
                    elif match[4+i]!='idle':
                        failures[i].append(match[4+i])
    return spawns,distances,failures,evidence,errors

def motion_samples(evidence):
    # A player's travel can reduce the gap even when the ped never moved.
    actors=[[],[]]
    for row in evidence:
        match=re.fullmatch(r'trial progress actor=([12]) mode=(\w+) moved=([\d.]+) collision=([01]) route=(-?\d+)',row)
        if match:
            actors[int(match[1])-1].append((match[2],float(match[3]),int(match[4]),int(match[5])))
    return actors

def guide_lines(evidence):
    for i in (1,2):
        rows=[dict(re.findall(r'(\w+)=(\S+)',s)) for s in evidence if s.startswith(f'trial guide actor={i} ')]
        if not rows:
            continue
        stopped=[r for r in rows if r.get('event') in ('pavement-stalled','offset-stalled','follow-failed','follow-ended')]
        flags=[k for k in ('frozen','waiting','fleeing','ragdoll','scenario','water','fighting')
               if any(r.get(k)=='1' for r in stopped)]
        if any(r.get('onFoot')=='0' for r in stopped):
            flags.append('off-foot')
        if any(r.get('combat21') in ('0','1') for r in stopped):
            flags.append('combat-task')
        failed=[r for r in stopped if r['event']=='follow-failed']
        yield (f'actor {i} guide_samples={len(rows)} refreshes={sum(r.get("event")=="pavement-refresh" for r in rows)} '
               f'follow_failed={len(failed)} requested_player={sum(r.get("requested")=="player" for r in failed)} '
               f'preexisting={sum(r.get("requested")=="none" for r in failed)} '
               f'offset_stalled={sum(r["event"]=="offset-stalled" for r in stopped)} '
               f'flags_at_transition={",".join(flags) or "none-observed"}')
        if stopped:
            last=stopped[-1]
            yield f'actor {i} last transition ' + ' '.join(f'{k}={last[k]}' for k in
                ('event','requested','group','follow87','route','speed','desired','drift','xyz') if k in last)

def summary_lines(result):
    spawns,distances,_,evidence,errors=result
    moves=motion_samples(evidence)
    motion=[int(m[1]) for row in evidence if (m:=re.search(r'\bcombat=(\d+) engaged=',row))]
    for i in range(2):
        current=longest=0
        for _,step,_,_ in moves[i]:
            current=current+1 if step<1 else 0
            longest=max(current,longest)
        gap=distances[i]
        combat=sum(bool(mask&(1<<i)) for mask in motion)
        moved=f'{sum(step for _,step,_,_ in moves[i]):.2f}' if moves[i] else 'unknown'
        yield (f'actor {i+1} spawns={len(spawns[i])} latest={spawns[i][-1:]} '
               f'gap_min_last_m={(min(gap),gap[-1]) if gap else "unknown"} '
               f'sampled_motion_m={moved} intervals={len(moves[i])} '
               f'longest_run_under_1m={longest if moves[i] else "unknown"} combat_samples={combat}/{len(motion)}')
    for i in (1,2):
        samples=[m.groups() for row in evidence if (m:=re.fullmatch(rf'trial mesh actor={i} extended=([01]) loaded=([01])',row))]
        for flag,kind in [('0','normal'),('1','extended')]:
            coverage=[int(ready) for wide,ready in samples if wide==flag]
            if coverage:
                yield f'actor {i} mesh={kind} area_loaded={sum(coverage)}/{len(coverage)}'
    if not all(spawns):
        last=next((row for row in reversed(evidence) if row.startswith('trial poll=')),None)
        if last:
            yield 'last '+last
        for i,stages in enumerate(result[2],1):
            if stages:
                yield f'actor {i} pending_stage_samples=' + ','.join(f'{key}:{stages.count(key)}' for key in sorted(set(stages)))
    for i in (1,2):
        profiles=[dict(re.findall(r'(\w+)=(\S+)',s)) for s in evidence if s.startswith(f'trial profile actor={i} ')]
        if profiles:
            expected=dict(movement='2',fight='1',alwaysFlee='0',overwhelmed='0',noFlee='1',pursue='1')
            matched=sum(all(row.get(k)==v for k,v in expected.items()) for row in profiles)
            yield (f'actor {i} profile_matched={matched}/{len(profiles)} '
                   f'aware={sum(r.get("aware")=="1" for r in profiles)} sees={sum(r.get("sees")=="1" for r in profiles)} '
                   f'last={profiles[-1]}')
        data=[dict(re.findall(r'(\w+)=(\S+)',s)) for s in evidence if s.startswith(f'trial ai actor={i} ')]
        if not data:continue
        flags=[k for k in ('frozen','waiting','fleeing','ragdoll','scenario','water') if any(r.get(k)=='1' for r in data)]
        yield (f'actor {i} AI samples={len(data)} player_target={sum(r.get("target")=="player" for r in data)} '
               f'driving={sum(r.get("mode")=="chase" for r in data)} '
               f'flags={",".join(flags) or "none-observed"} last={data[-1]}')
    yield from guide_lines(evidence)
    yield from (s for s in evidence if s.startswith(events))
    if errors:
        yield f'guard_errors={len(errors)}'

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('run',type=Path)
    parser.add_argument('--summary',action='store_true')
    args=parser.parse_args()
    result=analyze((args.run/'mods/ViceHook.log').read_text(encoding='utf-8-sig',errors='replace'))
    spawns,distances,failures,evidence,errors=result
    if args.summary:
        print(*summary_lines(result),sep='\n')
        raise SystemExit(1 if errors else 0 if all(spawns) else 2)
    print(*(s for s in evidence if not s.startswith(('trial progress','trial poll='))),sep='\n')
    movement=motion_samples(evidence)
    for i in range(2):
        print('actor',i+1,'spawns',len(spawns[i]),'last 3',spawns[i][-3:],
              'distance samples (m)',distances[i][-12:],'failure samples',failures[i][-8:])
        if rows:=movement[i]:
            print('actor',i+1,'samples',len(rows),'intervals >=1m',sum(m>=1 for _,m,_,_ in rows),
                  'collision ready',sum(c for _,_,c,_ in rows),'latest (mode, moved m, collision, route)',rows[-6:])
    if errors:
        raise SystemExit('Check encounter guard: '+str(errors[:4]))
    if not all(spawns):
        raise SystemExit('Pair not yet confirmed')
