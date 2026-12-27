#!/bin/sh
set -eu
d=$(dirname "$0")
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
build() {
    python3 "$d/sweep.py" "$2/libjpeg.a" >"$b/calls.h"
    clang -O3 -Wall -dynamiclib -I"$b" -I"$2" -I"$1" "$d/exercise.c" "$2/libjpeg.a" -o "$3"
}
build "$1" "$2" "$b/upstream.dylib"
build "$3" "$4" "$b/fork.dylib"
clang -O3 -Wall "$d/sweep.c" -o "$b/sweep"
"$b/sweep" "$b/upstream.dylib" "$b/fork.dylib"
