#!/bin/sh
set -eu
d=$(dirname "$0")
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
build() {
    clang -O3 -Wall -dynamiclib -I"$2" -I"$1" "$d/corpus.c" "$2/libjpeg.a" -o "$3"
}
build "$1" "$2" "$b/upstream.dylib"
build "$3" "$4" "$b/fork.dylib"
clang -O3 -Wall "$d/corpusmain.c" -o "$b/corpus"
"$b/corpus" "$b/upstream.dylib" "$b/fork.dylib" "$1/testimages/testorig.jpg"
