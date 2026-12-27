"""Full 16-pixel groups, 48 source bytes for independent planes or 32 for merged."""
from pathlib import Path
for merged in [False,True]:
 name='merged' if merged else 'rgb565'
 step=32 if merged else 48
 head=f'(array x bytes n) (room out bytes 2n dirty)\n(for k (/ n {step}) (let p (* k {step}))\n'
 ref=head+f''' (for j 16
  (let i (+ (* 16 k) j) u {'(/ j 2)' if merged else 'j'})
  (let v (at x (+ p j)) b (- (at x (+ p 16 u)) 128) r (- (at x (+ p {24 if merged else 32} u)) 128))
  (let red (clamp (+ v (>> (+ (* 91881 r) 32768) 16)) 0 255))
  (let green (clamp (+ v (>> (+ (* -22554 b) (* -46802 r) 32768) 16)) 0 255))
  (let blue (clamp (+ v (>> (+ (* 116130 b) 32768) 16)) 0 255))
'''
 if merged:
  ref+='  (put out (* 4 i) red) (put out (+ (* 4 i) 1) green) (put out (+ (* 4 i) 2) blue) (put out (+ (* 4 i) 3) 255)))\n'
 else:
  ref+='  (put16 out (* 2 i) (| (<< (& red 248) 8) (<< (& green 252) 3) (>> blue 3)))))\n'
 # Compare all bytes, including the unused tail.
 head=head.replace(' dirty','')
 Path(name+'ref.ouro').write_text(ref.replace(' dirty',''))
 src=Path('ycc-rgbx.ouro').read_text()
 text=src[src.index('  (let r0'):src.index('  (let rb0')]
 if merged:
  body=src[src.index('(table map0'):src.index('(fn store4')]+head+'''  (let v (atx16 x p) bc (atx16 x (+ p 16)))
  (let b (chip zip1.16b bc bc) r (chip zip2.16b bc bc))
'''+text+src[src.index('  (let rb0'):src.index('  (store{k}')]+'''  (times j 4 (putx16 out (+ (* k 64) (* {j} 16)) o{j})))\n'''
 else:
  body=head+'''  (let v (atx16 x p) b (atx16 x (+ p 16)) r (atx16 x (+ p 32)))
'''+text+'''  (times j 2
   (let red (<<x8 (minsx8 255 (maxsx8 r{j} 0)) 8))
   (let green (<<x8 (minsx8 16383 (maxsx8 g{j} 0)) 2))
   (let blue (<<x8 (minsx8 255 (maxsx8 b{j} 0)) 8))
   (putx16 out (+ (* 32 k) (* {j} 16)) (chip sri.8h (chip sri.8h red green 5) blue 11))))\n'''
 Path(name+'.ouro').write_text(body)
