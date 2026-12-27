#!/bin/sh
set -eu
o=$1; d=$2
set -- x=$d/y0 x=$d/y1 x=$d/y2 x=$d/y3
for f in merged rgb565; do
 "$o" look ${f}ref.ouro "$1" >$d/$f.look
 "$o" test ${f}ref.ouro --patterns "$@" >$d/$f.pat
 "$o" test ${f}ref.ouro $f.ouro "$@" >$d/$f.test
 "$o" build $f.ouro --fast --to c -o $d/c "$@" >$d/$f.log
 "$o" look $f.ouro "$1" --slow 6 >$d/$f.slow
done
