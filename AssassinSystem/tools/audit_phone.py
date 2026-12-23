"""Reproduce the phone path checks from the existing local script analysis."""
import os
from pathlib import Path
import sys
base = Path("E:/GTA/ModsDev/_reference")
source = Path(sys.argv[1]) if len(sys.argv)>1 else base/"Meditation-124-local-reference/clipanalysis/shared.cs"
shared = source.read_text(encoding="utf8")
lookups = ("MISC._GET_TEXT_MESSAGE_DATA(", "_0x83680C18D6BD6BBF(", "_0xE6730FDAA0BDEE03(")
for name in (*lookups, "MISC._GET_TEXT_MESSAGE_DATA_VERSION(", "MISC._GET_TEXT_MESSAGE_SLOT_COUNT(",
             "SET_NEW_WAYPOINT_AT_COORD(", "GRAPHICS._SET_HIGHLIGHT_FOR_ENTITY("):
    print(name[:-1],shared.count(name))
start = shared.index("// func_6E57ED")
end = shared.index("// func_6E5B16",start)
body = shared[start:end]
cursor = 0
for lookup in lookups:
    cursor = body.index(lookup,cursor) + len(lookup)
assert "TextMessageSaveData" in shared and "void func_5FA883(" in shared
print("PASS shared.func_6E57ED lookup order: message -> thread candidate -> member span. No send implied.")
if len(sys.argv)>2:
    game=Path(sys.argv[2]).read_text(encoding='utf8')
    bodies={b[:6]:b for b in game.split('\nfunc_')[1:]}
    for name in ('105B3A','215DAC'):
        head=bodies[name].split('Native.HUD._SET_NEW_WAYPOINT_AT_COORD')[0]
        assert 'Native.HUD._SET_NEW_WAYPOINT_AT_COORD' in bodies[name]
        assert 'push_0' in head.splitlines()[-2] and 'args=4' in head.splitlines()[-1]
    assert 'Native.MAP.SET_WAYPOINT_OFF' in bodies['105B3A']
    assert 'func_105B3A' in bodies['215395']
    for name in ('215395','215DAC'):
        assert 'func_'+name in bodies['260205']
    assert 'Native.MISC._GET_TEXT_MESSAGE_DATA' in bodies['260205']
    assert 'args=1 returns=2  ; Native._0x3B9F6C4A576A5640' in bodies['215395']
    assert 'args=1 returns=2  ; Native._0x004F03956E95666E' in bodies['215DAC']
    print('PASS separate location and coordinate list lookups in 215395 and 215DAC')
    print('PASS gamemodes 260205 -> 215395/105B3A or 215DAC, waypoint(x,y,z,0), toggle-off path')
    if len(sys.argv)>3:
        native=Path(sys.argv[3]).read_text(encoding='utf8')
        def ordered(body,*tokens):
            cursor=0
            for token in tokens:
                cursor=body.index(token,cursor)+len(token)
        # Our card has type 1 << 26, and its bit 8 is clear. It takes the
        # normal-click branch, not the alternative action in 215DAC.
        ordered(bodies['260205'],'-> 260312','260312  push_param_1','Native.MISC._GET_TEXT_MESSAGE_DATA','func_215395')
        ordered(bodies['215395'],'push_bit bit=8','brz_short rel=8  ; -> 2153BE','2153BE  push_param_1',
                'push_i32 value=-2097152','and_i32','215432  push_bit bit=0x1A','-> 215BB1',
                '215BB1  push_param_1','Imports.program_48391B87.func_0254A9','func_00988D','push_0','ble_i32',
                'push_0','func_009881','deref_bytes size=0x10','func_0B36B3','func_105B3A')
        assert 'return _0x004F03956E95666E((int)p0.f_8);' in native.split('Cells2 func_0254A9(void* p0)',1)[1].split('}',1)[0]
        ordered(bodies['0B36B3'],'cells=2 offset=0','cells=2 offset=4','cells=2 offset=8','vector_from_xyz')
        print('PASS normal click type 0x04000001 reads the first coordinate, constructs XYZ and calls the native waypoint toggle')
        if len(sys.argv)>4:
            import xml.etree.ElementTree as ET
            import runpy
            model=runpy.run_path(str(Path(__file__).with_name('phone_assets.py')))
            def direct(xml):
                root=ET.parse(xml).getroot()
                table=lambda name:model['pairs'](root.find(name))
                locations=table('locationCoordinates')
                labels=table('locationLabels')
                messages=table(model['MESSAGES'])
                return {k:locations[k] for k,item in messages.items() if int(item.findtext('options'),0)==0x4000001
                        and k in labels and k in locations and len(locations[k]) and len(labels[k])}
            originals=direct(sys.argv[4])
            assert 'hash_53BE7CDA' in originals and len(originals)==140
            print('PASS 140 original messages with the same options and both attachments')
            if len(sys.argv)>5:
                cards=direct(sys.argv[5])
                ids={model['key'](f'job_{i}_{count}'):(x,y) for i,x,y in model['anchors']() for count in (1,2)}
                assert cards.keys()-originals.keys()==ids.keys() and originals.keys()<=cards.keys()
                for key,coords in ids.items():
                    assert len(cards[key])==1 and all(abs(float(cards[key][0].get(axis))-v)<.001 for axis,v in zip('xy',coords))
                print('PASS 14 new direct-coordinate cards map to the seven intended gameplay locations')
