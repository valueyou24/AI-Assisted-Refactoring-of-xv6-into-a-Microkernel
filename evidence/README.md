# 运行证据索引

[首页](../README.md) · [结果解释](../docs/RESULTS.md) · [双架构复测](../docs/RUN.md)

受测代码 `dd0873d`。每行对应两个独立执行组。串口文本保留原始提示符和预期异常。强制关机分隔行由宿主机插入。汇总文件记录 QEMU 版本、启动内核与初始磁盘的 SHA-256。

| 场景 | 检查内容 | [RISC-V 汇总](riscv/summary.txt) | [LoongArch 汇总](loongarch/summary.txt) |
| --- | --- | --- | --- |
| quick | 单核快速集合 63 项 | [日志](riscv/quick.txt) | [日志](loongarch/quick.txt) |
| full | 单核完整集合 69 项 | [日志](riscv/full.txt) | [日志](loongarch/full.txt) |
| quick3 | 三核快速集合 63 项 | [日志](riscv/quick3.txt) | [日志](loongarch/quick3.txt) |
| full3 | 三核完整集合 69 项 | [日志](riscv/full3.txt) | [日志](loongarch/full3.txt) |
| public_vfs | 公开流程、跨盘复制 | [日志](riscv/public_vfs.txt) | [日志](loongarch/public_vfs.txt) |
| error | 错误路径 | [日志](riscv/error.txt) | [日志](loongarch/error.txt) |
| semantics | 挂载、链接和打开后删除 | [日志](riscv/semantics.txt) | [日志](loongarch/semantics.txt) |
| mount_lifecycle | 嵌套挂载、失败回滚 | [日志](riscv/mount_lifecycle.txt) | [日志](loongarch/mount_lifecycle.txt) |
| ext2 | ext2 与大文件 | [日志](riscv/ext2.txt) | [日志](loongarch/ext2.txt) |
| fat32 | FAT32 与长文件名 | [日志](riscv/fat32.txt) | [日志](loongarch/fat32.txt) |
| persist | 同一磁盘跨两次启动 | [日志](riscv/persist.txt) | [日志](loongarch/persist.txt) |
| mount_storm | 三核挂卸载竞争 | [日志](riscv/mount_storm.txt) | [日志](loongarch/mount_storm.txt) |
| remount_io | 正常重挂载与大文件复验 | [日志](riscv/remount_io.txt) | [日志](loongarch/remount_io.txt) |
| smp | 三核并发 I/O | [日志](riscv/smp.txt) | [日志](loongarch/smp.txt) |
| recover | 三轮服务恢复 | [日志](riscv/recover.txt) | [日志](loongarch/recover.txt) |
| forphan | 文件孤儿回收 | [日志](riscv/forphan.txt) | [日志](loongarch/forphan.txt) |
| dorphan | 目录孤儿回收 | [日志](riscv/dorphan.txt) | [日志](loongarch/dorphan.txt) |
| logstress | 强制中断后日志回放 | [日志](riscv/logstress.txt) | [日志](loongarch/logstress.txt) |

- [ELF 审计](audit.txt) 包含内核与三个服务的 SHA-256、可装载段大小及检查点长度。
- [视频所用性能数据](timings.csv) 和 [独立串行复测](timings-serial.csv) 各包含 20 次启动、60 个计时值。reference 是北航对照，deep 是本次改造版，单位为毫秒。
- 在项目根目录用 `python tools/check_evidence.py` 可以离线检查日志、计数和中位数。脚本只读磁盘上的记录。需要重新运行来宾时请使用 [构建与回归手册](../docs/RUN.md)。
