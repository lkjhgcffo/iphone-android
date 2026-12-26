#!/bin/sh
set -e
cd "$(dirname "$0")/.."
F="out/android*.macho out/linux*.macho out/m1n1-idevice.macho out/monitor-stub.macho out/odm.img out/hx-touchd out/ispprobe.ko out/powervr-t8015.ko out/mesa apple/D20.mtprops apple/D21.mtprops apple/isp-t8015-d20.bin apple/isp-t8015-d21.bin apple/isp-t8015-d22.bin apple/apple/gfx-t8015.bin"
[ "$1" = all ] && F="$F out/super.raw out/metadata.img"
for f in $F; do
  [ -e "$f" ] || { echo "missing $f. Run steps 2 to 4 first"; exit 1; }
done
tar -cf start-files.tar $F
ls -lh start-files.tar
echo "copy start-files.tar to the other Mac"
