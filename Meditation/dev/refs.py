from inspect_local import *
import re
buf=pe.get_data(0x1000,0x5f3fa00)
targets=set(int(x,16) for x in sys.argv[1:])
for m in re.finditer(b'[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]...[\x01-\x0b]',buf,re.S):
 p=m.start(); target=0x1000+p+5+struct.unpack_from('<i',buf,p+1)[0]
 if target in targets:
  print(hex(target),hex(p+0x1000),buf[p-4:p+6].hex())
