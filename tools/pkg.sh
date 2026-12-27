#!/bin/bash
# pkg.sh: makes out/sbk-ps3.pkg from the linked program. Runs only on the machine that has the game (see package.py).
# Needs PSL1GHT's tools/geohot/include/{keys,oddkeys}.h in tools-local/sign.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd); B=$R/tools-local/ppu/bin/powerpc64-ps3-elf; D=$R/build/pkg; ID=UP0001-SBKPS3001_00-0000000000000000
[ -d "$D" ] && mv "$D" "$(mktemp -d "${TMPDIR:-/tmp}/sbk-pkg-old.XXXXXX")/"
mkdir -p "$D/USRDIR"
"$B-strip" -o "$R/build/stripped.elf" "$R/out/EBOOT.BIN"
printf '\x66' | dd of="$R/build/stripped.elf" bs=1 seek=7 conv=notrunc 2>/dev/null # strip forgets which system it is for
ART=${ART:-$R/art}  # another folder and name for a release: ART=... NAME="..." tools/pkg.sh
cp "$ART/ICON0.PNG" "$D/"; if [ -f "$ART/PIC1.PNG" ]; then cp "$ART/PIC1.PNG" "$D/"; fi
python3 -I "$R/tools/sfo.py" "$D/PARAM.SFO" SBKPS3001 "${NAME:-Sonic and the Black Knight}"
# the SPU's program must be the one made from this source: tools/vtx_spu.sum has the source's sum and the program's
[ "$(cat "$R"/ps3/gx/spu/* "$R/ps3/gx/src/video/rsx/spu_vtx_shared.h" | md5 -q) $(md5 -q "$R/out/vtx_spu.elf")" = "$(cat "$R/tools/vtx_spu.sum")" ] || { echo "out/vtx_spu.elf does not belong to ps3/gx/spu"; exit 1; }
cp "$R/out/vtx_spu.elf" "$D/USRDIR/"
part() { printf '\n\n======== %s ========\n\n' "$1"; cat "$2"; }
{ echo "${NAME:-Sonic and the Black Knight}. Source code: https://github.com/jpolo1224/sbk-ps3"
  part "This port, and the renderer of mkwps3 by rooklz (GPL-3.0)" "$R/LICENSE"
  part "The renderer's notices" "$R/ps3/gx/THIRD-PARTY-NOTICES.md"
  part "PS3 compatibility code" "$R/ps3/compat/LICENSE"
  part "Roboto, the letters of the settings (Apache License 2.0)" "$R/ps3/licenses/Roboto.txt"
  part "PSL1GHT and its RSX library" "$R/ps3/gx/src/librsx/LICENSE"; } > "$D/USRDIR/licenses.txt"
# nothing from the disc may ever ship as a file
if find "$D" -type f | sed "s|^$D/||" | grep -vxE 'ICON0.PNG|PIC1.PNG|PARAM.SFO|USRDIR/(vtx_spu.elf|licenses.txt)'; then echo "a file that doesn't belong in the package"; exit 1; fi
python3 -I "$R/tools/package.py" "$R/build/stripped.elf" "$D" "$ID" "$R/tools-local/sign" "$R/out/sbk-ps3.pkg"
python3 -I "$R/tools/package.py" read "$R/out/sbk-ps3.pkg" "$R/tools-local/sign"
md5 "$R/out/sbk-ps3.pkg"
