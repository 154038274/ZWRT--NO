# 创维 SK-D847 内存固件与 NAND 预检

本目录是 ZX279131 的开发工具。板级 DTS、以太网基础补丁和上行口选择在仓库的 target 与 package 树。加速和界面改动由本目录的实验构建脚本加入，常规 make 不会自动应用这些扩展。

## 内存构建

在已有的 Linux 7.3.10 ARM64 交叉构建目录执行 `D847_IDM=1 D847_DUALSTACK=1 bash /out/build-hwnat.sh`。把本目录挂载为可写的 /out，仓库挂载为 /zwrt。需要已配置的 linux-7.3.10、radio-base、overlay、uplink/root、mt76 固件、wireless-regdb、zte-wlan-caldata 以及 /build/ow/staging_dir/hostpkg/bin/po2lmo。仓库没有附带本机二进制构建目录。构建前确保无线配置和管理密码由部署者独立设置。

输出 sk-d847-lan1-dualstack-luci.itb 用于 TTL 和 TFTP 内存启动。LAN1 默认为 DHCP 上联，LAN3 可用于管理。保留已实测可启动的旧版 ITB 和独立供电的串口。恢复演练需在维护窗口进行，在 U-Boot 中临时用 tftpboot 88000000 加载已验证的内存镜像，核对传输长度后 bootm 88000000。不要保存环境。断电会丢失内存系统改动。

## NAND 启动和持久化

在上述实验构建环境中加入 D847_NAND=1，生成 sk-d847-nand.itb。此选项改变设备树和早期启动流程，仅适用于已核实下列布局的 SK-D847。普通内存救援请使用不带该选项的版本。禁止把裸 ITB 或候选文件直接交给 LuCI sysupgrade。

本机原厂启动日志确认使用 256 MiB NAND、128 KiB 擦除块、2048 字节页。kernel0 从 0x00200000 开始，kernel1 从 0x02200000 开始，各 32 MiB。原厂两个槽的 FIT 均位于槽内 0x1e0，头 CRC32 覆盖 [0x14, 0x118)，FIT CRC32 位于 0x60，末尾 0xff 补齐到 16 字节。使用 Python 3、fdtget、dumpimage 运行 `python3 d847-slot.py 已校验的本机nand-1.bin sk-d847-nand.itb 新输出目录`。各槽候选包含本机原厂头字段，勿公开。NAND 写入还需以 0xff 补齐到页边界。

实机原厂 BootImageNum 为 1，确认从 kernel1 启动。先在 RAM 测试带头镜像，备份并初始化数据区，写入 kernel0，逐字节回读比对，从 NAND 手动引导验证。最终只修改 others 首个擦除块内 BootImageNum 的末位，保留其他字节。重启日志确认选择 0、读取偏移 0x200000，配置跨重启保留。未改 U-Boot 和 kernel1。此流程由串口单步核对完成，d847-upgrade.sh 所假设的 boot_slot 参数在本机不存在，脚本不能用于自动安装。

数据区 [0x05c00000, 0x0ec00000) 合并原电话应用、OSGi 和前 80 MiB 插件空间。该区域原有数据会丢失，必须事先另存。保留 0x0ec00000 之后可能含备份的区域以及原厂参数、WLAN 等分区。144 MiB 原始容量经 UBI、UBIFS 和保留空间扣减，首次实测可用约 117.3 MiB。若无法挂载，系统回退到临时根目录，可通过 df -h / 和 /proc/mounts 区分。

原厂 kernel1 仍在，但原厂应用区已改用 UBI。禁止仅切回 kernel1 后假定原厂功能完整，原厂系统也可能重新格式化数据区。恢复前应从只读内存系统备份 OpenWrt 数据，并按同机备份恢复原厂应用区与启动记录。未做断电恢复或原厂回退验证。
