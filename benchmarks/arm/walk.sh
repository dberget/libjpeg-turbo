#!/bin/sh
set -eu
d=$(dirname "$0")
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
build() {
    clang -O3 -Wall -dynamiclib -I"$2" -I"$1" "$d/walk.c" "$2/libjpeg.a" -o "$3"
}
build "$1" "$2" "$b/upstream.dylib"
build "$3" "$4" "$b/fork.dylib"
clang -O3 -Wall "$d/walkmain.c" -o "$b/walk"
"$b/walk" "$b/upstream.dylib" "$b/fork.dylib"
