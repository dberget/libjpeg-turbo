"""Compare the command-line tools from two static builds, including odd edges."""
import itertools
from pathlib import Path
import random
import subprocess
import sys

def run(build, name, options, data):
    return subprocess.run([Path(build) / (name + '-static'), *options],
                          check=True, input=data, stdout=subprocess.PIPE).stdout

def compare(name, options, data):
    a, b = [run(build, name, options, data) for build in sys.argv[1:]]
    if a != b:
        raise ValueError((name, options, len(data)))
    return a

rng = random.Random(117)
count = 0
for w in (1, 8, 17, 31, 32, 33, 63, 64, 65, 129, 257):
    h = 37
    ppm = f'P6\n{w} {h}\n255\n'.encode() + rng.randbytes(3*w*h)
    for method, quality, sample in itertools.product(
            ('fast', 'int'), (10, 75, 100), ('2x1', '2x2', '1x1')):
        args = ['-dct', method, '-quality', str(quality), '-sample', sample]
        jpeg = compare('cjpeg', args, ppm)
        compare('djpeg', ['-nosmooth', '-rgb'], jpeg)
        count += 1
print(count, 'matching JPEGs and decoded pixel arrays')
