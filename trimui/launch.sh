#!/bin/sh
# CUT-UP on the stock TrimUI system (Brick Pro). Everything it writes stays in this folder.
DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR" || exit 1
export LD_LIBRARY_PATH="$DIR/lib:/usr/trimui/lib:/usr/lib:$LD_LIBRARY_PATH"
export HOME="$DIR"
chmod +x ./cutup 2>/dev/null
for l in cutup-log launch-log; do [ -f $l.txt ] && mv -f $l.txt $l-last-time.txt; done
# another app already knows this pad's buttons? Borrow them.
for app in SPECIMEN RASTER FERRIC SKIFF GRAFT; do
    [ ! -f pad.cfg ] && [ -f "../$app/pad.cfg" ] && cp "../$app/pad.cfg" pad.cfg
done
# the USB camera's driver, if this system keeps it as a separate file
[ -d /sys/module/uvcvideo ] || modprobe uvcvideo >/dev/null 2>&1

# The Brick's own output: the stock system only opens the codec's volume while its own player
# runs, so CUT-UP opens it here and puts it back at the end (found out with FERRIC).
MIX=".mixer-saved"
mixer_open() {
    command -v amixer >/dev/null 2>&1 || return
    v=$(amixer -c 0 sget 'DAC volume' 2>/dev/null | sed -n 's/.*Front Left: \([0-9]*\).*/\1/p')
    [ -z "$v" ] && return
    [ -f "$MIX" ] || echo "$v" > "$MIX"
    [ "$v" -lt 120 ] && amixer -c 0 sset 'DAC volume' 160 >/dev/null 2>&1
}
mixer_restore() {
    [ -f "$MIX" ] || return
    read v < "$MIX"
    [ -n "$v" ] && amixer -c 0 sset 'DAC volume' "$v" >/dev/null 2>&1
    rm -f "$MIX"
}
mixer_restore   # left over from a run that didn't finish? put it back first
trap 'mixer_restore; sync; exit' INT TERM HUP
{
    echo "=== CUT-UP $(date)"; uname -a
    grep -E "MemTotal|MemAvailable" /proc/meminfo
    df -h . 2>/dev/null
    cat /proc/asound/cards
    ls -l /dev/video* 2>&1
} > launch-log.txt 2>&1
mixer_open
./cutup >> launch-log.txt 2>&1
code=$?
mixer_restore
{ echo "=== exit $code"; dmesg 2>/dev/null | grep -iE "usb|uvc|cutup|oom|killed" | tail -n 40; } >> launch-log.txt 2>&1
sync
