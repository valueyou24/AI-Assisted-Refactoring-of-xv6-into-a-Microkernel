# 源码来源与改造范围

本目录以 [北航 HandsoMeOS](https://gitlab.eduxiji.net/educg-group-48534-3136859/T2026100069911110-2748/-/tree/41290d31543e3e092c146d0bfd266f3ea16b30ce) 为基线，底层来自 [MIT xv6-riscv rev5](https://github.com/mit-pdos/xv6-riscv/releases/tag/xv6-riscv-rev5)。本队保留原始版权和文件头声明，并在[内核与服务共用头文件](kernel/types.h)开头集中列出本项目沿用的模块和来源。参见 [xv6 许可](LICENSE)、[北航许可](../LICENSE)、[测试版本](../tests/VFS_TESTS_PIN.txt) 和 [完整归属表](../docs/compliance.md)。

| 位置 | 归属与修改 |
| --- | --- |
| [kernel](kernel/) | 沿用 xv6 和北航特权机制。新增 port.c、port.h、images.S，修改启动、陷阱、文件与设备通信路径 |
| [kernel/arch/loongarch](kernel/arch/loongarch/) | 沿用北航 HAL 移植，原项目声明参考 xv6-loongarch-exp。在此基础上调整引导、链接与恢复 |
| [service](service/) | volume、runtime、drive、line 和服务链接脚本为本次实现。bio、block、ext2、fat32、fs、log、vfs 从原 kernel 目录迁移，其中部分做了适配 |
| [user](user/) 与 [tests](tests/) | 保留原应用与测例，新增 deepcheck。test1.c、test2.c 和 tests 目录的测试输入沿用北航引入的 xv6-extend-vfs 版本，参见 [GPLv3](../docs/GPL-3.0.txt) |
| [mkfs](mkfs/) | 基线镜像工具，增加 Windows 二进制文件模式适配 |

运行时代码差异可在仓库根目录执行 `git diff -M dfe18a2 dd0873d -- src` 检查。[关键函数走读](../docs/CODE.md) 提供调用路径、状态约束与实验判据。
