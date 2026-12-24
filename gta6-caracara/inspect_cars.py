"""Read-only VODKA save report. No connection to the game or write-back path."""
import sys, os, json, hashlib, struct, zlib
from collections import Counter
from pathlib import Path

sys.dont_write_bytecode = True
base = Path(__file__).resolve().parents[1] / 'gta6-save-edit'
sys.path.insert(0, str(base / 'save-garage-main' / 'engine'))
import garage as g
import xboxsave, standoutdata, guns

target = (0xf3a5f200, 0x1220ebb7)
recipe = standoutdata.RECIPES[target]
build = g._standout_build(*target, recipe)
packed, crc = g._stock_record_raw(build)
if (g.record_words(packed) != tuple(recipe['parts']) or g._record_model(packed) != target[0]
        or zlib.crc32(packed) != crc):
    raise ValueError('Preset round trip failed')
keyfile = (base / 'key-source.txt').read_bytes()
if hashlib.sha256(keyfile).hexdigest() != xboxsave.KEYS_SOURCE_SHA256:
    raise ValueError('Local key file mismatch')
keys = xboxsave.parse_keys(keyfile)

def hx(i):
    return format(i & 0xffffffff, '08x')

def snapshot(f):
    raw = f.read_bytes()
    header = f.with_name('1').read_bytes()
    if header != xboxsave.save_game_header(raw) or raw != f.read_bytes() or header != f.with_name('1').read_bytes():
        raise RuntimeError('Save changed or header does not match')
    return f, raw

def inspect(f, raw):
    data, meta = xboxsave.decode(raw, keys)
    info = g.read(data)
    if info['problem']:
        raise ValueError(info['problem'])
    save = g.fl.Save(data)
    view = g._view(save.text(g.SEC_INV))
    ctx = g._context(save, view)
    rows = {r['guid']: r for r in view['vehicles']}
    cars = []
    for c in info['vehicles']:
        row = rows[int(c['guid'], 16)]
        card = {k:c.get(k) for k in ('owner','tracked','storage','where','label','model','plate','key','guid','spotId')}
        card['serial'] = hx(row['cols'][g.V_SERIAL])
        card['inventory_preset'] = hx(row['cols'][g.V_PRESET])
        rec = g._record_raw(ctx['records'].get(int(c['key'], 16))) if c.get('key') else None
        card['record_crc_ok'] = rec is not None if c.get('key') else None
        if rec:
            card['record_model'] = hx(g._record_model(rec))
            card['record_spec'] = hx(struct.unpack_from('<I', rec, 16)[0])
            words = g.record_words(rec)
            card['component_count'] = len(words) if words is not None else None
            if card['record_model'] == hx(target[0]) and words is not None:
                card['ordered_match'] = tuple(words) == tuple(recipe['parts'])
                card['missing_from_reference'] = list(map(hx,(Counter(recipe['parts'])-Counter(words)).elements()))
                card['extra_to_reference'] = list(map(hx,(Counter(words)-Counter(recipe['parts'])).elements()))
        cars.append(card)
    tests = {}
    personal = [c for c in cars if c['owner']=='jason' and c['tracked'] and c['storage']=='personal']
    def probe(label, op, where):
        # garage.apply operates only on the decoded bytes. Discard its output.
        try:
            g.apply(data, {'experimental':True, op:[dict(model=hx(target[0]),standout=hx(target[1]),**where)]})
            tests[label] = 'accepted in memory only'
        except g.fl.FeatureError as exc:
            tests[label] = [str(exc), getattr(exc,'detail',None)]
    if len(personal)==1 and personal[0]['model']=='cb84df29' and personal[0]['key']:
        probe('replace_ganado','replace',{'key':personal[0]['key']})
    for spot in info['spots']:
        if spot['ambient'] and spot['free']:
            probe('add_to_'+spot['id'],'add',{'spot':spot['id']})
    return dict(slot=meta.slot, version=f.parent.name, title=meta.title,
                sha256=hashlib.sha256(raw).hexdigest(), active=guns._active_character(data),
                free_standard_spots=info['freeSpots'], spots=info['spots'], cars=cars, dry_run=tests)

def latest(auto):
    import time
    config = Path(os.environ['APPDATA']) / 'app.skuza.vodka' / 'launcher-config.json'
    data = Path(json.loads(config.read_text(encoding='utf-8-sig'))['paths']['dataDir'])
    roots = [p for p in data.glob('*/saves') if p.is_dir()]
    if len(roots) != 1:
        raise RuntimeError('Pass explicit save files when there is no single profile')
    root = roots[0]
    for attempt in range(4):
        try:
            sources = [p for p in root.rglob('0') if p.parent.parent.name.startswith('SARC')
                       and p.parent.parent.name.startswith('SARC0015~')==auto]
            if not sources:
                raise FileNotFoundError('No matching SARC save')
            return snapshot(max(sources,key=lambda f:f.stat().st_mtime_ns))
        except (OSError, RuntimeError):
            if attempt == 3:
                raise
            time.sleep(.25)

samples = [snapshot(Path(x)) for x in sys.argv[1:]] if len(sys.argv)>1 else [latest(False),latest(True)]
report = dict(reference=dict(name=build['name'],model=hx(target[0]),preset=hx(target[1]),spec=hx(build['spec']),
              source=build['source'],component_count=build['words'],record_bytes=len(packed),
              recognized_upgrades=build['upgrades'],child_rows=len(build['children']),
              size6_trunk=any(item==g.TRUNK_ITEM[6] and slot==g.S_TRUNK for item,slot,_ in build['children']),
              offline_round_trip=True), saves=[inspect(*sample) for sample in samples])
print(json.dumps(report,indent=2,ensure_ascii=False))
