#!/bin/bash
# frank-redneck — the bench in one go: into BOOTSEL (the console's ~BOOT~,
# else tools/bootsel.sh), frank-sdk's boot guard count cleared (a register
# write over SWD: the failed boots of the last tests would send the new image
# to BOOTSEL), load, start, and the console logged to build/run.log with
# timestamps. Keys and commands go in as "SECONDS:command" words, e.g.
#   tools/run.sh build/m2-usb 90 30:"key 01" 32:"key 1c"
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
set -u
cd "$(dirname "$0")/.."
DIR=${1:-build/m2-usb}; DUR=${2:-60}; shift; shift || true
UF2=$(ls "$DIR"/*_frank-redneck_*.uf2 | head -1)
source tools/bench.conf
in_bootsel() { timeout 5 picotool info 2>&1 | grep -q "Program Information"; }
if ! in_bootsel; then
    for p in /dev/cu.usbmodem*; do
        timeout 3 python3 -c "import serial,time,sys; s=serial.Serial(sys.argv[1],115200,timeout=0.2); s.write(b'~BOOT~'); s.flush(); time.sleep(0.5)" "$p" 2>/dev/null
    done
    for _ in $(seq 1 20); do in_bootsel && break; sleep 1; done
fi
in_bootsel || tools/bootsel.sh >/dev/null || { echo "no BOOTSEL" >&2; exit 1; }
timeout 120 picotool load -v "$UF2" 2>&1 | tr '\r' '\n' | grep -q "OK" || { echo "load failed" >&2; exit 1; }
timeout 20 openocd -f interface/cmsis-dap.cfg -c "adapter serial $MASTER_PROBE" -c "adapter speed 1000" \
    -f target/rp2350.cfg -c init -c "mww 0x400d800c 0" -c "reset run" -c exit >/dev/null 2>&1 || picotool reboot >/dev/null 2>&1
python3 - "$DUR" "$@" > build/run.log <<'PY'
import serial, time, glob, sys
dur = float(sys.argv[1]); cmds = []
for a in sys.argv[2:]:
    t, c = a.split(':', 1); cmds.append((float(t), c))
t0 = time.time(); s = None; buf = ''
while time.time() - t0 < dur:
    if s is None:
        ps = [p for p in glob.glob('/dev/cu.usbmodem*') if not p.endswith('2134102')]
        if not ps: time.sleep(0.2); continue
        try: s = serial.Serial(ps[0], 115200, timeout=0.1)
        except Exception: time.sleep(0.2); continue
    while cmds and time.time() - t0 >= cmds[0][0]:
        try: s.write(('~C %s~' % cmds[0][1]).encode()); s.flush()
        except Exception: pass
        print('%.1f >> %s' % (time.time() - t0, cmds[0][1])); cmds.pop(0)
    try: d = s.read(4096)
    except Exception: s = None; print('%.1f <<disconnected>>' % (time.time() - t0)); continue
    if d:
        buf += d.decode(errors='replace')
        while '\n' in buf:
            l, buf = buf.split('\n', 1)
            print('%.1f %s' % (time.time() - t0, l.rstrip()))
    sys.stdout.flush()
PY
grep -vE "Including|nullop|In actor|ifspritepal|Mouse|PS/2" build/run.log | tail -${TAIL:-25}
