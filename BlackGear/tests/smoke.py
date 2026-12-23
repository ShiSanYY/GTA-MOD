"""Run inside a fresh Python process with a local test double, never the installed ViceHook."""
from pathlib import Path
import ctypes as c
from _ctypes import FreeLibrary
root = Path(__file__).resolve().parents[1]
host = c.WinDLL(str(root/'build/mock/ViceHook.dll'))
plugin = c.WinDLL(str(root/'dist/mods/BlackGear.asi'))
assert host.verify(1)==3
FreeLibrary(plugin._handle)
assert host.verify(0)==7
print("PASS: Windows loader, script registration, reload callback and detach")
