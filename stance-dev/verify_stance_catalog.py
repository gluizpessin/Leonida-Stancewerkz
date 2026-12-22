from pathlib import Path
import re,struct,random,collections
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
s=Path(__file__).with_name('CamberPresets.h').read_text();rows=re.findall(r'\{0x([0-9A-F]+),0x([0-9A-F]+),0x([0-9A-F]+),0x([0-9A-F]+),0x([0-9A-F]+),0x([0-9A-F]+),(-?[0-9.]+)f,',s);assert len(rows)==449;assert all(len(set(r[i] for r in rows))==449 for i in range(5));assert rows[22][2]=='AAAEBE48';print('449 distinct raw, SKU and text records across 17 groups')
keys=sorted((int(r[2],16),i) for i,r in enumerate(rows));keymap=dict(keys);md=Cs(CS_ARCH_X86,CS_MODE_64)
for valid in [True,False]:
 c=bytearray();misses=[]
 def patch(at,dst):c[at:at+4]=struct.pack('<i',dst-at-4)
 def emit(lo,hi):
  if lo==hi:c.append(0xe9);misses.append(len(c));c.extend(bytes(4));return
  mid=(lo+hi)//2;k,i=keys[mid];c.extend(b'\x81\xfa'+struct.pack('<I',k)+b'\x75');c.extend(b'\x06\xb8\x01\x00\x00\x00\xc3' if valid else b'\x0b\x48\xb8'+struct.pack('<Q',0x10000+i)+b'\xc3');c.extend(b'\x0f\x82');at=len(c);c.extend(bytes(4));emit(mid+1,hi);patch(at,len(c));emit(lo,mid)
 emit(0,len(keys));orig=len(c)
 for m in misses:patch(m,orig)
 c.append(0x90);ins={i.address:i for i in md.disasm(c,0)};assert orig in ins;assert all(int(i.op_str,16) in ins for i in ins.values() if i.mnemonic in ['jne','jb','jmp'])
 def process(k):
  pc=0;cmp=0;ret=None;count=0
  while pc!=orig:
   x=ins[pc];pc+=x.size
   if x.mnemonic=='cmp':cmp=k-(int(x.op_str.split(', ')[1],16)&0xffffffff);count+=1
   elif x.mnemonic=='jne' and cmp!=0:pc=int(x.op_str,16)
   elif x.mnemonic=='jb' and cmp<0:pc=int(x.op_str,16)
   elif x.mnemonic=='jmp':pc=int(x.op_str,16)
   elif x.mnemonic in ['mov','movabs']:ret=int(x.op_str.split(', ')[1],16)
   elif x.mnemonic=='ret':return ret,count
  return None,count
 for k,i in keys:
  ret,n=process(k);assert ret==(1 if valid else 0x10000+i) and n<=10,(k,i,ret,n)
 random.seed(42)
 for _ in range(10000):
  k=random.randrange(2**32)
  if k in keymap:continue
  ret,n=process(k);assert ret is None and n<=10
 print('valid' if valid else 'flags',len(c),'bytes; all 449 exact hits and 10,000 random misses verified')
