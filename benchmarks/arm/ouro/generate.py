"""Emit independent block and row experiments. Inputs are whole blocks."""
from pathlib import Path
import random,sys,struct
tmp=Path(sys.argv[1])
rng=random.Random(7123)
zig=[0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63]
for i in range(4):
 a=[rng.randint(-1023,1023) if rng.random() < [1,.15,0,.65][i] else 0 for _ in range([512,128,1,311][i]*64)]
 (tmp/f'a{i}').write_bytes(struct.pack(f'<{len(a)}h',*a))
 (tmp/f'y{i}').write_bytes(rng.randbytes(len(a)*3))
(tmp/'q').write_bytes(struct.pack('<64h',*range(1,65)))
def table(k,t): return '(table '+k+' bytes = '+' '.join(map(str,t))+')\n'
def at(i): return f'(atx16 x (+ p {8*i}))'
def emit(name,s): Path(name+'.ouro').write_text(s)
head='(array x i16 n) (room out i16 n dirty)\n'
loop='(for b (/ n 64) (let p (* 64 b))\n'
def gen(name,order):
 emit(name+'ref',head+table('idx',order)+loop+' (for i 64 (put out (+ p i) (at x (+ p (at idx i))))))\n')
 for mode in ['split','group','lowhigh','one']:
  t='';s=loop
  for i in range(8):
   ids=order[8*i:8*i+8]
   rows=sorted(set(j//8 for j in ids))
   groups=[range(4),range(4,8)] if mode=='split' else [rows[j:j+(1 if mode=='one' else 4)] for j in range(0,len(rows),1 if mode=='one' else 4)]
   parts=[]
   if mode=='lowhigh':
    if i%2==0:
     t+=table(f'm{i}',order[8*i:8*i+16])
     for f in ['even','odd']:
      terms=' '.join(f'({f}x16 {at(j)} {at(j+1)})' for j in range(0,8,2))
      s+=f' (let {f}{i} (lookx16 {terms} (atx16 m{i} 0)))\n'
    parts=[f'(chip zip{1+i%2}.16b even{i//2*2} odd{i//2*2})']
   else:
    for k,g in enumerate(groups):
     if not set(g)&set(rows):continue
     m=f'm{i}x{k}'
     t+=table(m,[2*(g.index(j//8)*8+j%8)+h if j//8 in g else 255 for j in ids for h in range(2)])
     parts.append('(lookx16 '+' '.join(at(r) for r in g)+f' (atx16 {m} 0))')
   val=parts[0] if len(parts)==1 else '(|x16 '+' '.join(parts)+')'
   s+=f' (putx16 out (+ p {8*i}) {val})\n'
  emit(name+mode,head+t+s+')\n')
gen('ac',zig[1:]+[0])
gen('zz',zig)
gen('tr',[8*(i%8)+i//8 for i in range(64)])
for i in range(4):
 r=random.Random(i)
 (tmp/f'd{i}').write_bytes(struct.pack('<256H',*[r.randrange(65536 if j<192 else 16) for j in range(256)]))
