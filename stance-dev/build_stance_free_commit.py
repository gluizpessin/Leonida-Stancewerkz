from pathlib import Path
import hashlib,struct,json,zipfile
import build_stance_camera as b
# Keep the exact user-validated camera routine and modify only the native buy function.
ROOT=b.ROOT; RAW=b.patched; START,END=0x93a67e,0x93acd8; BASE=b.BASE; T=b.T
assert hashlib.sha256(b.code[START:END]).hexdigest()=='2280731469a66a81205f680260fba58a198920ad5076a72999a603207dc8599d'
orig={};i=START
while i<END:
 op,d,n=b.dec(i);orig[i]=(op,d,n);i+=n
assert i==END
branches={i+2+int.from_bytes(d,'little',signed=True) for i,(op,d,n) in orig.items() if any(o['kind']=='Disp' for o in T[op]['operands'])}
assert branches<=orig.keys()
items=[];labels={};optimized=0
U=b.U
def mark(k):assert k not in labels;labels[k]=len(items)
def emit(op,d=b'',target=None):items.append([op,d,target])
def j(op,t):emit(op,b'\0'*(T[op]['length']-2),t)
def load(n):emit(0xd+n if n<=6 else 0xc,b'' if n<=6 else bytes([n]))
def store(n):emit(0x18+n if n<=6 else 0x17,b'' if n<=6 else bytes([n]))
def copy_at(i):
 op,d,n=orig[i]
 if any(o['kind']=='Disp' for o in T[op]['operands']):j(op,i+2+int.from_bytes(d,'little',signed=True))
 else:emit(op,d)
# The stock garage formatter f_6FC9B5 uses exactly these path-list calls to read
# native section descriptors. Descriptor .f14 is the section name hash.
assert b.dec(0x6fca5f)[:2]==(0x3f,b'\x40')
assert b.dec(0x6fca62)[:2]==(0x88,bytes.fromhex('01a5712b'))
assert b.dec(0x6fca6b)[:2]==(0x88,bytes.fromhex('01470300'))
assert b.dec(0x6fca85)[:2]==(0x88,bytes.fromhex('02a30b00'))
assert b.dec(0x6fca8b)[:2]==(0x3c,b'\x0c')
# At 93AA7D native delta is non-empty and the selected-products list has at
# least one entry. Use the stock success tail only if exactly one product is
# selected, and the actual navigation ancestry contains our unique Stance folder.
# The original transaction remains bytecode-equivalent for every other path.
# Scratch locals 61 and 62 are overwritten before their subsequent stock use.
heading=0x460fbfa4
assert b.dec(0x93aa6c)[:2]==(0xd,b'') and b.dec(0x93aa6e)[:2]==(0x3e,b'\x08') and b.dec(0x93aa71)[:2]==(0x3c,b'\x08')
assert b.dec(0x93ac3f)[:2]==(0x85,b'\x00'+U(0x6fc9b5))
assert b.dec(0x93ac4d)[:2]==(0x85,b'\x00'+U(0x934973))
assert b.dec(0x93ac56)[:2]==(0x85,b'\x00'+U(0x9348b9))
i=START
while i<END:
 mark(i);op,d,n=orig[i]
 if i==0x93aa7d:
  mark('free_gate');load(0);emit(0x3e,b'\x08');emit(0x3c,b'\x08');emit(0x22);j(0xa9,'normal')
  emit(0x3f,b'\x40');emit(0x88,bytes.fromhex('01a5712b'));emit(0x20,b'\x3e');j(0xa1,'normal')
  load(62);emit(0x88,bytes.fromhex('01470300'));store(61)
  mark('path_loop');load(61);emit(0x21);j(0xbf,'normal') # count <= 0
  load(62);load(61);emit(0x109);emit(0x20,b'\x3d');emit(0x88,bytes.fromhex('02a30b00'));emit(0x3c,b'\x0c');emit(0x2e,U(heading));j(0xa5,0x93ac3d);j(0x9d,'path_loop');mark('normal')
 # Replace copying a pair of stack slots then immediately extracting one u64
 # with the equivalent single local load. No cross-instruction branch targets.
 if op in (0x14,0x15) and len(d)==2 and d[1]==2 and i+n in orig and i+n not in branches:
  op2,d2,n2=orig[i+n]
  if op2==0x4e and d2 in (b'\x02\0',b'\x02\x08'):
   load(d[0]+d2[1]//8);optimized+=n+n2-(2 if d[0]+d2[1]//8<=6 else 3);i+=n+n2;continue
 # Compress consecutive descending stores into one identical multi-slot store.
 if op==0x17:
  seq=[d[0]];p=i+n
  while p in orig and p not in branches:
   o,dd,nn=orig[p]
   if o!=0x17 or dd[0]!=seq[-1]-1:break
   seq.append(dd[0]);p+=nn
  if len(seq)>=2:
   emit(0x1f,bytes([seq[-1],len(seq)]));optimized+=p-i-4;i=p;continue
 # These comparisons synthesize a boolean then immediately branch on it.
 # Preserve exactly their original two-value cases and all live locals.
 if i in (0x93a8ea,0x93a9ca,0x93aa28):
  if i==0x93a8ea: yes,no=0x93a90c,0x93aa11;end=0x93a90c
  elif i==0x93a9ca:yes,no=0x93a9e9,0x93a9ed;end=0x93a9e9
  else:yes,no=0x93aa47,0x93aa4b;end=0x93aa47
  j(0xa5,yes);copy_at(i+6);copy_at(i+9);j(0xa9,no)
  # all intermediate destinations were exclusively internal boolean construction
  optimized+=end-i-21;i=end;continue
 # Nonzero count early return condition; comparison against zero already direct.
 if i==0x93aa74:j(0xa3,0x93aa7d);optimized+=4;i=0x93aa7b;continue
 copy_at(i);i+=n
# Relax branches using the same instruction forms used in the validated camera build.
short={0x9c:0x9d,0x9f:0xa0,0xa2:0xa3};long={v:k for k,v in short.items()}
for row in items:
 if row[2] is not None and row[0] in long:row[0]=long[row[0]]
for _ in range(30):
 off=[START]
 for op,d,t in items:off.append(off[-1]+T[op]['length'])
 changed=False
 for idx,row in enumerate(items):
  op,d,t=row
  if t is None:continue
  assert t in labels,('missing target',hex(t) if isinstance(t,int) else t)
  disp=off[labels[t]]-off[idx]-2
  if op in short and -128<=disp<=127:row[0]=short[op];changed=True
  elif op in long and not -128<=disp<=127:row[0]=long[op];changed=True
 if not changed:break
else:raise ValueError('branch relaxation failed')
result=bytearray()
for idx,(op,d,t) in enumerate(items):
 if t is not None:d=(off[labels[t]]-off[idx]-2).to_bytes(T[op]['length']-2,'little',signed=True)
 result+=b.enc(op,d)
print('purchase original',END-START,'assembled',len(result),'remaining',END-START-len(result),'compacted',optimized)
assert len(result)<=END-START
remain=END-START-len(result)
if remain%2:assert remain>=7;result+=b.enc(0x1fb,b'\0'*5);remain-=7
result+=b.enc(0)*(remain//2);assert len(result)==END-START
patched=RAW[:BASE+START]+result+RAW[BASE+END:]
assert patched[:BASE+START]==RAW[:BASE+START] and patched[BASE+END:]==RAW[BASE+END:]
# Decode actual emitted dispatch and every branch boundary.
inst={};i=START
while i<END:
 op=int.from_bytes(patched[BASE+i:BASE+i+2],'little')*0x3315&65535;n=T[op]['length'];d=bytes(((v^b.KEY[j])*0x6d)&255 for j,v in enumerate(patched[BASE+i+2:BASE+i+n]));inst[i]=(op,d,n);i+=n
assert i==END
for pc,(op,d,n) in inst.items():
 if any(o['kind']=='Disp' for o in T[op]['operands']):assert pc+2+int.from_bytes(d,'little',signed=True) in inst
# Emulate the actual emitted gate: selected list count + ancestry list, with
# branch destination precisely equal to the stock success tail or normal path.
def at(x):return off[labels[x]]
def check(count,path):
 stack=[];local={0:{8:{8:count}}};pc=at('free_gate')
 for _ in range(400):
  if pc in (at('normal'),at(0x93ac3d)):
   assert not stack;return pc==at(0x93ac3d)
  op,d,n=inst[pc];v=int.from_bytes(d,'little');nxt=pc+n
  if op in [0xd,0xc]:stack.append(local[0 if op==0xd else v])
  elif op in (0x3e,0x3c):stack.append(stack.pop()[v])
  elif op==0x3f:assert v==0x40;stack.append('nav')
  elif op==0x88:
   if d==bytes.fromhex('01a5712b'):assert stack.pop()=='nav';stack.append(path)
   elif d==bytes.fromhex('01470300'):stack.append(len(stack.pop()))
   elif d==bytes.fromhex('02a30b00'):idx=stack.pop();arr=stack.pop();stack.append({12:arr[idx]})
   else:raise AssertionError(d)
  elif op==0x20:local[v]=stack[-1]
  elif op==0x17:local[v]=stack.pop()
  elif op in (0x21,0x22):stack.append(op-0x21)
  elif op==0x2e:stack.append(v)
  elif op==0x109:stack.append(stack.pop()-1)
  elif op in (0xa9,0xa5,0xbf,0xa1,0x9d,0x9c):
   if op in (0xa9,0xa5,0xbf):y=stack.pop();x=stack.pop();take=(x!=y if op==0xa9 else x==y if op==0xa5 else x<=y)
   elif op==0xa1:take=stack.pop() is None
   else:take=True
   if take:nxt=pc+2+int.from_bytes(d,'little',signed=True)
  else:raise AssertionError((hex(pc),hex(op)))
  pc=nxt
 raise AssertionError('loop')
for count in (0,1,2,8):
 for path in (None,[],[0xa8994901],[heading],[0xa8994901,heading,0x3462160e],[0xa8994901,0x39d5e253]):
  assert check(count,path)==(count==1 and path is not None and heading in path),(count,path)
print('PASS exact native success branch: standalone Stance only; ordinary, empty, multi-product and missing-path fall back.')
# Verify direct references outside the function and preserve all offsets.
i=0;refs=[];code=b.code
while i<len(code):
 op=(code[i]|code[i+1]<<8)*0x3315&65535;n=T[op]['length'];k=0
 if not START<=i<END:
  for o in T[op]['operands']:
   if o['kind'] in ('Code','Disp'):
    w=o['width'];d=bytes(((code[i+2+k+j]^b.KEY[k+j])*0x6d)&255 for j in range(w));v=int.from_bytes(d,'little',signed=o['kind']=='Disp');dst=(i+2+v if o['kind']=='Disp' else v)
    if START<=dst<END:refs.append((i,dst));assert dst==START,(hex(i),hex(dst))
   k+=o['width']
 i+=n
assert i==len(code)
print('PASS full original instruction tiling and incoming call targets:',[(hex(i),hex(d)) for i,d in refs])
OUT=ROOT/'stance-camera-mod-staging/pack/story000/story000_script.rpf/6f50e302767e8a04.rpf/973ba46b8bfc304b.zscript'
OUT.write_bytes(patched);print('SHA256',hashlib.sha256(patched).hexdigest())
