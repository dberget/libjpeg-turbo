#!/bin/sh
set -eu
d=$(dirname "$0")
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
build() {
    extra=
    if nm -gU "$2/libjpeg.a" | grep -q ' T _jsimd_convsamp_ifast_neon$'; then
        extra=-DHAS_FUSED
    fi
    clang $extra -O3 -Wall -dynamiclib -I"$2" -I"$1" "$d/stress.c" "$2/libjpeg.a" -o "$3"
}
build "$1" "$2" "$b/upstream.dylib"
build "$3" "$4" "$b/fork.dylib"
clang -O3 -Wall "$d/stressmain.c" -o "$b/stress"
"$b/stress" "$b/upstream.dylib" "$b/fork.dylib"
