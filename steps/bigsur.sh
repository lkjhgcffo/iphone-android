#!/bin/sh
set -e
cd "$(dirname "$0")/.."
VM=${VM:-iphone-android-bigsur}
. tools/env.sh
[ "$PM" = port ] || { echo "install MacPorts first"; exit 1; }
L=$(pwd)/bin/lima-1.2.1
PATH=$L/bin:$PATH
export PATH
G=https://github.com/lkjhgcffo/iphone-android
vm() { limactl shell "$VM" sh -c "$1"; }
vm_up() {
  [ "$(limactl list --format '{{.Status}}' "$VM" 2>/dev/null)" = Running ] || limactl start "$VM"
}
case "$1" in
setup)
  sudo port -N install qemu
  Q=/opt/local/bin/qemu-system-x86_64
  if ! codesign -d --entitlements - "$Q" 2>&1 | grep -q com.apple.security.hypervisor; then
    mkdir -p bin
    printf '<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n<plist version="1.0">\n<dict>\n<key>com.apple.security.hypervisor</key>\n<true/>\n</dict>\n</plist>\n' > bin/hv.plist
    sudo codesign -s - --entitlements bin/hv.plist --force "$Q"
  fi
  if [ ! -x "$L/bin/limactl" ]; then
    mkdir -p "$L"
    curl -fL -o bin/lima.tar.gz https://github.com/lima-vm/lima/releases/download/v1.2.1/lima-1.2.1-Darwin-x86_64.tar.gz
    echo "f6ba629f70fe245e74dbba670bfaf88aaa58f5785d9365ce826d6662449a02e7  bin/lima.tar.gz" | shasum -a 256 -c -
    tar xzf bin/lima.tar.gz -C "$L"
    rm bin/lima.tar.gz
  fi
  sh steps/1-setup-mac.sh start
  mkdir -p out
  grep -v -e '^mounts:' -e '^- location: "PROJECT"' -e '^  writable:' tools/lima.yaml > out/lima-bigsur.yaml
  echo 'mounts: []' >> out/lima-bigsur.yaml
  if ! limactl list -q | grep -qx "$VM"; then
    limactl create --name="$VM" --tty=false --cpus=$(sysctl -n hw.ncpu) --memory=$(( $(sysctl -n hw.memsize) / 2147483648 )) out/lima-bigsur.yaml
  fi
  vm_up
  vm 'sudo apt-get update && sudo DEBIAN_FRONTEND=noninteractive apt-get install -y git python3 make gcc clang lld llvm curl unzip xxd perl rustup pkg-config flex bison bc libssl-dev libelf-dev libusb-1.0-0-dev cpio lz4 file e2fsprogs erofs-utils mkbootimg irecovery usbutils meson ninja-build python3-venv netcat-openbsd sudo zip iproute2 autoconf automake libtool libplist-dev gcc-aarch64-linux-gnu libc6-dev-arm64-cross'
  vm "[ -d ~/iphone-android ] || git clone $G ~/iphone-android"
  vm 'cd ~/iphone-android && git pull -q && sh steps/1-setup-linux.sh'
  echo "setup done"
  ;;
build)
  vm_up
  vm "cd ~/iphone-android && git pull -q && sh steps/2-get-apple-files.sh && sh steps/3-build.sh && sh steps/4-get-android.sh && sh steps/pack-start.sh $2"
  limactl copy "$VM:iphone-android/start-files.tar" start-files.tar
  tar -xf start-files.tar
  rm start-files.tar
  echo "build done"
  ;;
*)
  echo "usage: sh steps/bigsur.sh setup or sh steps/bigsur.sh build"
  exit 1
  ;;
esac
