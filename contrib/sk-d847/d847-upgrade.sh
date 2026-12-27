#!/bin/sh
set -eu
fail() { echo "$*" >&2; exit 1; }
[ "$(cat /tmp/sysinfo/board_name)" = skyworth,sk-d847 ] || fail "设备型号不符"
[ "$#" = 3 ] || fail "用法: sh d847-upgrade.sh check|write 候选文件 独立核对的SHA256"
mode=$1
image=$2
[ -f "$image" ] && [ ! -L "$image" ] || fail "需要普通文件"
case "$image" in
    /tmp/d847-kernel0.candidate) slot=0; idx=1 ;;
    /tmp/d847-kernel1.candidate) slot=1; idx=2 ;;
    *) fail "仅接受 /tmp 下的 D847 专用候选文件" ;;
esac
verify() {
    [ "${#2}" = 64 ] && [ "$(sha256sum "$1" | cut -d' ' -f1)" = "$2" ] || fail "SHA256 不匹配"
}
verify "$image" "$3"
bytes=$(wc -c < "$image")
[ "$bytes" -gt 480 ] && [ "$bytes" -le 33554432 ] || fail "镜像超出分区"
hex() { hexdump -v -s "$1" -n "$2" -e '1/1 "%02x"' "$image"; }
[ "$(hex 0 16)" = 999999994444444455555555aaaaaaaa ] || fail "厂商头错误"
[ "$(hex 480 4)" = d00dfeed ] || fail "缺少 FIT"
[ "$(hex 112 32)" = 0000200000000002000020020000000000002002000000020000200400000000 ] || fail "槽位布局错误"
[ "$(hexdump -s 104 -n 4 -e '1/4 "%u"' "$image")" = "$bytes" ] || fail "镜像长度不符"
for n in 1 2; do
    dir=/sys/class/mtd/mtd$n
    [ "$(cat "$dir/name")" = "kernel$((n-1))" ] &&
    [ "$(cat "$dir/size")" = 33554432 ] &&
    [ "$(cat "$dir/erasesize")" = 131072 ] &&
    [ "$(cat "$dir/offset")" = "$((2097152+(n-1)*33554432))" ] || fail "MTD 布局不符"
done
echo "镜像与分区布局检查通过"
active=
for arg in $(cat /proc/cmdline); do
    case "$arg" in
        boot_slot=0|boot_slot=1)
            [ -z "$active" ] || fail "启动槽参数重复"
            active=${arg#*=} ;;
    esac
done
[ -n "$active" ] || fail "无法确认原厂活动槽，停止"
[ "$active" != "$slot" ] || fail "禁止覆盖活动槽"
dir=/sys/class/mtd/mtd$idx
flags=$(cat "$dir/flags")
[ $((flags & 1024)) -ne 0 ] || fail "目标分区只读"
[ "$(cat "$dir/bad_blocks")" = 0 ] || fail "目标槽存在坏块或状态未知"
[ "$mode" = check ] && exit 0
[ "$mode" = write ] || fail "未知操作"
grep -q ' /tmp tmpfs ' /proc/mounts || fail "镜像必须保存在内存"
grep -Eq ' / (tmpfs|rootfs|ramfs) ' /proc/mounts || fail "仅允许在专用内存恢复系统执行"
dev=/dev/mtd$idx
[ -c "$dev" ] || fail "缺少 MTD 字符设备"
for tool in flash_erase nandwrite head sha256sum; do command -v "$tool" >/dev/null || fail "缺少 $tool"; done
[ -f /tmp/d847-stock-slot.sha256 ] || fail "缺少本机原厂槽摘要"
verify "$dev" "$(cat /tmp/d847-stock-slot.sha256)"
[ "$(hex 284 196)" = "$(hexdump -v -s 284 -n 196 -e '1/1 "%02x"' "$dev")" ] || fail "原厂槽头不匹配"
verify "$image" "$3"
flash_erase "$dev" 0 0
nandwrite -p "$dev" "$image"
sync
[ "$(head -c "$bytes" "$dev" | sha256sum | cut -d' ' -f1)" = "$3" ] || fail "回读失败，保留原启动槽"
echo "回读通过，未切换启动槽，未修改引导环境"
