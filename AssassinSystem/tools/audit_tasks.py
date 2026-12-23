"""Check the selected native task patterns against this installation's script export."""
import argparse
from pathlib import Path
import re

def check_traits(exe):
    # Named enum records in the local build. No fixed address or runtime patch.
    import mmap, struct
    def name_id(name):
        h=0
        for ch in name.encode('ascii'):
            h=((h+ch)*1025)&0xffffffff
            h^=h>>6
        h=(h*9)&0xffffffff
        return ((h^(h>>11))*32769)&0xffffffff
    traits=dict(AlwaysFight=7,AlwaysFlee=8,CanBeOverwhelmed=15,CanChaseTargetOnFoot=17,
                DisableFleeFromCombat=43,DoDrivebys=61,FleeWhilstInVehicle=65,
                UseVehicle=115,UseVehicleAttack=116,CM_WillAdvance=2,TLR_NeverLoseTarget=1)
    with exe.open('rb') as f, mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as data:
        for name,value in traits.items():
            assert data.find(struct.pack('<II',name_id(name),value))>=0,name
    print('PASS 11 local enum names and values for pursuit, flight, movement and vehicles')

def verify(folder):
    def read(program):
        return (folder/(program+'.cs')).read_text(encoding='utf-8-sig')
    actors=(Path(__file__).resolve().parents[1]/'src/actors.hpp').read_text(encoding='utf8')
    for program,patterns in {
        'airportheistrecruit':['SET_PED_COMBAT_ATTRIBUTES(local_0, '+key+')' for key in ('7, 1','43, 1','8, 0','65, 0')],
        '0x8035BC3A':['SET_PED_COMBAT_ATTRIBUTES(local_0, 15, 0)'],
        '0x14407421':['SET_PED_COMBAT_MOVEMENT(p1, p2, 2)','SET_PED_TARGET_LOSS_RESPONSE(local_0.f_8, 1)'],
        'airportheistarmouredtruck':['SET_PED_COMBAT_ATTRIBUTES(local_6, 115, 1)'],
        '0x6CC339F8':['SET_PED_COMBAT_ATTRIBUTES((Cells2)p0.f_42C, '+key+', 1)' for key in ('61','116')],
        'compoundcriminalnarcoboatrunner':['_ARE_PED_AWARE_OF_ENTITY('],
        'coastguardraid':['CAN_PED_IN_COMBAT_SEE_TARGET(']
    }.items():
        script=read(program)
        for original in patterns:
            assert original in script,(program,original)
    print('PASS native advance, target retention, flight and in-vehicle attack examples')
    squad=read('vehiclehitsquad')
    for original,ours in [
        ('PED.REGISTER_TARGET(local_55, PLAYER.PLAYER_PED_ID(), 1);','REGISTER_TARGET(e,f.ped,1);'),
        ('TASK.TASK_VEHICLE_CHASE(local_55, PLAYER.PLAYER_PED_ID(), 14459);','TASK_VEHICLE_CHASE(e,f.ped,14459);'),
        ('TASK.TASK_COMBAT_PED(local_55, PLAYER.PLAYER_PED_ID(), 128, 0, -1, 0xC470AF78);',
         'TASK_COMBAT_PED(e,f.ped,128,0,-1,0xC470AF78u);'),
        ('PED.SET_PED_KEEP_TASK(p1, p2, true);','SET_PED_KEEP_TASK(body.e,1);')
    ]:
        assert original in squad and ours in actors,original
    setup=squad.split('void func_0064FC(',1)[1].split('Cells2 local_2 =',1)[0]
    assert 'this.func_0064FC(local_0);' in squad
    for original,ours in [
        ('_SET_PED_COMBAT_STYLE(p1, p2, 0x24D06846, 2, -1.0f)', 'SET_PED_COMBAT_STYLE(e,0x24D06846u,2,-1.f)'),
        ('SET_PED_COMBAT_RANGE(p1, p2, 0)', 'SET_PED_COMBAT_RANGE(e,0)'),
        ('SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p1, p2, true)', 'SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e,1)'),
        *((f'SET_PED_COMBAT_ATTRIBUTES(p1, p2, {k}, true)',f'SET_PED_COMBAT_ATTRIBUTES(e,{k},1)') for k in (17,16,28)),
        *((f'SET_COMBAT_FLOAT(p1, p2, {k}, {v}.0f)',f'SET_COMBAT_FLOAT(e,{k},{v}.f)') for k,v in ((11,12),(40,12),(61,3),(62,1)))
    ]:
        assert original in setup and ours in actors,original
    assert 'IS_NAVMESH_LOADED_IN_AREA(' in read('gamemodes.story000')
    assert re.search(r'ADD_NAVMESH_REQUIRED_REGION\(.*150\.0f\)',read('coastguardcargoship'))
    assert 'HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(PLAYER.PLAYER_PED_ID(), local_0, 1, 1)' in read('gamemodes.story000')
    print('PASS squad initialization, navigation streaming and damage query in local scripts')
    for program,task,num in [('0x0417C7F5','COMBAT_PED',21),('leaflinkscountryclub','VEHICLE_CHASE',203)]:
        pattern=(rf'GET_SCRIPT_TASK_STATUS\([^;]+, {num}, 0\);\s*'
                 r'if \((\w+) == 0 \|\| \1 == 1\).{0,400}?TASK\.TASK_'+task+r'\(')
        assert re.search(pattern,read(program),re.S),program
    assert 'combatTask=21,chaseTask=203' in actors and 'active(atWheel?chaseTask:combatTask)' in actors
    assert 'PED._GET_PED_TARGET_FROM_COMBAT_PED(PLAYER.PLAYER_PED_ID(), 0)' in read('0x1E17F5A3')
    for unused in ('inTown(', 'TASK_FOLLOW_', 'TASK_GO_TO_', '0x4969611C', 'SET_PED_MAX_MOVE_BLEND_RATIO',
                   'TASK_ENTER_VEHICLE','TASK_LEAVE_ANY_VEHICLE','SET_ENTITY_COORDS'):
        assert unused not in actors,unused
    print('PASS vehiclehitsquad target, combat and chase parameters, task status and combat target lookup')
    assert 'SET_CURRENT_PED_WEAPON(local_0, 0x5875B5DC, 1, 0, 0, 0, 4)' in read('billionairefun')
    assert 'ADD_NAVMESH_REQUIRED_REGION' in read('clubheli')
    assert 'IS_PLAYER_SWITCH_IN_PROGRESS()' in read('gamemodes.story000')
    assert 'IS_PED_SHOOTING(' in read('0x05DFEEA1')
    assert 'SET_ENTITY_LOAD_COLLISION_FLAG' in read('robbergetawaydriver')
    print('PASS K17 selection, switch, shooting, collision and navigation streaming calls')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('folder',type=Path)
    parser.add_argument('--exe',type=Path)
    args=parser.parse_args()
    verify(args.folder)
    if args.exe:check_traits(args.exe)
