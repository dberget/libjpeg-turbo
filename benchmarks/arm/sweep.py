"""Generate direct calls for every Arm NEON routine in a static libjpeg."""
import subprocess, sys
symbols = subprocess.check_output(['nm','-gU',sys.argv[1]],text=True)
names = sorted(line.split()[-1][7:-5] for line in symbols.splitlines()
               if ' T _jsimd_' in line and line.endswith('_neon'))
fused='convsamp_ifast' in names
if not fused: names=sorted(names+['convsamp_ifast'])
else: print('extern void jsimd_convsamp_ifast_neon(JSAMPARRAY, JDIMENSION, DCTELEM *);')
assert names and len(set(names)) == len(names)
print('const char *names[] = {')
for name in names: print(f'    "{name}",')
print('    NULL\n};\nvoid invoke(int id, int w) {\n    switch (id) {')
for i,n in enumerate(names):
    f='jsimd_'+n+'_neon'
    if n.startswith('ycc_'): args='w, planes, 0, dst, 1'
    elif n.endswith('_convert'): args='w, rows, outputs, 0, 1'
    elif n.endswith('_merged_upsample'): args='w, planes, 0, dst'
    elif n.endswith('_downsample'): args=f'w, {int(n[3])}, 1, (w+15)/16, rows, dst'
    elif n.endswith('_upsample'):
        width='(w+1)/2' if n.startswith('h2') and 'fancy' in n else 'w'
        args=f'{int(n[3])}, {width}, rows+1, &dst'
    elif n.startswith('idct_'): args='mult, coef, dst, 0'
    elif n.startswith('fdct_'):
        print(f'    case {i}: memcpy(work, coef, sizeof coef); {f}(work); break;')
        continue
    elif n=='convsamp_ifast':
        if not fused:
            print(f'    case {i}: jsimd_convsamp_neon(rows, 0, work); jsimd_fdct_ifast_neon(work); break;')
            continue
        args='rows, 0, work'
    elif n=='convsamp': args='rows, 0, work'
    elif n=='quantize': args='work, divs, coef'
    elif n=='huff_encode_one_block':
        print(f'    case {i}: state.cur.free_bits=64; state.cur.put_buffer=0; used={f}(&state,dst[0],coef,0,&codes,&codes)-dst[0]; break;')
        continue
    elif n.startswith('encode_mcu_AC_'):
        if 'refine' in n: f='used='+f
        args='coef, jpeg_natural_order+1, 63, 1, vals, bits'
    else: raise ValueError(n)
    print(f'    case {i}: {f}({args}); break;')
print('    default: abort();\n    }\n}')
