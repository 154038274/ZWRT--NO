import argparse
import hashlib
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

SIZE = 0x2000000
HEADER = 0x1e0
OFFSETS = (0x200000, 0x2200000)


def require(ok, message):
    if not ok:
        raise SystemExit(message)


def check_slot(data):
    require(HEADER < len(data) <= SIZE, "分区镜像长度异常")
    require(data[:16].hex() == "999999994444444455555555aaaaaaaa", "厂商标识错误")
    require(struct.unpack_from("<8I", data, 112) ==
            (OFFSETS[0], SIZE, OFFSETS[1], 0, OFFSETS[1], SIZE, 0x4200000, 0), "分区布局错误")
    require(struct.unpack_from("<I", data, 0x118)[0] == zlib.crc32(data[20:0x118]), "头部 CRC 错误")
    total, n, start, crc, root, end, rootsize = struct.unpack_from("<7I", data, 84)
    require(start == HEADER and total == end == ((HEADER+n+15) & ~15)
            and total <= len(data) and root == rootsize == 0, "头部长度或偏移错误")
    fit = data[HEADER:HEADER+n]
    require(fit[:8] == struct.pack(">II", 0xd00dfeed, n) and zlib.crc32(fit) == crc, "FIT 校验错误")
    require(data[HEADER+n:total] == b"\xff" * (total-HEADER-n), "填充错误")
    return fit


def check_fit(path):
    def prop(node, key, fmt="s"):
        return subprocess.check_output(["fdtget", "-t", fmt, path, node, key], text=True).strip()

    require(prop("/configurations", "default") == "config-1", "启动配置不符")
    with tempfile.TemporaryDirectory() as directory:
        part = Path(directory) / "component"
        for i, key in enumerate(("kernel", "ramdisk", "fdt")):
            name = prop("/configurations/config-1", key)
            require(name == ("kernel-1", "initrd-1", "fdt-1")[i], "FIT 组件不符")
            node = "/images/" + name
            subprocess.run(["dumpimage", "-T", "flat_dt", "-p", str(i), "-o", part, path],
                           stdout=subprocess.DEVNULL, check=True)
            blob = part.read_bytes()
            for j, (algo, digest) in enumerate((("crc32", struct.pack(">I", zlib.crc32(blob))),
                                                 ("sha1", hashlib.sha1(blob).digest())), 1):
                h = node + "/hash-" + str(j)
                require(prop(h, "algo") == algo and
                        bytes(int(x, 16) for x in prop(h, "value", "bx").split()) == digest,
                        name + " 摘要不符")
            if key != "fdt":
                part.unlink()
        require(subprocess.check_output(["fdtget", part, "/", "compatible"]).split()
                == [b"skyworth,sk-d847", b"zte,zx279131"], "设备型号不符")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("backup", type=Path)
    parser.add_argument("fit", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    require(args.fit.stat().st_size <= 0x1800000-HEADER, "镜像超出 24 MiB，侵入扩容数据区")
    fit = args.fit.read_bytes()
    require(fit[:8] == struct.pack(">II", 0xd00dfeed, len(fit)), "FIT 长度错误")
    with args.backup.open("rb") as source:
        require(args.backup.stat().st_size == 8*SIZE, "需要本机完整 NAND 主数据备份")
        headers = []
        for i, offset in enumerate(OFFSETS):
            source.seek(offset)
            slot = source.read(SIZE)
            original = check_slot(slot)
            print("kernel%d 原厂 FIT %d 字节，校验通过" % (i, len(original)))
            headers.append(bytearray(slot[:HEADER]))
    check_fit(args.fit)
    args.output.mkdir(exist_ok=True)
    for i, header in enumerate(headers[:1]):
        total = (HEADER+len(fit)+15) & ~15
        struct.pack_into("<7I", header, 84, total, len(fit), HEADER, zlib.crc32(fit), 0, total, 0)
        struct.pack_into("<I", header, 0x118, zlib.crc32(header[20:0x118]))
        data = bytes(header) + fit + b"\xff" * (total-HEADER-len(fit))
        require(check_slot(data) == fit, "封装回读失败")
        path = args.output / ("d847-kernel%d.candidate" % i)
        with path.open("xb") as out:
            out.write(data)
        require(path.read_bytes() == data, "磁盘回读失败")
        print(hashlib.sha256(data).hexdigest(), path.name)


if __name__ == "__main__":
    main()
