#!/bin/sh
set -eu
o=$1
d=$2
for n in ac zz tr; do
  set -- x=$d/a0 x=$d/a1 x=$d/a2 x=$d/a3
  "$o" look ${n}ref.ouro "$1" >$d/$n.look
  "$o" test ${n}ref.ouro --patterns "$@" >$d/$n.patterns
  "$o" test ${n}ref.ouro ${n}group.ouro ${n}split.ouro ${n}lowhigh.ouro ${n}one.ouro "$@" >$d/$n.test
  for f in group split lowhigh one; do
    "$o" build $n$f.ouro --to c --fast -o $d/c "$@" >$d/$n$f.log
  done
done
