# 创维 SK-D847 内存固件与 NAND 预检

本目录是 ZX279131 的开发工具。板级 DTS、以太网基础补丁和上行口选择在仓库的 target 与 package 树。加速和界面改动由本目录的实验构建脚本加入，常规 make 不会自动应用这些扩展。

## 内存构建

在已有的 Linux 7.3.10 ARM64 交叉构建目录执行 `D847_IDM=1 D847_DUALSTACK=1 bash /out/build-hwnat.sh`。把本目录挂载为可写的 /out，仓库挂载为 /zwrt。需要已配置的 linux-7.3.10、radio-base、overlay、uplink/root、mt76 固件、wireless-regdb、zte-wlan-caldata 以及 /build/ow/staging_dir/hostpkg/bin/po2lmo。仓库没有附带本机二进制构建目录。构建前确保无线配置和管理密码由部署者独立设置。

输出 sk-d847-lan1-dualstack-luci.itb 用于 TTL 和 TFTP 内存启动。LAN1 默认为 DHCP 上联，LAN3 可用于管理。保留已实测可启动的旧版 ITB 和独立供电的串口。恢复演练需在维护窗口进行，在 U-Boot 中临时用 tftpboot 88000000 加载已验证的内存镜像，核对传输长度后 bootm 88000000。不要保存环境。断电会丢失内存系统改动。

## 原厂格式

本机 NAND 主数据 256 MiB，擦除块 128 KiB。两轮读取的原厂备份不含 OOB。备份目录 A、B 表示候选分区布局，不能据此判断启动槽。kernel0 起点 0x200000，kernel1 起点 0x2200000，各 32 MiB。两份原厂 FIT 均从 0x1e0 开始，头部 CRC32 覆盖 [0x14, 0x118)，FIT CRC32 位于 0x60，尾部以 0xff 补齐到 16 字节。未解析的头字段原样保留，尚未证实引导程序接受修改后的载荷。

在可信主机用 Python 3、fdtget 和 dumpimage 执行 `python3 d847-slot.py 本机已校验的nand-1.bin sk-d847-lan1-dualstack-luci.itb 新输出目录`。生成两个独立候选，保存终端输出的 SHA256。不要上传备份、候选或个人配置。摘要用于检测损坏，不能证明来源可信。候选文件和裸 ITB 均不得交给 LuCI sysupgrade，禁止套用 T60G 的 28 MiB 加 persist 布局。

## 设备预检

只把待检查的候选复制到设备 /tmp，执行 `sh d847-upgrade.sh check /tmp/d847-kernel0.candidate 独立记录的SHA256`。当前内存系统两槽只读，命令行没有活动槽信息，预检应在布局通过后停止。脚本中的 boot_slot 是恢复系统接口约定，本机原厂是否传递此字段尚未证实。不可手动猜填。先在维护窗口采集原厂启动日志和只读环境，核对实际读取偏移、槽选择、失败计数与回退规则，并实测旧版 TFTP 恢复。当前不具备安全写入条件。

写入分支仅供后续专用恢复系统验证，尚未在 NAND 测试。它需要可信活动槽、可写且无坏块的非活动槽、独立从同机备份提取的目标整槽 SHA256（/tmp/d847-stock-slot.sha256 仅含摘要）及 flash_erase、nandwrite。禁止解除现有系统的只读保护。脚本不切换启动槽、不改环境、不重启。保留 U-Boot、原活动槽、校准和参数分区。启动选择与配置持久化仍需单独验证。
