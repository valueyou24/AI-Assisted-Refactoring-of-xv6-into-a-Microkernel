# Proj7-Deep · AI 辅助的 xv6 微内核化重构

2026 年全国大学生计算机系统能力大赛 · 操作系统设计赛 · 中西部与华南区域赛 · 功能挑战赛道

| 项目 | 信息 |
| --- | --- |
| 赛题 | **proj7** · AI-Assisted Refactoring of xv6 into a Microkernel |
| 学校与队伍 | 中南民族大学 · DeepSystem |
| 参赛 GitLab 命名空间 | `T2026105249913939` |
| 项目 | [Proj7-Deep](https://gitlab.eduxiji.net/T2026105249913939/project3328599-430001) · GitLab ID 48624 · 归档分支 `master` |
| 目标 | C 与必要的架构汇编 · QEMU RISC-V 64 / LoongArch 64 · xv6、ext2、FAT32 |

**如果文件服务在创建文件后、回复前崩溃，已经打开的文件能否继续读写？** 本项目从北航 HandsoMeOS 出发，把文件系统、VirtIO 请求构造和终端行处理拆到三个独立用户进程中。每次请求先暂存修改，回复时按序提交并保存服务状态。故障测试中，未提交的文件没有出现，已打开的读描述符从原偏移读到了 `BCCC`，挂载点和 shell 仍可使用。

**演示视频**　[观看或下载 MP4（12 分 04 秒）](demo/Proj7-Deep.mp4) · [章节](demo/chapters.txt) · [字幕](demo/DeepSystem.srt) · [现场演示方法](docs/DEMO.md)

**百度网盘**　待补充队伍分享链接。仓库内已提供同一份完整成片，采用实际 QEMU 串口记录回放、架构讲解和中文合成旁白。

## 快速复现

Windows 需准备 Python、Zig 0.14.1、Perl 与两个架构的 QEMU。安装说明和 GNU 入口见 [运行手册](docs/RUN.md)。请在仓库根目录运行。

```powershell
.\Run-Deep.ps1 -Arch riscv -Action build
.\Run-Deep.ps1 -Arch riscv -Action demo
.\Run-Deep.ps1 -Arch loongarch -Action build
.\Run-Deep.ps1 -Arch loongarch -Action demo
```

成功时可见 `DEEPCHECK PASS`，随后读回 `before`、`stable` 并打印 `SHELL_ALIVE`。仅复核存档可直接运行 `python tools/check_evidence.py`，只需 Python 标准库。

## 服务和内核的分工

![Proj7-Deep 架构与权限边界](docs/architecture.svg)

- [volume](src/service/volume.c) 负责路径、挂载、三种文件系统、缓存和按请求暂存的写集。
- [drive](src/service/drive.c) 构造块请求、扇区号和描述符。内核按当次授权检查方向及目标，处理 DMA、设备寄存器和中断。
- [line](src/service/line.c) 负责终端行编辑、回显和 EOF。内核管理原始字节与 UART。
- [内核端口](src/kernel/port.c) 按票号排队，传递有界消息，异常或超时后取消在途请求并恢复上次确认的状态。内核仍保留页表、调度、文件描述符、管道和程序装载等机制。

## 六项任务与验证入口

| 任务 | 对应实现与证据 |
| --- | --- |
| 用户态服务和 IPC | [架构与协议](docs/DESIGN.md) · [消息定义](src/kernel/port.h) · [ELF 审计](evidence/audit.txt) |
| xv6 rev5 与北航回归 | [测试报告](docs/RESULTS.md) · [36 组串口记录](evidence/README.md) |
| 服务隔离与恢复 | [故障注入程序](src/user/deepcheck.c) · [时序图](docs/recovery.svg) · [恢复日志](evidence/riscv/recover.txt) |
| 双架构 | [RISC-V](evidence/riscv/summary.txt) · [LoongArch](evidence/loongarch/summary.txt) |
| 三文件系统 | [跨盘复制](evidence/riscv/public_vfs.txt) · [三核读写](evidence/loongarch/smp.txt) · [重启复验](evidence/riscv/persist.txt) |
| 关键 AI 提示及开发过程 | [AI 工具与实际输入](docs/AI.md) · [问题与解决记录](docs/DEVLOG.md) |

两个架构各通过 18 组验证，单核与三核分别通过 quick 63 项和 full 69 项。每架构三轮故障实验共恢复 12 次。独立性能复测中，LoongArch 的 xv6 根盘命令中位耗时增加 8.6%，其余五种组合用时缩短。完整数据、规模、同类项目对照和创新分析见 [验证报告](docs/RESULTS.md)。

这是教学型微内核化实验。默认开启受限故障注入，支持构建时关闭。内存检查点无法跨整机重启，也不能撤销已发往磁盘的部分批次。实测使用 Windows/Zig 与 QEMU，断电测试使用原版来宾程序和适配后的宿主驱动。

## 来源与目录

[北航基线](https://gitlab.eduxiji.net/educg-group-48534-3136859/T2026100069911110-2748) 的版本为 `41290d3`。本仓库导入提交为 `dfe18a2`，被测代码为 `dd0873d`。见 [来源与许可](docs/compliance.md)、[BSD-2-Clause](LICENSE) 和 [MIT](src/LICENSE)。

[内核](src/kernel/) · [用户服务](src/service/) · [应用与测例](src/user/) · [上游测试编排](tests/) · [构建和验证工具](tools/) · [技术文档](docs/) · [运行记录](evidence/) · [视频](demo/)
