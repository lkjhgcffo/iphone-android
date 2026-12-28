#!/bin/sh
set -e
cd "$(dirname "$0")/.."
VM=${VM:-iphone-android}
. tools/host.sh
Z=out/cf-16968706.zip
if [ ! -f $Z ]; then
  P=https://ci.android.com/builds/submitted/16968706/aosp_cf_arm64_only_phone-userdebug/latest/aosp_cf_arm64_only_phone-img-16968706.zip
  U=$(curl -sL "$P" | grep -o 'https://storage.googleapis.com[^"]*' | head -1 | sed 's/\\u0026/\&/g')
  curl -fL -o $Z.part "$U"
  unzip -tq $Z.part
  mv $Z.part $Z
fi
unzip -o $Z super.img init_boot.img vendor_boot.img -d out
vm_run sh tools/vm-images.sh
python3 tools/simg2img.py out/super.img out/super.raw
O=$(python3 tools/odm-offset.py out/super.raw | awk '{print $1}')
dd if=out/odm.img of=out/super.raw bs=4096 seek=$((O / 4096)) conv=notrunc
cp boot/initramfs.gz out/initramfs.gz
sh boot/mkpayload.sh
echo "android done"
