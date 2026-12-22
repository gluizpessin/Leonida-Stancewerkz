from collections import Counter
import re,struct
import build_stance_camera as b
base=b.START
blob=b.patched[b.BASE+base:b.BASE+b.END]
inst={}; i=0
while i<len(blob):
 op=int.from_bytes(blob[i:i+2],'little')*0x3315&65535
 n=b.T[op]['length']
 d=bytes(((v^b.KEY[j])*0x6d)&255 for j,v in enumerate(blob[i+2:i+n]))
 inst[base+i]=(op,d,n); i+=n
assert i==len(blob)
for pc,(op,d,n) in inst.items():
 if any(o['kind']=='Disp' for o in b.T[op]['operands']):
  assert pc+2+int.from_bytes(d,'little',signed=True) in inst
def at(k):return b.off[b.labels[k]]
def run(cls,raw,slot):
 pc=at(0x778f66); stack=[]; local={}; calls=0
 for _ in range(150):
  if pc==at('original_info'):
   assert not stack
   return 'original',calls
  if pc==at('tail'):
   assert len(stack)==1
   return stack.pop(),calls
  op,d,n=inst[pc]; v=int.from_bytes(d,'little'); nxt=pc+n
  if op==0x16:assert v==12;stack.append('info')
  elif op==0x54:assert stack.pop()=='info';stack.append({4:cls,24:raw}[v])
  elif op==0x2e:stack.append(v)
  elif op==0x8b:
   assert d==bytes.fromhex('406ca8040101') and stack.pop()==raw
   stack.append(slot);calls+=1
  elif op==0x1a:local[2]=stack.pop()
  elif op==0xf:stack.append(local[2])
  elif op==0xc9:stack.append(stack.pop()==stack.pop())
  elif op in (0xa9,0xa3,0xa2,0x9c,0x9d):
   take=stack.pop()!=stack.pop() if op==0xa9 else (bool(stack.pop()) if op in (0xa3,0xa2) else True)
   if take:nxt=pc+2+int.from_bytes(d,'little',signed=True)
  else:raise AssertionError((hex(pc),hex(op)))
  pc=nxt
 raise AssertionError('loop')
counts=Counter()
for line in (b.ROOT/'stance-dev/CamberPresets.h').read_text().splitlines():
 m=re.match(r'\s*\{((?:0x[0-9A-Fa-f]+,){6})',line)
 if not m:continue
 raw,_,_,_,_,slot=[int(x,16) for x in m.group(1).rstrip(',').split(',')]
 expect=0x6512e1d6 if slot in b.rear else 0xdc369bac if slot in b.both else 'original'
 assert slot in b.front+b.rear+b.both
 assert run(0x5cd712e0,raw,slot)==(expect,1)
 assert run(0x7a5e4819,raw,slot)==('original',0)
 counts[str(expect)]+=1
assert sum(counts.values())==449
for slot in [0,0xffffffff,0x39d5e253,0x7a5e4819]:
 assert run(0x5cd712e0,0,slot)==('original',1)
print('All 449 actual presets, nonstance controls and class guard verified:',counts)
print('All patched branch targets are instruction boundaries.')
# Scan direct external call/ref/branch references, with original bytecode tiling.
ops=b.T; lens={x['op']:x['length'] for x in ops if x['length']}; targets={}
for x in ops:
 k=0
 for o in x['operands']:
  if o['kind'] in ['Disp','Code']:targets[x['op']]=(o['kind'],k,o['width'])
  k+=o['width']
i=0; refs=[]; code=b.code
while i<len(code):
 op=(code[i]|code[i+1]<<8)*0x3315&65535
 n=lens[op]
 if op in targets and not b.START<=i<b.END:
  kind,k,w=targets[op]
  d=bytes(((code[i+2+j]^b.KEY[j])*0x6d)&255 for j in range(k,k+w))
  v=int.from_bytes(d,'little',signed=kind=='Disp')
  dst=i+2+v if kind=='Disp' else v
  if b.START<=dst<b.END:refs.append((i,dst,op));assert dst==b.START
 i+=n
assert i==len(code)
print('Full original program tiled; external direct targets:',[(hex(i),hex(dst),hex(op)) for i,dst,op in refs])
