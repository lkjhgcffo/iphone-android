#!/system/bin/sh
o=
n=0
while true; do
  sleep 20
  d=$(dumpsys media.audio_flinger 2>/dev/null | grep -A40 "name AudioOut_D," | grep -E "Standby:|Total writes:" | tr -d " \n")
  case "$d" in
    Standby:no*)
      if [ "$d" = "$o" ]; then n=$((n + 1)); else n=0; fi
      ;;
    *) n=0 ;;
  esac
  o=$d
  if [ $n -ge 2 ]; then
    stop audioserver
    stop vendor.audio-hal-aidl
    start vendor.audio-hal-aidl
    start vendor.audio-effect-hal-aidl
    start audioserver
    n=0
    o=
  fi
done
