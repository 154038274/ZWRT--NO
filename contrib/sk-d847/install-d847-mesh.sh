#!/bin/bash
set -euo pipefail
dst=${1:?rootfs}
agent=/zwrt/package/fxfall/zmesh-agent/zmesh-agent
mkdir -p "$dst"/{usr/sbin,etc/init.d,etc/rc.d,lib/upgrade/keep.d}
aarch64-linux-gnu-gcc -I"$agent/include" -std=gnu11 -Os -Wall -Wextra -Werror \
  -DZMESH_STATIC_ONLY -DZMESH_AGENT_MOD_ZWRT -ffunction-sections -fdata-sections \
  -static -s -Wl,--gc-sections "$agent"/src/common/*.c "$agent"/src/agent/*.c \
  "$agent/src/backends/backend_zwrt.c" -o "$dst/usr/sbin/zmesh-agent"
install -m755 "$agent/files/zmesh-agent.init" "$dst/etc/init.d/zmesh-agent"
ln -sfn ../init.d/zmesh-agent "$dst/etc/rc.d/S86zmesh-agent"
ln -sfn ../init.d/zmesh-agent "$dst/etc/rc.d/K15zmesh-agent"
printf '%s\n' /etc/zmesh/backhaul > "$dst/lib/upgrade/keep.d/zmesh-agent"
