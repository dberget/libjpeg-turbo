#!/bin/sh
set -eu
o=$1; d=$2
for n in sample dc; do
 if [ "$n" = sample ]; then
   old=sampleref; picks="sample.ouro bias.ouro"; x=y
 else
   old=dc; picks=dcwide.ouro; x=a
 fi
 set -- x=$d/${x}0 x=$d/${x}1 x=$d/${x}2 x=$d/${x}3
 "$o" look $old.ouro "$1" >$d/$n.look
 "$o" test $old.ouro --patterns "$@" >$d/$n.pat
 "$o" test $old.ouro $picks "$@" >$d/$n.test
 for f in $picks; do "$o" build "$f" --fast --to c -o $d/c "$@" >$d/$f.log; done
done
