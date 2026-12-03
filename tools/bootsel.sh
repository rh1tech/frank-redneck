#!/bin/bash
# frank-redneck — into BOOTSEL with nobody at the board, when the firmware
# cannot answer "~BOOT~" (core 0 stuck): a reset over SWD (no flashing), then
# picotool's USB request while the new boot is still healthy.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
cd "$(dirname "$0")/.."
source tools/bench.conf
in_bootsel() { timeout 5 picotool info 2>&1 | grep -q "Program Information"; }
in_bootsel && exit 0
for attempt in 1 2 3; do
    timeout 20 openocd -f interface/cmsis-dap.cfg -c "adapter serial $MASTER_PROBE" -c "adapter speed 1000" \
        -f target/rp2350.cfg -c init -c "reset run" -c exit >/dev/null 2>&1
    for i in $(seq 1 15); do
        timeout 5 picotool reboot -f -u >/dev/null 2>&1
        in_bootsel && { echo "in BOOTSEL"; exit 0; }
        sleep 1
    done
done
echo "the board is not in BOOTSEL" >&2
exit 1
