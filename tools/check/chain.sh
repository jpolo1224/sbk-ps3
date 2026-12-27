#!/bin/bash
# chain.sh: textures and their smaller levels as tex_chain.h makes them, against the plain way (texture_decode.c and a texel at a time), on this computer
cd "$(dirname "$0")/../.."; mkdir -p out/check; D=ps3/gx/src/video/rsx
# without the console's own way for films (decode_rgba8_whole), which this check does not ask for
sed -e '/#include "..\/..\//d' -e '/#include "texture_decode.h"/d' -e '/#include <altivec.h>/d' -e '/^static void decode_rgba8_whole/,/^}/d' -e 's/decode_rgba8_whole(.*);/abort();/' $D/texture_decode.c > out/check/decode.inc
sed -e '/#include "..\/..\//d' $D/texture_decode.h > out/check/decode.h
clang -std=gnu11 -O2 -w -fsanitize=address,undefined -fno-sanitize=alignment -I$D -o out/check/chain tools/check/chain.c && out/check/chain ${1:-3000}
