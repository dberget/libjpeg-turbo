set -eu
o=$1
d=$2
for i in 0 1 2 3; do "$o" run sample.ouro x="$d/y$i" out="$d/s$i"; done
set -- x="$d/s0" x="$d/s1" x="$d/s2" x="$d/s3"
"$o" look centerref.ouro "$1"
"$o" test centerref.ouro --patterns "$@"
"$o" test centerref.ouro center.ouro "$@"
"$o" look center.ouro "$1" --slow 6
"$o" look center.ouro "$1" --least 22
"$o" look center.ouro "$1" --fast-drift
"$o" test centerref.ouro center.ouro --challenge --time 8 "$@"
"$o" build center.ouro --fast --to c -o "$d/c" "$@"
