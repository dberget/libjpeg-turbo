set -eu
o=$1
d=$2
b=$d
mkdir -p "$d/c"
python3 generate.py "$d"
python3 - "$d/pairs" <<'PY'
from pathlib import Path
import sys
Path(sys.argv[1]).write_bytes(bytes(x for i in range(65536) for x in (i % 256, i // 256)))
PY
"$o" look bits.ouro x="$d/a0" >"$d/baseline"
set -- x=$b/a0 x=$b/a1 x=$b/a2 x=$b/a3
"$o" test bits.ouro --patterns "$@" >"$d"/pat
"$o" test bits.ouro clear.ouro "$@" >"$d"/test
"$o" look clear.ouro "$1" --slow 4 >"$d"/slow
"$o" look clear.ouro "$2" --least 8 >"$d"/least
"$o" build clear.ouro --fast --to c -o "$d"/c "$@" >"$d"/cc
"$o" build clear.ouro --fast --asm >"$d"/asm
"$o" time bits.ouro clear.ouro "$1" >"$d"/times
"$o" test bits.ouro clear.ouro --challenge --time 8 "$@" >"$d"/challenge
set -- x=$b/y0 x=$b/y1 x=$b/y2 x="$d"/pairs
"$o" test greenref.ouro --patterns "$@" >"$d"/green.pat
"$o" test greenref.ouro green.ouro shift.ouro "$@" >"$d"/green.test
"$o" test green.ouro gaps.ouro "$@" >"$d"/green.gaps
"$o" look green.ouro "$1" --least loops >"$d"/green.least
"$o" look green.ouro "$1" --wait >"$d"/green.wait
"$o" look green.ouro "$1" --free >"$d"/green.free
"$o" look green.ouro "$1" --fast-drift >"$d"/green.drift
"$o" simplify green.ouro "$1" >"$d"/green.sim
set -- x=$d/y0 x=$d/y1 x=$d/y2 x=$d/y3
"$o" test butterflyref.ouro --patterns "$@" >"$d"/bpat
"$o" test butterflyref.ouro gather.ouro halves.ouro separate.ouro reverse.ouro "$@" >"$d"/btest
for f in gather halves separate reverse; do
 "$o" build "$f.ouro" --fast --to c -o "$d"/c "$@" >"$d"/$f.log
done
"$o" test butterflyref.ouro gather.ouro --challenge --time 8 "$@" >"$d"/bchal
"$o" look gather.ouro "$1" --least loops >"$d"/bl
"$o" look gather.ouro "$1" --slow 7 >"$d"/bs
"$o" build green.ouro --fast --to c -o "$d/c" x="$d/pairs" >"$d/green.c.log"
"$o" solve rotate.txt --check
"$o" solve rotate.txt --time 3 --seeds 1 --no-blind
"$o" solve rotate.txt --exam
