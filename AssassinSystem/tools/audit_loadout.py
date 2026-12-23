"""Check the original weapon loadout against local OpenRage exports, without launching."""
from pathlib import Path
import argparse
import json
import re
import xml.etree.ElementTree as ET

def joaat(s):
    n=0
    for byte in s.lower().encode('ascii'):
        n=((n+byte)*1025)&0xffffffff
        n^=n>>6
    n=(n*9)&0xffffffff
    return ((n^(n>>11))*32769)&0xffffffff

def metadata(path):
    # Some unrelated field names from OpenRage's name dictionary contain literal '@'.
    data=path.read_text(encoding='utf8')
    return ET.fromstring(re.sub(r'<(/?)[^<>\s]+@[^<>\s]+',r'<\1UnrelatedField',data))

def main():
    p=argparse.ArgumentParser()
    for field in ('loadouts','weapon','catalog','language','script'):
        p.add_argument(field,type=Path)
    a=p.parse_args()
    name='LO_AIR_FINAL_JASON_PISTOL_SUPPRESSED'
    assert joaat(name)==0xC9EF4BC7 and joaat('LoadOut')==0x066532DD
    item,=ET.parse(a.loadouts).findall(f"./LoadOuts/Item[Name='{name}']/Items/Item")
    assert item.get('type')=='CLoadOutWeapon' and item.findtext('Flags')=='EquipThisWeapon'
    assert item.find('Ammo').get('value')=='34'
    preset='hash_%08X'%joaat(item.findtext('WeaponPreset'))
    weapon=metadata(a.weapon)
    definition,=weapon.findall(f".//Item[@type='CWeaponPresetData'][Name='{preset}']")
    assert definition.findtext('Spec')=='hash_5875B5DC'
    spec,=weapon.findall(".//Item[@type='CWeaponSpecData'][Name='hash_5875B5DC']")
    part='hash_A789560F'
    assert part in [i.text for i in definition.find('hash_8BE4F909')]
    assert part in [i.text for i in spec.find('UsableMods')]
    records=metadata(a.catalog).find('hash_50B297C8')
    entry,=[v for v in records if v.findtext('hash_E9806307')==part]
    labels=json.loads(a.language.read_text(encoding='utf8'))
    assert any('消音器' in labels.get(v.text.replace('hash_','0x'),'')
               for v in entry.findall('.//hash_33429E55/Item') if v.text)
    listing=a.script.read_text(encoding='utf8')
    assert re.search(r'push_i32 value=638908002\s+\w+  push_i32 value=107295453\s+\w+  '
                     r'call_native .*args=4 returns=0  ; Native.WEAPON._GIVE_WEAPON_COLLECTION_TO_PED',listing)
    assert joaat('lo_clb_deal_dre_no_equip')==638908002
    print('PASS loadout C9EF4BC7 ->',preset,'-> K17 5875B5DC + A789560F, equip, 34 rounds, native call shape')

if __name__=='__main__':
    main()
