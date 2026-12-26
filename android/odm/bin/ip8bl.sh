#!/system/bin/sh
for b in /sys/class/backlight/*; do
  chown system:system $b/bl_power
  chmod 664 $b/bl_power
  case "$(readlink $b/device/driver)" in */apple-dwi-bl) ;; *) continue ;; esac
  [ -f /sys/module/apple_dwi_bl/parameters/min_level ] || continue
  chown system:system $b/brightness
  chmod 664 $b/brightness
done
