import pefile,sys,capstone as cs,os,struct
img=os.environ.get("LMB_IMAGE",r"E:\GTA\VODKA\cache\images\larp-image-b99f876b74d4a77f.dll")
pe=pefile.PE(img,fast_load=True)
md=cs.Cs(cs.CS_ARCH_X86,cs.CS_MODE_64);md.detail=True
def dump(rva,l):
 for i in md.disasm(pe.get_data(rva,l),rva):
  refs=[hex(i.address+i.size+a.mem.disp) for a in i.operands if a.type==cs.x86.X86_OP_MEM and a.mem.base==cs.x86.X86_REG_RIP]
  print(f'{i.address:08x} {i.mnemonic:<8} {i.op_str} {" ".join(refs)}')
  if i.mnemonic=='int3': break
if __name__=='__main__':
 for s in sys.argv[1:]:
  a,_,b=s.partition(':'); dump(int(a,16),int(b or '70',16))
