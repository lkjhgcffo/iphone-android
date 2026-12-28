#!/bin/sh
set -e
cd "$(dirname "$0")/.."
VM=${VM:-iphone-android}
. tools/env.sh
OSV=$(sw_vers -productVersion | cut -d. -f1)
get_ipsw() {
  if [ "$OSV" -lt 12 ]; then
    V=3.1.623
    S=cbb0264877342561786470fbad2f72f10c82ab96a29e74532cba1be4bd421363
  else
    command -v ipsw >/dev/null 2>&1 && return 0
    V=3.1.752
    S=05acc69a409d630d7ddcd921e46e2203dd441917d987b6bc3ed41423f00fda24
  fi
  [ -x bin/ipsw ] && bin/ipsw version 2>/dev/null | grep -q "$V" && return 0
  mkdir -p bin
  curl -fL -o bin/ipsw.tar.gz https://github.com/blacktop/ipsw/releases/download/v$V/ipsw_${V}_macOS_universal.tar.gz
  echo "$S  bin/ipsw.tar.gz" | shasum -a 256 -c -
  tar xzf bin/ipsw.tar.gz -C bin ipsw
  rm bin/ipsw.tar.gz
}
get_palera1n() {
  if [ ! -x palera1n ]; then
    if [ "$(uname -m)" = arm64 ]; then
      P=palera1n-macos-arm64
      S=950c357b6ae5df36128f6e42a3c6d371e55aeb69a5afcde276f096276210d0c9
    else
      P=palera1n-macos-x86_64
      S=a1a798c4b9d9f0c74794f7d8c3bd3a4c01eee1c874b4980096d26e9403293047
    fi
    curl -fL -o palera1n.part https://github.com/palera1n/palera1n/releases/download/v2.4/$P
    echo "$S  palera1n.part" | shasum -a 256 -c -
    chmod +x palera1n.part
    mv palera1n.part palera1n
  fi
}
get_remote_boot() {
  [ -d remote_boot ] || git clone https://github.com/HoolockLinux/remote_boot
  git -C remote_boot -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --recursive
  (cd remote_boot && ./remoteboot.sh build)
}
if [ "$1" = start ]; then
  xcode-select -p >/dev/null 2>&1 || { echo "run xcode-select --install first"; exit 1; }
  if [ "$PM" = brew ]; then
    brew install libirecovery make
  elif [ "$PM" = port ]; then
    sudo port -N install libirecovery gmake
  else
    echo "install Homebrew or MacPorts first"
    exit 1
  fi
  . tools/env.sh
  get_ipsw
  get_palera1n
  [ -d remote_boot ] && git -C remote_boot submodule foreach --recursive git clean -fdxq
  get_remote_boot
  echo "setup done"
  exit 0
fi
if [ "$PM" = brew ]; then
  brew install lima git python3 make libirecovery llvm@22 lld@22 rustup blacktop/tap/ipsw meson ninja bison
  brew install --cask android-ndk
  [ "$(uname -m)" = arm64 ] || brew install qemu
  rustup default stable
  get_ipsw
elif [ "$PM" = port ]; then
  V=
  for v in 22 21 20 19 18; do
    if port -q info clang-$v >/dev/null 2>&1 && port -q info lld-$v >/dev/null 2>&1; then V=$v; break; fi
  done
  [ -n "$V" ] || { echo "no clang in MacPorts"; exit 1; }
  sudo port -N install lima libirecovery gmake clang-$V lld-$V meson ninja bison
  [ "$(uname -m)" = arm64 ] || sudo port -N install qemu
  [ -x "$HOME/.cargo/bin/rustup" ] || curl -sSf https://sh.rustup.rs | sh -s -- -y --no-modify-path --default-toolchain stable
  . tools/env.sh
  get_ipsw
else
  echo "install Homebrew or MacPorts first"
  exit 1
fi
rustup target add aarch64-unknown-none-softfloat
mkdir -p out apple
sed "s|PROJECT|$(pwd)|" tools/lima.yaml > out/lima.yaml
get_palera1n
get_remote_boot
(cd remote_boot && ./remoteboot.sh firmware)
if ! limactl list -q | grep -qx "$VM"; then
  limactl create --name="$VM" --tty=false --cpus=$(sysctl -n hw.ncpu) --memory=$(( $(sysctl -n hw.memsize) / 2147483648 )) out/lima.yaml
fi
limactl start "$VM"
limactl shell "$VM" sudo apt-get update
limactl shell "$VM" sudo DEBIAN_FRONTEND=noninteractive apt-get install -y build-essential clang lld llvm flex bison bc libssl-dev libelf-dev cpio lz4 mkbootimg gdisk erofs-utils e2fsprogs file git python3 curl
if [ "$(limactl shell "$VM" uname -m)" != aarch64 ]; then
  limactl shell "$VM" sudo DEBIAN_FRONTEND=noninteractive apt-get install -y gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu
fi
echo "setup done"
