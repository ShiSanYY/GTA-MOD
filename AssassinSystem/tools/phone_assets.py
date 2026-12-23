"""Create local OpenRage import inputs. Original game files never belong in dist."""
import argparse
import json
import math
from pathlib import Path
import re
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
VERSION, SLOTS = 4150, 5280
TRIAL = 14150
HEROES = ['hash_072B3FF4','hash_D058819F']
NAMES = {3352:'海滩排球场',5223:'海滩派对区',1606:'灯塔环岛公园',3129:'斗牛士公园',
         630:'特奎斯塔公园',524:'新码头广场',2961:'协同广场'}
MESSAGES = 'hash_CC1E1C91'

def require(condition, reason):
    if not condition:
        raise ValueError(reason)

def key(name):
    h=0
    for byte in ('assassinsystem_'+name).encode('ascii'):
        h=((h+byte)*1025)&0xffffffff
        h^=h>>6
    h=(h*9)&0xffffffff
    h^=h>>11
    return 'hash_%08X'%((h*32769)&0xffffffff)

def pairs(node):
    keys=[e.text for e in node[::2]]
    require(len(node)==2*len(set(keys)) and all(e.tag==('Key','Value')[i%2] for i,e in enumerate(node)),node.tag)
    return dict(zip(keys,node[1::2]))

def signature(e):
    # XML spelling, whitespace and float formatting can change on export.
    attrs=tuple(sorted((k,float(v) if k in ('x','y','z') else v) for k,v in e.attrib.items()))
    return e.tag,attrs,(e.text or '').strip(),tuple(signature(child) for child in e)

def insert(node,k,v):
    item=ET.Element('Key')
    item.text=k
    # Original message and participant maps have their own bucket order.
    pos=len(node)
    if node.tag not in (MESSAGES,'participants'):
        pos=next((i for i in range(0,len(node),2) if node[i].text>k),pos)
    node[pos:pos]=[item,v]

def anchors():
    src=(ROOT/'src/system.hpp').read_text(encoding='utf8')
    sites=[(int(i),float(x),float(y)) for i,x,y in re.findall(
        r'{(\d+),{([0-9.-]+)f,([0-9.-]+)f,0,0}',src)]
    require([i for i,_,_ in sites]==list(NAMES),'site order changed')
    return sites

def trial(base,lang):
    texts=ET.parse(base/'cellphone_texts.xml').getroot()
    contacts=ET.parse(base/'cellphone_contacts.xml').getroot()
    labels=json.loads((lang/'global.json').read_text(encoding='utf8'))
    require(texts.find('version').get('value')==str(VERSION) and
            texts.find('saveDataSize').get('value')==str(SLOTS),'unexpected phone version')
    tables={n.tag:pairs(n) for n in texts[2:]}
    threads=tables['threads']
    require(len(threads)==193 and len(tables[MESSAGES])==7498,'unexpected source counts')
    end=0
    for offset,size in sorted((int(v.find('hash_D9191A23').get('value')),
                               int(v.find('hash_6F3C0B0A').get('value'))) for v in threads.values()):
        require(offset==end,'noncontiguous save layout')
        end+=size
    require(end==SLOTS and len(threads)+1<=200,'thread capacity')
    observed=tables[MESSAGES]['hash_4B880E9B']
    tid=observed.findtext('threadHash')
    require(tid=='hash_D5DC2E21' and [i.text for i in tables['participants'][tid]]==
            [observed.findtext('sender'),*HEROES],'unexpected observed thread')
    require(tables[MESSAGES]['hash_53BE7CDA'].findtext('options')=='0x4000001','coordinate format')
    occupied={e.text for root in (texts,contacts) for e in root.iter() if e.text and e.text.startswith('hash_')}
    occupied.update(k.replace('0x','hash_') for k in labels)
    def reserve(name,label=None):
        k=key(name)
        require(k not in occupied,'key collision '+k)
        occupied.add(k)
        if label:
            labels[k.replace('hash_','0x')]=label
        return k
    sender=reserve('anonymous')
    sender_label=reserve('anonymous_label','无名')
    thread=reserve('group')
    title=reserve('group_label','无名、杰森、露西娅')
    v=ET.fromstring('<Value><icon value="0"/><nameLabel/><hash_5C985CB8/><hash_124303E4/>'
                    '<hash_5D2015D6/><hash_F044492E value="0"/><options>0x0</options></Value>')
    v.find('nameLabel').text=sender_label
    insert(contacts.find('contacts'),sender,v)
    v=ET.fromstring('<Value><iconDictionary value="0"/><hash/><nameLabel/><iconResource/>'
                    '<options>0x0</options><hash_D9191A23/><hash_6F3C0B0A/></Value>')
    v.find('hash').text=thread
    v.find('nameLabel').text=title
    v.find('hash_D9191A23').set('value',str(SLOTS))
    count=len(NAMES)*2
    v.find('hash_6F3C0B0A').set('value',str(count))
    insert(texts.find('threads'),thread,v)
    members=ET.Element('Value')
    for person in [sender,*HEROES]:
        ET.SubElement(members,'Item').text=person
    insert(texts.find('participants'),thread,members)
    for site,x,y in anchors():
        place=reserve(f'place_{site}',NAMES[site])
        for n,body in [(1,'一个目标。'),(2,'两个目标。')]:
            mk=reserve(f'job_{site}_{n}',body)
            v=ET.fromstring('<Value><photoDictionary value="0"/><hash/><threadHash/>'
                '<hash_CDE429DD/><sender/><hash_F67A3831/><hash_7B7F2294/><hash_5FE8C960/>'
                '<photoResource/><options>0x4000001</options></Value>')
            for field,value in [('hash',mk),('threadHash',thread),('hash_CDE429DD',mk),('sender',sender)]:
                v.find(field).text=value
            insert(texts.find(MESSAGES),mk,v)
            label=ET.Element('Value')
            ET.SubElement(label,'Item').text=place
            insert(texts.find('locationLabels'),mk,label)
            coords=ET.Element('Value')
            ET.SubElement(coords,'Item',x=str(x),y=str(y),z='0.0')
            insert(texts.find('locationCoordinates'),mk,coords)
    texts.find('version').set('value',str(TRIAL))
    texts.find('saveDataSize').set('value',str(SLOTS+count))
    return texts,contacts,labels

def compare(expected,actual):
    require(expected.tag==actual.tag and [n.tag for n in expected]==[n.tag for n in actual],'schema')
    for a,b in zip(expected,actual):
        if a.tag in ('version','saveDataSize'):
            require(a.attrib==b.attrib,a.tag)
            continue
        before,after=pairs(a),pairs(b)
        require(before.keys()==after.keys(),a.tag+' keys')
        for k,v in before.items():
            if a.tag=='locationCoordinates':
                require(len(v)==len(after[k]) and all(
                    math.isclose(float(p.get(c)),float(q.get(c)),rel_tol=0,abs_tol=0.001)
                    for p,q in zip(v,after[k]) for c in 'xyz'),k+' position')
            else:
                require(signature(v)==signature(after[k]),a.tag+' '+k)

def main():
    p=argparse.ArgumentParser()
    p.add_argument('source',type=Path)
    p.add_argument('language',type=Path)
    p.add_argument('workspace',type=Path)
    p.add_argument('--verify',action='store_true')
    args=p.parse_args()
    require(args.workspace.resolve().is_relative_to((ROOT/'build').resolve()),'use a build subdirectory')
    texts,contacts,labels=trial(args.source,args.language)
    paths=[(args.workspace/'script_data'/f'cellphone_{name}.xml',r) for name,r in
           [('texts',texts),('contacts',contacts)]]
    gxt=args.workspace/'chinesesimp_final/global.json'
    if not args.verify:
        args.workspace.mkdir(parents=True,exist_ok=False)
        for path,r in paths:
            path.parent.mkdir(exist_ok=True)
            ET.indent(r)
            ET.ElementTree(r).write(path,encoding='utf-8',xml_declaration=True)
        gxt.parent.mkdir()
        gxt.write_text(json.dumps(labels,sort_keys=True,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    for path,root in paths:
        compare(root,ET.parse(path).getroot())
    require(json.loads(gxt.read_text(encoding='utf8'))==labels,'global labels')
    print('PASS', 'readback' if args.verify else 'input', '194 threads, 7512 messages, 5294 slots, 14 new coordinate cards, 23 zh-CN labels')

if __name__=='__main__':
    main()
