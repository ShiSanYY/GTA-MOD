"""Exercise both versions of the log format without shipping the user's log."""
from pathlib import Path
import runpy

segments=runpy.run_path(str(Path(__file__).resolve().parents[1]/"tools/hitches.py"))['visible_segments']
windows=list(segments("""[23:59:55.000] [Assassin] roam gate=ready inView=0
[23:59:58.000] [Assassin] roam gate=ready inView=1
[00:00:01.000] [Assassin] roam gate=ready inView=0
[00:00:09.000] [Assassin] roam gate=flow-not-requested inView=1
[00:00:11.000] [Assassin] roam gate=camera inView=1
[00:00:13.000] [Assassin] roam gate=trial-clear inView=1
[00:00:19.000] [Assassin] roam gate=mission inView=1
[00:00:26.000] [Assassin] roam gate=trial-clear inView=1"""))
assert [item[2] for item in windows]==[3,2,6,float('inf')]
print('PASS performance windows exclude hidden and paused time across midnight, resume and observer mode')

hunt=runpy.run_path(str(Path(__file__).resolve().parents[1]/"tools/audit_hunt.py"))
analyze=hunt['analyze']
trial="""[Assassin] isolated encounter trial. Mission flag only.
[Assassin] mission flag=0
[Assassin] trial poll=1 alive=3 distances=-1,-1 silencedMask=1 missed=1 stage=ped-point,idle
[Assassin] trial actor=1 offscreen=1 distance=342.7 weapon=suppressed
[Assassin] trial actor=2 offscreen=1 distance=418.0 weapon=knife
[Assassin] trial poll=21 alive=3 distances=330,409 silencedMask=1 missed=0 stage=active,active"""
assert analyze(trial)[:3]==([[(342.7,'suppressed')],[(418.,'knife')]],[[330],[409]],[['ped-point'],[]])
assert not analyze(trial)[-1]
for before,after in [('offscreen=1','offscreen=0'),('flag=0','flag=1'),('342.7','120.6')]:
    assert analyze(trial.replace(before,after))[-1]
print('PASS hunt traces separate rejected locations, accepted spawns, range samples and mission flags')
for line,early in [('trial attack actor=1 area=city distance=10.01',True),
                   ('trial attack actor=1 area=city distance=10.00',False),
                   ('trial motion area=city walking=1 running=0 combat=3 engaged=1',True),
                   ('trial motion area=city walking=1 running=0 combat=2 engaged=2',False)]:
    assert bool(analyze(trial+'\n[Assassin] '+line)[-1])==early
print('PASS hunt traces flag city attack over 10m and combat before engagement')
assert hunt['motion_samples'](analyze(trial)[3])==[[],[]]
motion=trial+"""
[Assassin] trial progress actor=2 mode=pavement moved=0.00 collision=0 route=-1
[Assassin] trial progress actor=1 mode=follow moved=6.72 collision=1 route=2
[Assassin] trial poll=41 alive=3 distances=310,389 silencedMask=1 missed=0 stage=active,active"""
assert hunt['motion_samples'](analyze(motion)[3])==[[('follow',6.72,1,2)],[('pavement',0.,0,-1)]]
print('PASS own displacement tracked independently of a closing player gap, old traces remain unknown')
summary=list(hunt['summary_lines'](analyze(motion)))
assert 'sampled_motion_m=6.72' in summary[0] and 'gap_min_last_m=(310, 310)' in summary[0]
assert 'longest_run_under_1m=1' in summary[1]
assert 'sampled_motion_m=unknown' in next(hunt['summary_lines'](analyze(trial)))
print('PASS per-actor motion summary distinguishes stationary samples from missing records')
empty=trial.split('[Assassin] trial actor=1')[0]+"""[Assassin] trial poll=401 alive=3 distances=-1,-1 silencedMask=1 missed=177 stage=route-unreachable,route-unavailable
[Assassin] encounter trial finished. No repeat."""
empty_summary=list(hunt['summary_lines'](analyze(empty)))
assert 'missed=177' in empty_summary[2] and 'route-unreachable:1' in empty_summary[3]
assert 'route-unavailable:1' in empty_summary[4] and empty_summary[-1].startswith('encounter trial finished')
print('PASS stalled trial summary reports last rejection counter separately from sampled stages')
mesh=motion+"""
[Assassin] trial mesh actor=1 extended=0 loaded=0
[Assassin] trial mesh actor=1 extended=1 loaded=1
[Assassin] trial mesh actor=2 extended=0 loaded=1"""
assert list(hunt['summary_lines'](analyze(mesh)))[-3:]==[
    'actor 1 mesh=normal area_loaded=0/1','actor 1 mesh=extended area_loaded=1/1','actor 2 mesh=normal area_loaded=1/1']
print('PASS separate native navigation coverage samples by actor and streaming region')
contact=trial.replace('weapon=suppressed','weapon=pending_pistol')+"""
[Assassin] trial contact actor=1 area=city distance=9.80
[Assassin] trial armed actor=1 weapon=suppressed
[Assassin] trial combat actor=1
[Assassin] trial shot actor=1 suppressed=1"""
assert not analyze(contact)[-1]
assert len(analyze(contact.replace('9.80','10.01').replace('suppressed=1','suppressed=0'))[-1])==2
assert list(hunt['summary_lines'](analyze(contact)))[-1]=='trial shot actor=1 suppressed=1'
print('PASS contact, loadout, native combat and observed suppressed shot are separate events')
guide=motion+"""
[Assassin] trial guide actor=1 event=pavement-refresh mode=pavement requested=point drift=8.2
[Assassin] trial guide actor=1 event=follow-failed mode=follow requested=player group=none follow87=1 combat21=7 route=2 speed=0.00 desired=1.00 frozen=0 waiting=1 onFoot=1
[Assassin] trial guide actor=2 event=follow-failed mode=follow requested=none group=other follow87=0 combat21=1 route=2 frozen=1 onFoot=0"""
g=list(hunt['guide_lines'](analyze(guide)[3]))
assert 'refreshes=1 follow_failed=1 requested_player=1 preexisting=0' in g[0]
assert 'flags_at_transition=waiting' in g[0] and 'group=none' in g[1]
assert 'requested_player=0 preexisting=1' in g[2] and 'frozen,off-foot,combat-task' in g[2]
assert not list(hunt['guide_lines'](analyze(trial)[3]))
print('PASS per-actor route, assigned target and competing behavior evidence, without inferring target loss from group status')

direct=trial.replace("weapon=knife","weapon=pistol")+"""
[Assassin] trial pursuit actor=1 task=chase target=player repeat=0
[Assassin] trial pursuit actor=2 task=combat target=player repeat=0
[Assassin] trial ai actor=2 mode=combat target=player combat21=1 chase203=7 frozen=0 water=0
[Assassin] trial shot actor=2 suppressed=0"""
assert not analyze(direct)[-1] and analyze(direct.replace('weapon=pistol','weapon=knife'))[-1]
assert 'player_target=1' in ' '.join(hunt['summary_lines'](analyze(direct)))
print('PASS native pursuit log accepts ordinary pistol and rejects knife loadouts')
damage=direct.split('[Assassin] trial shot actor=2')[0]+"[Assassin] trial damage actor=2 victim=player"
observations=list(hunt['summary_lines'](analyze(damage)))
assert 'trial damage actor=2 victim=player' in observations and not any(s.startswith('trial shot actor=2') for s in observations)
print('PASS damage attributed to actor without inferring gunfire')
profile="[Assassin] trial profile actor=2 movement=2 fight=1 alwaysFlee=0 overwhelmed=0 noFlee=1 pursue=1 vehicleAttack=0 driveby=0 aware=1 sees=0"
sample=direct+'\n'+profile+'\n'+profile.replace('movement=2','movement=0')
assert 'profile_matched=1/2 aware=2 sees=0' in ' '.join(hunt['summary_lines'](analyze(sample)))
assert 'profile_matched=' not in ' '.join(hunt['summary_lines'](analyze(direct)))
print('PASS profile drift, target awareness and line of sight reported separately, unknown on older builds')
trace=runpy.run_path(str(Path(__file__).resolve().parents[1]/"tools/phone_trace.py"))
lines="""[23:59:58.011] [Assassin] phone=0 gps=0 xy=(0.0,0.0)
[23:59:58.100] [Assassin] trace lost=81 M11111111 A11111111
[23:59:59.881] [Assassin] trace lost=0 TD5DC2E21 M4B880E9B L4B880E9B
[00:00:00.135] [Assassin] phone=0 gps=1 xy=(435.6,204.2)
[00:00:00.886] [Assassin] trace lost=0 M4B880E9B L4B880E9B
[00:00:01.013] [Assassin] phone=1 gps=1 xy=(435.6,204.2)
[00:00:02.040] [Assassin] phone=0 gps=0 xy=(0.0,0.0)
[00:00:04.135] [Assassin] phone=0 gps=1 xy=(1.0,2.0)
[00:00:04.886] [Assassin] trace lost=1 M00000001 A00000001[1] L00000002[2]
[00:00:06.550] [Assassin] phone=0 gps=1 xy=(3.0,2.0)""".splitlines()
assert trace['analyze'](lines)[1]==0
assert [entry[3:] for entry in trace['matches'](lines)]==[
    ('nearby M+A/L','L4B880E9B','observed'),
    ('nearby M+A/L','A00000001[1]','partial'),
    ('nearby M+A/L','none','observed')]
print('PASS sampled GPS without a callback, midnight, delayed lists, dropped events, unrelated GPS change')
activity=[
    'roam gate=ready inView=1 screen=1 playing=1 clockRunning=1 gameplayCam=1',
    'stock card thread=1 members=3 definition=1 coords=1 labels=1 text=1. No delivery attempted.',
    'walking=1 running=0 free=1 inView=1',
    'ability mask=2',
    'ability mask=0',
    'roam gate=ready inView=0 screen=1 playing=1 clockRunning=1 gameplayCam=1']
_,calls,rows=trace['analyze'](['[12:30:01.000] [Assassin] '+s for s in activity])
assert calls==0 and [row[1] for row in rows]==activity
print('PASS distinct window, player, locomotion, native card lookup and ability observations')
