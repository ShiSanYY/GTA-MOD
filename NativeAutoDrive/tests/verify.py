"""Offline compatibility checks for the compiled plugin and the user's installed game."""
from pathlib import Path
import pefile, sys, re, struct
root=Path(sys.argv[1])
bridge=root/'vise_core.dll'
host=pefile.PE(str((root if bridge.is_file() else root/'mods')/'ViceHook.dll'))
game=pefile.PE(str(root/'cache/images/larp-image-b99f876b74d4a77f.dll'),fast_load=True)
dll=pefile.PE('build/NativeAutoDrive.dll')
assert dll.FILE_HEADER.Machine==host.FILE_HEADER.Machine==game.FILE_HEADER.Machine==0x8664
assert game.FILE_HEADER.TimeDateStamp==1794606036
assert game.OPTIONAL_HEADER.SizeOfImage>=0xAB56E40
exports={s.name for s in host.DIRECTORY_ENTRY_EXPORT.symbols}
imports={i.name for m in dll.DIRECTORY_ENTRY_IMPORT if m.dll.lower()==b'vicehook.dll' for i in m.imports}
if bridge.is_file():
    entrypoints={s.name for s in dll.DIRECTORY_ENTRY_EXPORT.symbols}
    assert {b'vise_plugin_init',b'vise_plugin_shutdown'} <= entrypoints
assert len(imports)==19 and imports<=exports, imports-exports
assert {b'createTextureFromPixels',b'releaseTexture',b'drawImage',b'getTextWidth'} <= imports
src=Path('src/layout.hpp').read_text()
offsets=dict(re.findall(r'(\w+)=(0x[0-9A-F]+)',src))
checks=re.findall(r'\{(\w+), \{([^}]+)\}\}',src)
assert len(checks)==15
for name,values in checks:
    addr=int(offsets.get(name,name),16)
    expected=bytes(int(x,16) for x in values.split(','))
    assert len(expected)==14 and game.get_data(addr,len(expected))==expected, name
for name,handler in [('canDrive',0x44fcc90),('active',0x4503260),('visible',0x3cd48c0),('cinematic',0x3cd3d20)]:
    assert struct.pack('<Q',int(offsets[name],16)) in game.get_data(handler,80), name
for addr in (0x4a11af7,0x4515985,0x451be26):
    assert addr+7+struct.unpack('<i',game.get_data(addr+3,4))[0]==int(offsets['localPlayer'],16)
def target(p):
    assert game.get_data(p,1)==b'\xe8'
    return p+5+struct.unpack('<i',game.get_data(p+1,4))[0]
assert target(0x49f94c7)==0x4eb3750
assert target(0x49f95a9)==target(0x49f9ba2)==0x49fa000
assert target(0x49f95ca)==target(0x49f967a)==0x49fa120
assert target(0x49fa004)==0x49f9f10
assert game.get_data(0x4510eae,4)==bytes.fromhex('80 48 05 04')
assert game.get_data(0x451b85e,4)==bytes.fromhex('80 60 05 fb')
assert game.get_data(0x49fe656,5)==bytes.fromhex('ba 38 57 a8 29')
assert game.get_data(0x49fe781,5)==bytes.fromhex('ba cd 24 88 5a')
assert game.get_data(0x381f50a,6)==bytes.fromhex('8a 88 d5 02 00 00')
assert game.get_data(0x4a119ea,4)==bytes.fromhex('40 80 ff 02')
print('PASS: x64 build, 19 ViceHook imports, 15 signatures, 4 queries, player, request, native prompts, gear')
