#!/bin/sh
o=$1
d=$2
for opt in '--wait' '--waste' '--least loops' '--slow 7' '--free' '--line 7' '--data' '--fast-drift'; do
  "$o" look aclowhigh.ouro x=$d/a1 $opt >"$d/look.$opt" 2>&1
done
"$o" build aclowhigh.ouro --fast --asm >$d/ac.asm
"$o" build aclowhigh.ouro --fast --to object -o $d/o x=$d/a1 >$d/ac.obj
"$o" simplify aclowhigh.ouro x=$d/a1 >$d/ac.simplify
"$o" time acgroup.ouro aclowhigh.ouro x=$d/a0 >$d/ac.time
"$o" test acref.ouro aclowhigh.ouro x=$d/a0 x=$d/a1 x=$d/a2 --challenge --time 8 >$d/ac.challenge
