# 创维 SK-D847 内存固件与 NAND 预检

本目录是 ZX279131 的开发工具。板级 DTS、以太网基础补丁和上行口选择在仓库的 target 与 package 树。加速和界面改动由本目录的实验构建脚本加入，常规 make 不会自动应用这些扩展。

## 上行模式

在“网络 → PON 光口接入 → 自定义参数”选择上行端口。保存只记录下次启动的选择，重启前可撤销。S17d847-uplink 在网络服务启动前重新校验并应用一次，配置校验失败时保留原设置。切换前准备好对应网段的管理连接。

全桥接将 pon0、LAN1 至 LAN4 和 LAN 无线网络接入 br-lan，关闭 WAN、WAN6、本机地址分配和 IPv6 通告。管理地址为 192.168.77.1/24。先设置管理密码，只接入可信网络，避免并联上行形成环路。切回路由模式时恢复原 LAN 地址和 DHCP 配置。光口业务仍需 OLT 注册和匹配的业务配置。

新装默认管理地址为 192.168.77.1，zmesh-agent 作为从节点运行。关闭 FTTR 自动改网，避免覆盖手动选择的模式。

全桥接时，管理地址 192.168.77.1 只供本地访问。启动脚本和网口热插拔脚本在 pon0 和进入全桥接前选定的以太网上行口双向过滤涉及此地址的未标记 ARP 和 IPv4 报文，保留其他业务。例如 LAN1 上行时可从 LAN2 至 LAN4 或本机 Wi-Fi 管理。改变上联网口时请先切换路由模式指定新上行，再进入全桥接。多台设备直接并接在各自的本地管理口仍会产生地址冲突。

d847mgmt 在 LAN 上通过 DHCP 获取辅助管理地址，禁用默认路由和上游 DNS。上游管理请在主路由的租约列表查找 zwrt 并核对设备 MAC。切回路由模式会移除本机自动创建的辅助接口。配对时在主控开启 Mesh 配对窗口，确认从节点已应用配置后关闭窗口。

## 全桥接 PP 和 IDM 实验

在扩容版构建命令中追加 `D847_L2_PROBE=1 D847_RX_BATCH=1`。非救援镜像的 S99d847-bridge-accel 仅在 SK-D847 全桥模式下依次启用 `d847_rx_batch`、`d847_l2_tuple`、`d847_l2_download`、`d847_l2_auto`。驱动参数位于 `/sys/module/zx279131_eth/parameters/`。将 `d847_l2_auto` 写为 N 会停止新流学习并在工作线程下一次检查时撤销活动规则。使用 `/etc/init.d/d847-bridge-accel stop` 关闭这四项。

仅在可信、无 VLAN 过滤、无额外桥接策略的网络测试。第 44 版根据 phy1-ap0 流量在 Linux 网桥选定的实际有线出口学习 LAN1 至 LAN4，要求两端 FDB 与路径一致。同一地址对换出口时，新出口报文回退到软件路径，工作线程撤销旧规则。同一时间只尝试卸载一个方向的一对 IPv4 地址。硬件直转会绕过逐包执行的 Linux 网桥过滤。漫游期间可能短暂丢包。无流量约一秒后释放规则。四口编码已离线检查，实机换口待验证。

第 44 版下载规则命中后仍上送 CPU，84 条 1514 字节描述符均显示原因码 86（L3_MTU）。第 45 版在五元组规则 0x2c 写入无线接口的 MTU，按反向 ACK 学习最多 16 对 TCP 端口，保持二层转发动作。LAN1 上行、5 GHz HE160 单手机测速得到下载 858、上传 1003 Mbps。IDM 接收 677767 包、发送 771124 包，合计与 QMG 转发及 UOPC 发送的 1448891 包相符。CPU 仍参与 mt76 收发。两条流释放后观察到 SW+0x230 从 0 恢复为 0x800，有线交换在该状态下的性能仍需复测。

从 `/sys/kernel/debug/zx279131-pp/offload` 读取活动规则。LAN1 至 LAN4 的端口编号依次为 0 至 3。以 LAN1 为例，上传应出现 `in=24 out=0` 和 IDM tx 增量，下载应出现 `in=0 out=24` 和 IDM rx 增量。必须同时核对硬件字节、无线客户端实收、丢包和 CPU 时间。退出测试后确认 flows_active 回到零。

## 面板与无线

SK-D847 的 WPS、无线开关、灯光、Reset 分别接 GPIO4.9、GPIO4.6、GPIO0.1、GPIO0.0，低电平有效。d847_keys 只读取输入，避免切换复用导致电平异常。面板进程对按键消抖，忽略启动时已经按住的键。短按 WPS 触发按钮配对，无线键切换双频，灯光键切换面板。Reset 按住 8 至 30 秒后松开会恢复出厂并重启，短按无动作。恢复出厂会清除 overlay 中的在线更新。

全桥接时 S99zx279131-smp 将 mt7915e 中断分配到 CPU1，以太网留在 CPU0。用 /proc/interrupts 核对两组中断增量。无线封装、解封装和 PP 流表是分开的卸载环节，不能从吞吐率推断 PP 命中。wifi-check 下的只读诊断模块可用匹配的内核树编译，加载后用 dmesg 查看两路 AP 的 encap 和 decap 标志，检查后卸载。

定制打包目录需提供已签名的 /out/radio-apks/packages.adb 和索引对应的 wpad-openssl 软件包，keys/etc/apk/keys 中需有发行版公钥。使用与无线脚本匹配的完整版 wpad 以支持 WPS。

## 内存构建

在已有的 Linux 7.3.10 ARM64 交叉构建目录执行 `D847_IDM=1 D847_DUALSTACK=1 bash /out/build-hwnat.sh`。把本目录挂载为可写的 /out，仓库挂载为 /zwrt。需要已配置的 linux-7.3.10、radio-base、overlay、uplink/root、mt76 固件、wireless-regdb、zte-wlan-caldata 以及 /build/ow/staging_dir/hostpkg/bin/po2lmo。仓库没有附带本机二进制构建目录。构建前确保无线配置和管理密码由部署者独立设置。

输出 sk-d847-lan1-dualstack-luci.itb 用于 TTL 和 TFTP 内存启动。LAN1 默认为 DHCP 上联，LAN3 可用于管理。保留已实测可启动的旧版 ITB 和独立供电的串口。恢复演练需在维护窗口进行，在 U-Boot 中临时用 tftpboot 88000000 加载已验证的内存镜像，核对传输长度后 bootm 88000000。不要保存环境。断电会丢失内存系统改动。

## AP 下载批量接收实验

在下述 184 MiB 构建命令前加 `D847_RX_BATCH=1`，生成独立的 `sk-d847-184-bridge-mesh-rx-batch.itb`。实验内核默认沿用逐帧接收。启动后向 `/sys/module/zx279131_eth/parameters/d847_rx_batch` 写入 1 启用，写入 0 恢复。每次轮询按队列读取开关，GE 帧通过 NAPI 分配，归还描述符后按原顺序批量提交。PON 接收回调保持不变。这个选项优化 CPU 收包路径，不会启用 PP 桥接流表。

比较时固定终端、频段、测速服务和并发数，先确认终端仍关联本机。交替开关，按实际采样时长计算无线发送字节增量和双核忙时，记录 qmg_drop 增量、延迟及重传。只在相近吞吐下比较 CPU 开销。TFTP 临时启动仍会挂载现有 UBIFS 配置层。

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
