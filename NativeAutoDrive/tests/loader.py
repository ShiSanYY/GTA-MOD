"""Load the actual Windows plugin with an isolated ABI stub. Never loads a game."""
import ctypes
from _ctypes import FreeLibrary
from pathlib import Path
root=Path(__file__).resolve().parents[1]
host=ctypes.WinDLL(str(root/'build/mock/ViceHook.dll'))
plugin=ctypes.WinDLL(str(root/'build/NativeAutoDrive.dll'))
assert host.verify(1)==3
FreeLibrary(plugin._handle)
assert host.verify(0)==7
print('PASS: Windows x64 load, plugin registration, cleanup and detach')
