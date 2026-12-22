from pathlib import Path
import zipfile,json,struct,hashlib,re
ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'local-inputs/973ba46b8bfc304b.zscript'
OUT=ROOT/'stance-camera-mod-staging/pack/story000/story000_script.rpf/6f50e302767e8a04.rpf/973ba46b8bfc304b.zscript'
T=json.loads((ROOT/'stance-dev/opcode-layout.json').read_text(encoding='utf8'))
KEY=bytes.fromhex('85 94 A7 B6 C1 D0 E3 F2 0D 1C 2F 3E 49 58 6B 7A')
OPINV=pow(0x3315,-1,65536); BYINV=pow(0x6d,-1,256)
START,END=0x778f2f,0x779223
BASE=0x180
raw=SOURCE.read_bytes(); code=raw[BASE:BASE+struct.unpack_from('<I',raw,0xF8)[0]]
assert struct.unpack_from('<I',raw,0x10)[0]==0x08d17348 and struct.unpack_from('<Q',raw,0xe8)[0]==0x50000180
# The original function's complete bytes are version-pinned below after inspecting them.
assert hashlib.sha256(code[START:END]).hexdigest()=='e27d6a736399e49c4b7501a518438b1b80646e662fd913ee73da7dd24b2dba50'
def dec(i):
 op=struct.unpack_from('<H',code,i)[0]*0x3315&65535;r=T[op]; n=r['length'];d=bytes(((v^KEY[j])*0x6d)&255 for j,v in enumerate(code[i+2:i+n]));return op,d,n

def enc(op,data=b''):
 assert len(data)==T[op]['length']-2,(op,data)
 return struct.pack('<H',op*OPINV&0xffff)+bytes(((v*BYINV)&255)^KEY[j] for j,v in enumerate(data))
def U(x):return struct.pack('<I',x)
# Relocate only this function; branch displacements within it are recalculated.
orig={}; i=START
while i<END:
 op,d,n=dec(i); orig[i]=(op,d);i+=n
assert i==END and orig[START][0]==0x18e and orig[0x778f66]==(0x14,b'\x0c\x05') and orig[0x778f6a]==(0x4d,b'\x05\x04')
assert orig[0x779217]==(0x3d,b'\xf0')
# Original seven equivalent camera-return blocks; preserve their compare-and-write semantics
# by moving the duplicate operations into a common tail with the selected target on the stack.
tails={0x779020:(0x779043,9),0x77907e:(0x7790a1,10),0x7790d9:(0x7790fc,11),0x77910f:(0x779130,6),0x779145:(0x779168,20),0x779194:(0x7791b7,21),0x7791d7:(0x7791fa,22)}
rear=[0x96c92330,0x7c20a488,0x3db98196,0x3e67c803,0x8cbb1281,0xd2ba6a19]
both=[0x22102152,0x2709d15c,0x6132676b,0xaff34718,0xe6de018f]
front=[0xf75a745a,0x45331854,0x53c722e4,0x5b3d6626,0xc603838c,0x5dabd1fe]
# The native script's enumerated camera profile list contains these three real keys.
for k in [0xc5632281,0x6512e1d6,0xdc369bac]:assert U(k) in raw[0xe0bb00:0xe0bf00]
items=[];labels={}
def mark(k):assert k not in labels;labels[k]=len(items)
def emit(op,d=b'',target=None):items.append([op,d,target])
def j(op,t):emit(op,b'\0'*(T[op]['length']-2),t)
def push(x):emit(0x2e,U(x))
def load(n):emit(0xd+n if n<=6 else 0xc,b'' if n<=6 else bytes([n]))
def store(n):emit(0x18+n if n<=6 else 0x17,b'' if n<=6 else bytes([n]))
def group(k,slots,target):
 for h in slots:
  load(2);push(h);emit(0xc9);j(0xa3,k)
 j(0x9d,k+'end');mark(k);push(target);j(0x9c,'tail');mark(k+'end')

i=START
while i<END:
 mark(i);op,d=orig[i];n=T[op]['length']
 if i==0x778f66:
  # Only clone class used by our stance catalog; raw part -> exact native slot. Normal rims fall through.
  emit(0x16,b'\x0c');emit(0x54,b'\x04');push(0x5cd712e0);j(0xa9,'original_info')
  emit(0x16,b'\x0c');emit(0x54,b'\x18');emit(0x8b,U(0x04a86c40)+b'\x01\x01');store(2)
  group('rear',rear,0x6512e1d6);group('both',both,0xdc369bac)
  mark('original_info')
 if i==0x778f93:
  # Original constructs a zero-valued 32-bit temporary, compares arg0.f90 with zero, then inverts the result before branching.
  # Its scratch locals 17/18 are not subsequently read. Use the equivalent direct zero test.
  emit(0x3d,b'\x88');j(0xa0,0x778fd4);i=0x778fb1;continue
 if i in tails:
  end,l=tails[i];load(l);j(0x9c,'tail');i=end;continue
 if i==0x7791fa:
  push(0x9826f7e4);mark('tail');store(22)
  emit(0x3d,b'\xf0');load(22);j(0xa9,'write');j(0x9d,0x779217)
  mark('write');emit(0x2);load(22);emit(0x65,b'\xf0');i=0x779217;continue
 if any(o['kind']=='Disp' for o in T[op]['operands']):
  t=i+2+int.from_bytes(d,'little',signed=True);assert START<=t<END; j(op,t)
 else:emit(op,d)
 i+=n
# Relax original conditional/unconditional jumps only where the VM has the exact short form.
short={0x9c:0x9d,0x9f:0xa0,0xa2:0xa3};long={v:k for k,v in short.items()}
for idx,row in enumerate(items):
 if row[2] is not None and row[0] in long:row[0]=long[row[0]]
for _ in range(20):
 off=[START]
 for op,d,t in items:off.append(off[-1]+T[op]['length'])
 changed=False
 for idx,row in enumerate(items):
  op,d,t=row
  if t is None:continue
  assert t in labels,('branch into removed code',hex(t) if isinstance(t,int) else t)
  disp=off[labels[t]]-(off[idx]+2)
  if op in short and -128<=disp<=127:row[0]=short[op];changed=True
  elif op in long and not -128<=disp<=127:row[0]=long[op];changed=True
 if not changed:break
else:raise ValueError('relaxation did not converge')
result=bytearray()
for idx,(op,d,t) in enumerate(items):
 if t is not None:d=(off[labels[t]]-(off[idx]+2)).to_bytes(T[op]['length']-2,'little',signed=True)
 result+=enc(op,d)
print('allocated function bytes',END-START,'assembled bytes',len(result),'spare',END-START-len(result))
assert len(result)<=END-START
# NOP after the final return; no code/data relocation or external function offsets changed.
remain=END-START-len(result)
if remain%2:assert remain>=7;result+=enc(0x1fb,b'\0'*5);remain-=7
result+=enc(0)*(remain//2);assert len(result)==END-START
patched=raw[:BASE+START]+result+raw[BASE+END:];assert len(patched)==len(raw)
# Exact original program outside the camera function remains unchanged.
assert patched[:BASE+START]==raw[:BASE+START] and patched[BASE+END:]==raw[BASE+END:]
OUT.parent.mkdir(parents=True,exist_ok=True);OUT.write_bytes(patched)
print('wrote',OUT.name,'SHA256',hashlib.sha256(patched).hexdigest())


