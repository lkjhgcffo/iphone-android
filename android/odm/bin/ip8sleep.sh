#!/system/bin/sh
case "$(cat /proc/device-tree/compatible)" in *d20*|*d21*) stop suspend_blocker ;; *d22*) [ -f /data/ip8sleep ] && stop suspend_blocker ;; esac
for s in bt_hci nfc_hal_service seriallogging vendor.light-cuttlefish vendor.oemlock_default vendor.ril-daemon vendor.sensors-hal-multihal vendor.threadnetwork_hal vendor.uwb_hal; do
  stop $s
done
settings put global stay_on_while_plugged_in 0
for p in /sys/class/ieee80211/*; do
  iw phy ${p##*/} wowlan enable any
done
