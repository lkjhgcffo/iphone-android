#!/bin/sh
P=${1:-android}
cd "$(dirname "$0")" || exit 1
. tools/host.sh
if [ -z "$IA_LOG" ]; then
  if [ "$P" = logs ]; then
    case "$(cat logs/last 2>/dev/null)" in *mini4) P=logs-mini4 ;; esac
  fi
  IA_LOG=logs/$(date +%Y%m%d-%H%M%S)-$P
  export IA_LOG
  mkdir -p "$IA_LOG"
  host_record "$IA_LOG/start.txt" sh start.sh "$P"
  sh tools/logpack.sh "$IA_LOG"
  exit
fi
. tools/env.sh
L=$IA_LOG
case "$P" in
  logs) M=linux ;;
  logs-mini4) M=linux-mini4 ;;
  android*) M=$P; echo "$P" > logs/last ;;
  *) M=$P ;;
esac
{
  date
  host_describe
  cksum "out/$M.macho" out/monitor-stub.macho
  host_usb_list
} > "$L/mac.txt" 2>&1
if [ "$HOST" = linux ] && ! host_has_dfu; then
  echo "put the phone in DFU mode now: hold side and volume down for 10 seconds. Then let go of side and keep volume down for 10 more seconds. iPad: Home and Power"
fi
host_has_dfu || host_root env PALERA1N_BYPASS_PASSCODE_CHECK=1 ./palera1n -D || exit 1
case "$P" in
  logs*)
    case "$(host_dfu_chip)" in
      7000) M=linux-mini4 ;;
      8015) M=linux ;;
    esac
    ;;
esac
cd remote_boot || exit 1
ls cache/RestoreDeviceTree_* >/dev/null 2>&1 || host_root ./remoteboot.sh prep || exit 1
host_unroot cache
V=$(ipsw version 2>/dev/null | sed -n 's/.*3\.1\.\([0-9][0-9]*\).*/\1/p' | head -1)
if [ -n "$V" ] && [ "$V" -lt 719 ]; then
  sed 's/--type rkrn --compress lzss/--type rkrn --compress none/' remoteboot.sh > remoteboot.tmp
  cat remoteboot.tmp > remoteboot.sh
  rm remoteboot.tmp
fi
host_root ./remoteboot.sh boot "../out/$M.macho" ../out/monitor-stub.macho
cd ..
i=0
while host_has_recovery; do
  i=$((i + 1))
  if [ $i -gt 10 ]; then
    host_usb_list > "$L/usb-end.txt" 2>&1
    echo "the phone is still in recovery mode. Linux did not start"
    exit 1
  fi
  sleep 2
done
case "$P" in
  logs*)
    echo "waiting for Linux"
    sh tools/getlogs.sh 240
    exit 0
    ;;
  android-x*) T= G=1 ;;
  android-mini4) T= G= ;;
  android*) T=1 G=1 ;;
  *) exit 0 ;;
esac
same() {
  C=$(cksum < "$1" | cut -d' ' -f1)
  sh tools/phone.sh "echo S\$(cksum < $2 | cut -d' ' -f1)E" 2>/dev/null | grep -q "S${C}E"
}
echo "waiting for Android"
S=$(date +%s)
i=0
U=
while [ $i -lt 300 ]; do
  sleep 2
  i=$((i + 1))
  H=$(python3 tools/ip8.py host 2>/dev/null)
  B=
  [ -n "$H" ] && B=$(sh tools/phone.sh 'echo B$(getprop sys.boot_completed)' 2>/dev/null | grep -o 'B1')
  echo "$(($(date +%s) - S))s usb=${H:+yes} boot=${B:+yes}" >> "$L/wait.txt"
  if [ -n "$H" ] && [ -z "$U" ]; then
    U=1
    echo "phone is on usb"
  fi
  if [ -n "$H" ] && [ $((i % 15)) = 0 ] && [ -z "$B" ]; then
    sh tools/getlogs.sh 5 quick >/dev/null 2>&1
  fi
  if [ -z "$H" ] && [ $((i % 15)) = 0 ]; then
    host_net_hint
  fi
  if [ -n "$B" ]; then
    if [ -z "$T" ] || sh tools/phone.sh 'test -x /data/ip8touch/hx-touchd && echo T$((1+1))' 2>/dev/null | grep -q T2; then
      echo "Android is ready ($(($(date +%s) - S))s)"
    else
      sh steps/install-touch.sh && echo "touch installed"
    fi
    if [ -n "$T" ] && ! same out/ispprobe.ko /data/ip8cam/ispprobe.ko; then
      sh steps/install-camera.sh && echo "camera installed"
    fi
    if ! sh tools/phone.sh 'test -f /data/ip8bat/health && echo P$((1+1))' 2>/dev/null | grep -q P2; then
      sh steps/install-battery.sh && echo "battery installed"
    fi
    if [ -n "$G" ] && ! { same out/mesa/libgallium_dri.so /data/ip8gpu/lib/libgallium_dri.so && same out/powervr-t8015.ko /data/ip8gpu/powervr-t8015.ko; }; then
      sh steps/install-gpu.sh && echo "gpu installed"
    fi
    echo "saving logs (about 30s)"
    sh tools/getlogs.sh 30
    exit 0
  fi
done
host_usb_list > "$L/usb-end.txt" 2>&1
if [ -n "$U" ]; then
  sh tools/getlogs.sh 30
fi
echo "Android did not start"
echo "to get the logs from the phone run: sh start.sh logs"
