o=$1; b=$2
set -- x=$b/a0 d=$b/d0 x=$b/a1 d=$b/d1 x=$b/a2 d=$b/d2 x=$b/a3 d=$b/d3
"$o" test quantref.ouro --patterns "$@" >$b/qpat
"$o" test quantref.ouro quant.ouro "$@" >$b/qtest
"$o" build quant.ouro --to c --fast -o $b/c "$@" >$b/qc
"$o" look quant.ouro "$1" "$2" --least 9 >$b/ql
"$o" test quantref.ouro quant.ouro "$@" --challenge --time 8 >$b/qchallenge
