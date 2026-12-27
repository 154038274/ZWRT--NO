# 创维 SK-D847 内存固件与 NAND 预检

本目录是 ZX279131 的开发工具。板级 DTS、以太网基础补丁和上行口选择在仓库的 target 与 package 树。加速和界面改动由本目录的实验构建脚本加入，常规 make 不会自动应用这些扩展。

## 上行模式

在“网络 → PON 光口接入 → 自定义参数”选择上行端口。保存只记录下次启动的选择，重启前可撤销。S17d847-uplink 在网络服务启动前重新校验并应用一次，配置校验失败时保留原设置。切换前准备好对应网段的管理连接。

全桥接将 pon0、LAN1 至 LAN4 和 LAN 无线网络接入 br-lan，关闭 WAN、WAN6、本机地址分配和 IPv6 通告。管理地址为 192.168.77.1/24。先设置管理密码，只接入可信网络，避免并联上行形成环路。切回路由模式时恢复原 LAN 地址和 DHCP 配置。光口业务仍需 OLT 注册和匹配的业务配置。

新装默认管理地址为 192.168.77.1，zmesh-agent 作为从节点运行。关闭 FTTR 自动改网，避免覆盖手动选择的模式。

## 内存构建

在已有的 Linux 7.3.10 ARM64 交叉构建目录执行 `D847_IDM=1 D847_DUALSTACK=1 bash /out/build-hwnat.sh`。把本目录挂载为可写的 /out，仓库挂载为 /zwrt。需要已配置的 linux-7.3.10、radio-base、overlay、uplink/root、mt76 固件、wireless-regdb、zte-wlan-caldata 以及 /build/ow/staging_dir/hostpkg/bin/po2lmo。仓库没有附带本机二进制构建目录。构建前确保无线配置和管理密码由部署者独立设置。

输出 sk-d847-lan1-dualstack-luci.itb 用于 TTL 和 TFTP 内存启动。LAN1 默认为 DHCP 上联，LAN3 可用于管理。保留已实测可启动的旧版 ITB 和独立供电的串口。恢复演练需在维护窗口进行，在 U-Boot 中临时用 tftpboot 88000000 加载已验证的内存镜像，核对传输长度后 bootm 88000000。不要保存环境。断电会丢失内存系统改动。

## 184 MiB 持久化布局

已在创维 SK-D847（ZX279131，256 MiB NAND）验证自动启动。构建时使用 `D847_EXPAND=1 D847_NAND=1 D847_IDM=1 D847_DUALSTACK=1 bash /out/build-hwnat.sh`，生成 sk-d847-184-bridge-mesh.itb。扩容后不要再启动旧的 144 MiB 可写镜像。救援时另加 D847_RESCUE=1，使用 sk-d847-184-rescue.itb 在内存启动，不自动挂载 UBI。内核固定命令行可能忽略 U-Boot 临时传参。

| 起始偏移 | 长度 | 用途 |
|---|---:|---|
| 0x00200000 | 24 MiB | kernel0，唯一启动槽 |
| 0x01a00000 | 40 MiB | 原 kernel0 末尾和整个 kernel1 |
| 0x05c00000 | 144 MiB | 原电话、OSGi 和插件数据区前段 |

d847_join 按 144 MiB 在前、40 MiB 在后的顺序拼接，生成 d847-combined。禁止交换顺序或单独写任一成员。保留 U-Boot、others、参数、WLAN 和 0x0ec00000 以后的区域。实际根目录容量 159.0 MiB，初始可用约 154.3 MiB。原厂 kernel1 已被 UBI 使用，恢复原厂必须依靠同机离线备份。

从旧版迁移必须先校验整片备份、当前可写层和启动槽。加载扩容镜像可能立即回收 kernel1。旧 UBIFS 的最大逻辑块数固定，需在独立救援系统中离线迁移、扩卷、重建文件系统并还原 upper（包括白化节点），不能只改设备树。迁移工具不随固件自动执行。

在可信主机用 Python 3、fdtget、dumpimage 执行 `python3 d847-slot.py 已校验的本机nand-1.bin sk-d847-184-bridge-mesh.itb 新输出目录`。封装器核对原厂两槽，限定 24 MiB，仅生成 kernel0 候选。厂商头长度 0x1e0，头 CRC32 覆盖 [0x14,0x118)，末尾按 16 字节补 0xff。写 NAND 还需要按 2048 字节页对齐。U-Boot 仍报告旧的 32 MiB 槽大小，绝不能据此整槽擦除。候选含本机信息，勿上传。禁止使用旧 d847-upgrade.sh 或 LuCI sysupgrade。
