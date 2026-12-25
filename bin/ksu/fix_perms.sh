#!/system/bin/sh
# Run from the su/system_server domain, not from the toolbox-domain hu relay:
# chcon needs SELinux relabel permission and the toolbox domain can be denied.
set -u
ADB=/data/adb
KBIN=$ADB/ksu/bin

chmod 0711 "$ADB" 2>/dev/null || true
chmod 0700 "$ADB/ksu" 2>/dev/null || true
chmod 0755 "$KBIN" 2>/dev/null || true

# /data/adb itself must be searchable/relabeled for shell/sucompat access on P40.
chcon u:object_r:system_file:s0 "$ADB" 2>/dev/null || true
chcon u:object_r:system_file:s0 "$ADB/su" "$KBIN/su_fdchan" 2>/dev/null || true
chcon u:object_r:ksu_file:s0 "$KBIN/ksud" "$KBIN/ksud.real" 2>/dev/null || \
    chcon u:object_r:system_file:s0 "$KBIN/ksud" "$KBIN/ksud.real" 2>/dev/null || true

for f in "$KBIN/ksuinit" "$KBIN/busybox" "$KBIN/bootctl"; do
    [ -f "$f" ] || continue
    chown 0:0 "$f" 2>/dev/null || true
    chmod 755 "$f" 2>/dev/null || true
    chcon u:object_r:system_file:s0 "$f" 2>/dev/null || true
done

chown 0:0 "$KBIN/ksud" "$KBIN/ksud.real" "$ADB/su" "$KBIN/su_fdchan" 2>/dev/null || true
chmod 755 "$KBIN/ksud" "$KBIN/ksud.real" "$ADB/su" "$KBIN/su_fdchan" 2>/dev/null || true

ln -sfn "$KBIN/ksud" "$ADB/ksud" 2>/dev/null || true
ln -sfn "$ADB/su" "$KBIN/su" 2>/dev/null || true
ln -sfn "$ADB/ksud" "$KBIN/resetprop" 2>/dev/null || true

ls -lZ "$ADB" "$ADB/su" "$KBIN/su" "$KBIN/ksud" "$KBIN/ksud.real" "$KBIN/su_fdchan" 2>/dev/null || true
